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
    auto intensity=[](float amount,float fallback) {
        return amount>0?clamp(sqrtf(amount/8),.12f,1.f):fallback;
    };
    air.rain=intensity(number("rain.1h"),air.rain);
    air.snow=intensity(number("snow.1h"),air.snow);
    air.clouds=clamp(number("clouds.all",air.rain+air.snow>0?90.f:name=="Clouds"?60.f:0.f)/100,0.f,1.f);
    float wind=clamp(number("wind.speed"),0.f,35.f);
    float bearing=number("wind.deg")*.017453293f;
    air.windX=-sin(bearing)*wind;
    air.windZ=cos(bearing)*wind;
    auto rise=data.get<long long>("sys.sunrise",0),set=data.get<long long>("sys.sunset",0);
    auto offset=data.get_optional<int>("timezone");
    if(offset && *offset>=-43200 && *offset<=50400 && rise>0 && set>rise+60 && set-rise<86340) {
        result.utcOffset=*offset;
        result.sunrise=result.localMinute(rise);
        result.dayLength=int((set-rise)/60);
    }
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

WeatherReport fetchWeather(double lat,double lon,const string& key) {
    unique_ptr<CURL,decltype(&curl_easy_cleanup)> request(curl_easy_init(),curl_easy_cleanup);
    auto c=request.get();
    if(!c || key.empty()) throw runtime_error("Weather unavailable");
    unique_ptr<char,decltype(&curl_free)> escaped(curl_easy_escape(c,key.c_str(),0),curl_free);
    if(!escaped) throw runtime_error("Weather unavailable");
    ostringstream url;
    url.imbue(locale::classic());
    url.precision(8);
    url<<"https://api.openweathermap.org/data/2.5/weather?units=metric&lat="<<lat
       <<"&lon="<<lon<<"&appid="<<escaped.get();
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
    if(status==401) throw KeyRejected();
    if(status!=200) throw runtime_error("OpenWeather HTTP "+to_string(status));
    return parseWeather(body);
}

bool moved(double lat,double lon,double oldLat,double oldLon) {
    double dx=remainder(lon-oldLon,360.)*cos(lat*0.01745329252);
    return hypot(lat-oldLat,dx)*111320>=2000;
}
}

Weather::Weather():key(apiKey()) {}

float Snowpack::update(const WeatherReport& report,float seconds) {
    if(seconds<=0) return 0;
    // Accelerated for play. Moderate snow covers level ground in two minutes.
    // Wet snow sticks less above freezing, and exposed roofs thaw sooner.
    float warmth=max(0.f,report.celsius);
    float deposit=report.air.snow*max(0.f,1-warmth*.5f)/60;
    float melt=warmth*(1+report.air.rain)/720;
    ground=clamp(ground+seconds*(deposit-melt),0.f,1.f);
    roofs=clamp(roofs+seconds*(.85f*deposit-1.4f*melt),0.f,1.f);
    return seconds*deposit;
}

const WeatherReport& Weather::update(double lat,double lon,double now) {
    if(key.empty()) return report;
    bool relocated=moved(lat,lon,latitude,longitude);
    if(pending.valid()) {
        if(relocated) report={"Updating..."};
        if(pending.wait_for(chrono::seconds(0))!=future_status::ready) return report;
        try {
            report=pending.get();
            refresh=now+600;
        } catch(const KeyRejected&) {
            rejected=true;
            report={"Check API key"};
            earliest=refresh=now+600;
            return report;
        } catch(const exception&) {
            report.label="Unavailable";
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
    auto report=fetchWeather(lat,lon,apiKey());
    auto& a=report.air;
    cout<<report.label<<"   clouds "<<a.clouds<<" rain "<<a.rain<<" snow "<<a.snow
        <<" fog "<<a.fog<<" sunrise (local minutes) "<<report.sunrise<<" daylight "<<report.dayLength<<endl;
    return 0;
}

void testWeather() {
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
    pack.update(snow,60);
    if(pack.ground!=.5f || pack.roofs<=0 || pack.roofs>=pack.ground)
        throw runtime_error("Snow accumulation regression");
    pack.update(snow,300);
    if(pack.update(snow,30)<=0) throw runtime_error("Snowfall stopped at full cover");
    auto thaw=parseWeather(R"({"weather":[{"main":"Clear"}],"main":{"temp":0.4}})");
    auto cold=thaw;
    cold.celsius=-1;
    pack.update(cold,600);
    if(pack.ground!=1 || pack.roofs!=1) throw runtime_error("Cold snow retention regression");
    pack.update(thaw,180);
    if(abs(pack.ground-.9f)>.001f || pack.roofs>=pack.ground)
        throw runtime_error("Fractional temperature thaw regression");
    pack.update(storm,120);
    if(pack.ground!=0 || pack.roofs!=0) throw runtime_error("Complete thaw regression");
    if(snow.label!="Snow  -3 C" || snow.air.snow<=0 || snow.air.rain!=0
       || moved(0,179.999,0,-179.999) || moved(60,0.025,60,0) || !moved(0,0.025,0,0))
        throw runtime_error("Weather regression");
    for(auto invalid:{"{}",R"({"weather":[],"main":{"temp":10}})",R"({"weather":[{"main":"Rain"}]})"}) {
        try { parseWeather(invalid); }
        catch(const exception&) { continue; }
        throw runtime_error("Accepted incomplete weather");
    }
}
