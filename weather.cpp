#include "weather.h"
#include <boost/property_tree/json_parser.hpp>
#include <curl/curl.h>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
using namespace std;

namespace {
struct KeyRejected : runtime_error {
    KeyRejected():runtime_error("OpenWeather HTTP 401 (check API key)") {}
};

string apiKey() {
    if(auto key=getenv("OPENWEATHERMAP_API_KEY")) return key;
    string key;
    ifstream("openweathermap.key")>>key;
    return key;
}

float intensity(float amount,float fallback) {
    return amount>0?clamp(sqrtf(amount/8),.12f,1.f):fallback;
}

void setWind(Atmosphere& air,float speed,float degrees) {
    float wind=clamp(speed,0.f,35.f);
    float bearing=degrees*.017453293f;
    air.windX=-sin(bearing)*wind;
    air.windZ=cos(bearing)*wind;
}

void setDaylight(WeatherReport& result,int offset,long long rise,long long sunset) {
    if(offset>=-43200 && offset<=50400 && rise>0 && sunset>rise && sunset-rise>60 && sunset-rise<86340) {
        result.utcOffset=offset;
        result.sunrise=result.localMinute(rise);
        result.dayLength=int((sunset-rise)/60);
    }
}

WeatherReport parseMeteo(const string& body) {
    istringstream input(body);
    boost::property_tree::ptree data;
    boost::property_tree::read_json(input,data);
    const auto& current=data.get_child("current");
    auto number=[&](const char* field) {
        float value=current.get<float>(field);
        if(!isfinite(value)) throw runtime_error("Invalid weather value");
        return value;
    };
    WeatherReport result;
    result.celsius=number("temperature_2m");
    int code=current.get<int>("weather_code");
    if(abs(result.celsius)>150 || code<0 || code>99) throw runtime_error("Invalid weather report");
    auto& air=result.air;
    // Open-Meteo supplies totals for the current interval. Convert centimetres
    // of snow to equivalent millimetres of water, then scale both to one hour.
    float hours=clamp(number("interval"),60.f,3600.f)/3600.f;
    bool snow=(code>=71 && code<=77) || code==85 || code==86;
    bool rain=(code>=51 && code<=67) || (code>=80 && code<=82) || code>=95;
    float depth=current.get<float>("snow_depth",-1);
    if(isfinite(depth) && depth>=0 && depth<=100) result.snowDepthCm=100*depth;
    result.snowfallCmPerHour=clamp(number("snowfall")/hours,0.f,100.f);
    air.snow=intensity(result.snowfallCmPerHour*10.f/7.f,snow?.5f:0.f);
    air.rain=intensity((number("rain")+number("showers"))/hours,rain?.45f:0.f);
    air.clouds=clamp(number("cloud_cover")/100,0.f,1.f);
    air.fog=1-sqrtf(clamp(number("visibility"),50.f,10000.f)/10000);
    bool fog=code==45 || code==48;
    if(fog) air.fog=max(air.fog,.82f);
    setWind(air,number("wind_speed_10m"),number("wind_direction_10m"));
    string name=code>=95?"Thunderstorm":air.snow>0?(air.rain>0?"Sleet":"Snow"):
                air.rain>0?"Rain":fog?"Fog":code>=2?"Clouds":"Clear";
    result.label=name+"  "+to_string(lround(result.celsius))+" C";
    auto first=[&](const char* path) {
        auto list=data.get_child_optional(path);
        return list && !list->empty()?list->front().second.get_value<long long>(0):0LL;
    };
    setDaylight(result,data.get<int>("utc_offset_seconds",86400),first("daily.sunrise"),first("daily.sunset"));
    return result;
}

WeatherReport parseWeather(const string& body) {
    istringstream input(body);
    boost::property_tree::ptree data;
    boost::property_tree::read_json(input,data);
    auto& conditions=data.get_child("weather");
    if(conditions.empty()) throw runtime_error("Missing conditions");
    auto name=conditions.front().second.get<string>("main");
    double temp=data.get<double>("main.temp");
    if(name.empty() || name.size()>16 || !isfinite(temp) || abs(temp)>150)
        throw runtime_error("Invalid conditions");
    WeatherReport result;
    result.celsius=float(temp);
    result.label=name+"  "+to_string(lround(temp))+" C";
    auto& air=result.air;
    auto number=[&](const char* path,float fallback=0.f) {
        float value=data.get<float>(path,fallback);
        return isfinite(value)?value:fallback;
    };
    float visibility=clamp(number("visibility",10000),50.f,10000.f);
    air.fog=1-sqrtf(visibility/10000);
    // Precipitation amounts are optional, even when a condition code is present.
    for(auto& entry:conditions) {
        auto kind=entry.second.get<string>("main","");
        int id=entry.second.get<int>("id",0);
        if(kind=="Thunderstorm" || kind=="Rain" || kind=="Drizzle" || (id>=200 && id<600))
            air.rain=max(air.rain,kind=="Drizzle"?.15f:kind=="Thunderstorm"?.83f:.45f);
        if(kind=="Snow" || id/100==6) air.snow=.5f;
        if(id>=611 && id<=616) air.rain=.35f;
        if(kind=="Fog" || id==741) air.fog=max(air.fog,.82f);
        if(kind=="Mist" || kind=="Haze" || id/100==7) air.fog=max(air.fog,.38f);
    }
    air.rain=intensity(number("rain.1h"),air.rain);
    air.snow=intensity(number("snow.1h"),air.snow);
    result.snowfallCmPerHour=clamp(number("snow.1h",air.snow)*.7f,0.f,100.f);
    air.clouds=clamp(number("clouds.all",air.rain+air.snow>0?90.f:name=="Clouds"?60.f:0.f)/100,0.f,1.f);
    setWind(air,number("wind.speed"),number("wind.deg"));
    setDaylight(result,data.get<int>("timezone",86400),data.get<long long>("sys.sunrise",0),
                data.get<long long>("sys.sunset",0));
    return result;
}

size_t receive(char* bytes,size_t size,size_t count,void* context) {
    auto& body=*static_cast<string*>(context);
    size_t length=size*count;
    if(length>65536-body.size()) return 0;
    try { body.append(bytes,length); }
    catch(...) { return 0; }
    return length;
}

WeatherReport requestWeather(double lat,double lon,const string& key) {
    unique_ptr<CURL,decltype(&curl_easy_cleanup)> request(curl_easy_init(),curl_easy_cleanup);
    auto c=request.get();
    if(!c) throw runtime_error("Weather unavailable");
    ostringstream url;
    url.imbue(locale::classic());
    url.precision(8);
    if(key.empty()) {
        url<<"https://api.open-meteo.com/v1/forecast?latitude="<<lat<<"&longitude="<<lon
           <<"&current=temperature_2m,weather_code,cloud_cover,wind_speed_10m,wind_direction_10m,visibility,rain,showers,snowfall,snow_depth"
             "&wind_speed_unit=ms&daily=sunrise,sunset&forecast_days=1&timezone=auto&timeformat=unixtime";
    } else {
        unique_ptr<char,decltype(&curl_free)> escaped(curl_easy_escape(c,key.c_str(),0),curl_free);
        if(!escaped) throw runtime_error("Weather unavailable");
        url<<"https://api.openweathermap.org/data/2.5/weather?units=metric&lat="<<lat
           <<"&lon="<<lon<<"&appid="<<escaped.get();
    }
    string body;
    curl_easy_setopt(c,CURLOPT_URL,url.str().c_str());
    curl_easy_setopt(c,CURLOPT_NOSIGNAL,1L);
    curl_easy_setopt(c,CURLOPT_CONNECTTIMEOUT,3L);
    curl_easy_setopt(c,CURLOPT_TIMEOUT,6L);
    curl_easy_setopt(c,CURLOPT_WRITEFUNCTION,receive);
    curl_easy_setopt(c,CURLOPT_WRITEDATA,&body);
    auto result=curl_easy_perform(c);
    if(result!=CURLE_OK) throw runtime_error(curl_easy_strerror(result));
    long status=0;
    curl_easy_getinfo(c,CURLINFO_RESPONSE_CODE,&status);
    if(status==401 && !key.empty()) throw KeyRejected();
    if(status!=200) throw runtime_error((key.empty()?"Open-Meteo HTTP ":"OpenWeather HTTP ")+to_string(status));
    return key.empty()?parseMeteo(body):parseWeather(body);
}

WeatherReport fetchWeather(double lat,double lon,const string& key) {
    auto result=requestWeather(lat,lon,key);
    // OpenWeather's snow.1h describes precipitation, not retained snow.
    if(!key.empty()) {
        try { result.snowDepthCm=requestWeather(lat,lon,{}).snowDepthCm; }
        catch(const exception&) { /* Keep the primary weather report. */ }
    }
    return result;
}

bool moved(double lat,double lon,double oldLat,double oldLon) {
    double dx=remainder(lon-oldLon,360.)*cos(lat*0.01745329252);
    return hypot(lat-oldLat,dx)*111320>=2000;
}
}

Weather::Weather():key(apiKey()) {}

float Snowpack::update(const WeatherReport& report,float seconds) {
    if(report.snowDepthCm>=0 && (!initialized || revision!=report.revision)) {
        // Seed a newly loaded map immediately. Reconcile later observations
        // gradually, without counting existing snow as fresh footprint fill.
        double target=report.snowDepthCm;
        if(!initialized) { depthCm=target; roofCm=.85*target; }
        correction=target-depthCm;
        roofCorrection=.85*target-roofCm;
        initialized=true;
        revision=report.revision;
    }
    double dt=max(0.f,seconds),hours=dt/3600;
    double warmth=max(0.f,report.celsius);
    double deposit=report.snowfallCmPerHour*max(0.,1-warmth*.5)*hours;
    // Approximate thaw between observations. Exposed roofs clear sooner.
    double melt=.08*warmth*(1+report.air.rain)*hours;
    double blend=1-exp(-dt/10);
    auto step=[&](double& depth,double& remaining,double delta) {
        double adjustment=remaining*blend;
        remaining-=adjustment;
        depth=max(0.,depth+adjustment+delta);
        // Shallow dustings remain patchy. Keep the physical depth even
        // after four centimetres has saturated the visual coverage.
        return float(sqrt(min(1.,depth/4)));
    };
    ground=step(depthCm,correction,deposit-melt);
    roofs=step(roofCm,roofCorrection,.85*deposit-1.4*melt);
    return float(deposit/4);
}

const WeatherReport& Weather::update(double lat,double lon,double now) {
    bool relocated=moved(lat,lon,latitude,longitude);
    if(pending.valid()) {
        if(relocated) report={"Updating..."};
        if(pending.wait_for(chrono::seconds(0))!=future_status::ready) return report;
        try {
            report=pending.get();
            report.revision=++revision;
            refresh=now+600;
        } catch(const KeyRejected&) {
            rejected=true;
            report={"Check API key"};
            earliest=refresh=now+600;
            return report;
        } catch(const exception&) {
            report.label="Unavailable";
            report.snowfallCmPerHour=0;
            refresh=now+120;
        }
    }
    if(rejected && now<earliest) return report;
    if(relocated) {
        report={"Updating..."};
        refresh=0;
    }
    if(now>=refresh && now>=earliest) {
        rejected=false;
        latitude=lat;
        longitude=lon;
        earliest=now+10;
        if(report.label.empty()) report.label="Updating...";
        try { pending=async(launch::async,fetchWeather,lat,lon,key); }
        catch(const system_error&) {
            report.label="Unavailable";
            refresh=now+120;
        }
    }
    return report;
}

void Atmosphere::approach(const Atmosphere& target,float seconds) {
    float t=1-expf(-max(0.f,seconds)*.85f);
    auto blend=[&](float& value,float goal) {
        value+=(goal-value)*t;
        if(abs(value-goal)<.001f) value=goal;
    };
    blend(clouds,target.clouds);
    blend(rain,target.rain);
    blend(snow,target.snow);
    blend(fog,target.fog);
    blend(windX,target.windX);
    blend(windZ,target.windZ);
}

int WeatherReport::localMinute(time_t now) const {
    return int(((now%86400)+utcOffset+86400)%86400)/60;
}

SkyLight WeatherReport::sky(int minute) const {
    // Map the observed daylight interval onto the game's 06:00 to 18:00 arc.
    if(sunrise<0) return GameClock(minute).sky();
    int elapsed=(minute-sunrise+1440)%1440;
    int phase=elapsed<dayLength?360+720*elapsed/dayLength:
        1080+720*(elapsed-dayLength)/(1440-dayLength);
    return GameClock(phase%1440).sky();
}

int checkWeather(double lat,double lon) {
    auto key=apiKey();
    auto report=fetchWeather(lat,lon,key);
    auto& a=report.air;
    cout<<(key.empty()?"Open-Meteo   ":"OpenWeather   ")<<report.label<<"   clouds "<<a.clouds<<" rain "<<a.rain<<" snow "<<a.snow
        <<" depth_cm "<<report.snowDepthCm<<" snowfall_cm_h "<<report.snowfallCmPerHour
        <<" fog "<<a.fog<<" sunrise (local minutes) "<<report.sunrise<<" daylight "<<report.dayLength<<endl;
    return 0;
}

void testWeather() {
    auto summit=parseMeteo(R"({"utc_offset_seconds":-18000,"daily":{"sunrise":[39600],"sunset":[82800]},
        "current":{"temperature_2m":-7.2,"interval":900,"weather_code":75,"snowfall":0.91,"rain":0,
        "showers":0,"visibility":100,"cloud_cover":100,"wind_speed_10m":5,"wind_direction_10m":90}})");
    Snowpack summitPack;
    if(summit.label!="Snow  -7 C" || summit.air.snow<.8f || summit.air.rain!=0 || summit.air.fog<.89f ||
       abs(summit.air.windX+5)>.001f || summit.sunrise!=360 || summit.dayLength!=720 ||
       summitPack.update(summit,60)<=0 || abs(summitPack.depthCm-3.64/60)>.001)
        throw runtime_error("Key-free summit snowfall regression");
    auto showers=parseMeteo(R"({"current":{"temperature_2m":9,"interval":900,"weather_code":80,"snowfall":0,
        "rain":0,"showers":0.5,"visibility":10000,"cloud_cover":80,"wind_speed_10m":1,"wind_direction_10m":0}})");
    if(showers.air.rain!=.5f || showers.air.snow!=0 || showers.sunrise!=-1)
        throw runtime_error("Key-free rain regression");
    auto storm=parseWeather(R"({"weather":[{"main":"Thunderstorm","id":201},{"main":"Fog","id":741}],
        "main":{"temp":12},"clouds":{"all":96},"rain":{"1h":2},"wind":{"speed":5,"deg":90},
        "timezone":-18000,"sys":{"sunrise":39600,"sunset":82800}})");
    if(abs(storm.air.rain-.5f)>.001f || storm.air.clouds!=.96f || storm.air.fog<.8f ||
       abs(storm.air.windX+5)>.001f || storm.localMinute(0)!=1140 || storm.sunrise!=360 ||
       storm.sky(720).daylight!=1 || storm.sky(360).twilight<.9f || storm.sky(60).daylight!=0)
        throw runtime_error("Storm or local daylight regression");
    auto sleet=parseWeather(R"({"weather":[{"main":"Snow","id":615}],"main":{"temp":1},
        "snow":{"1h":8},"visibility":1000})");
    if(sleet.air.snow!=1 || sleet.air.rain<=0 || sleet.air.fog<.6f || sleet.sunrise!=-1)
        throw runtime_error("Mixed precipitation regression");
    Atmosphere fading=storm.air;
    fading.approach({},1);
    if(fading.rain<=0 || fading.rain>=storm.air.rain) throw runtime_error("Weather transition regression");
    auto snow=parseWeather(R"({"weather":[{"main":"Snow"}],"main":{"temp":-2.7}})");
    Snowpack pack;
    auto clear=parseMeteo(R"({"current":{"temperature_2m":-3,"interval":900,"weather_code":0,
        "snow_depth":0.18,"snowfall":0,"rain":0,"showers":0,"visibility":10000,
        "cloud_cover":0,"wind_speed_10m":0,"wind_direction_10m":0}})");
    if(pack.update(clear,0)!=0 || clear.air.snow!=0 || pack.ground!=1 || pack.roofs!=1 ||
       abs(pack.depthCm-18)>.001) throw runtime_error("Existing snow on clear arrival");
    pack.update(summit,3600);
    if(abs(pack.depthCm-21.64)>.001) throw runtime_error("Hourly accumulation over deep snow");
    pack.update(clear,1);
    if(abs(pack.depthCm-21.64)>.001) throw runtime_error("Reused depth reset snow");
    ++clear.revision;
    clear.snowDepthCm=1;
    pack.update(clear,1);
    if(pack.depthCm>=21.64 || pack.depthCm<=1) throw runtime_error("Abrupt depth transition");
    pack.update(clear,180);
    if(abs(pack.ground-.5f)>.001 || pack.roofs>=pack.ground) throw runtime_error("Patchy cover");
    auto thaw=parseWeather(R"({"weather":[{"main":"Clear"}],"main":{"temp":0.4}})");
    pack.update(thaw,3600);
    if(abs(pack.depthCm-.968)>.001 || pack.roofs>=pack.ground)
        throw runtime_error("Fractional temperature thaw regression");
    pack.update(storm,7200);
    if(pack.ground!=0 || pack.roofs!=0) throw runtime_error("Complete thaw regression");
    Snowpack bare;
    auto noSnow=clear;
    noSnow.snowDepthCm=0;
    bare.update(noSnow,60);
    if(bare.ground || bare.roofs || summit.snowDepthCm>=0) throw runtime_error("Zero or missing depth");
    if(bare.update(snow,3600)<=0 || bare.ground<=0) throw runtime_error("Fallback accumulation");
    if(snow.label!="Snow  -3 C" || snow.air.snow<=0 || snow.air.rain!=0
       || moved(0,179.999,0,-179.999) || moved(60,0.025,60,0) || !moved(0,0.025,0,0))
        throw runtime_error("Weather regression");
    for(auto invalid:{"{}",R"({"weather":[],"main":{"temp":10}})",R"({"weather":[{"main":"Rain"}]})"}) {
        try { parseWeather(invalid); }
        catch(const exception&) { continue; }
        throw runtime_error("Accepted incomplete weather");
    }
}
