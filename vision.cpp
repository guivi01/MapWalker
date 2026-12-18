#include "vision.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <numeric>
#include <stdexcept>
#include <raylib.h>
#ifdef MAPWALKER_VISION
#include <onnxruntime_cxx_api.h>
#endif

using namespace std;
namespace {
using Scores=array<float,17>;
using Views=array<Scores,2>;

// Cosine similarity x100, not a probability. Compare each hypothesis to
// competing structures and to the road/park/sky alternatives in scenery_labels.py.
Front architecture(const Scores& s) {
    constexpr Front styles[]={Front::Brick,Front::Ornate,Front::Bay,Front::Balcony,
                              Front::Glass,Front::Stone,Front::Gable};
    int i=int(max_element(s.begin(),s.begin()+10)-s.begin());
    if(i>=7 || s[i]<24) return Front::Unknown;
    bool stone=i==1 || i==5;
    for(int j=0;j<10;j++) {
        if(j==i || (stone && (j==1 || j==5))) continue;
        if(s[i]-s[j]<.55f) return Front::Unknown;
    }
    // A stone facade alone does not justify adding ornate balcony rails.
    if(stone && s[1]-s[5]<.65f) return Front::Stone;
    return styles[i];
}
CrownType canopy(const Scores& s) {
    constexpr CrownType types[]={CrownType::Palm,CrownType::Pine,CrownType::Round,CrownType::Column};
    int i=int(max_element(s.begin()+10,s.end())-s.begin());
    if(i>=14 || s[i]<24) return CrownType::Default;
    for(int j=10;j<17;j++) if(j!=i && s[i]-s[j]<.7f) return CrownType::Default;
    return types[i-10];
}
#ifdef MAPWALKER_VISION
constexpr int side=224,plane=side*side;
struct Encoder {
    Ort::Env env{ORT_LOGGING_LEVEL_ERROR,"MapWalker"};
    Ort::Session session{nullptr};
    array<array<float,512>,17> labels;
    Encoder() {
        filesystem::path dir=GetApplicationDirectory();
        if(!ifstream(dir/"scenery.bin",ios::binary).read(reinterpret_cast<char*>(&labels),sizeof labels))
            throw runtime_error("Missing CLIP labels");
        Ort::SessionOptions options;
        options.SetIntraOpNumThreads(3);
        options.AddConfigEntry("session.intra_op.allow_spinning","0");
        session=Ort::Session(env,(dir/"vision.onnx").c_str(),options);
    }
    Scores predict(const unsigned char* image,int stride,int size) {
        // Box-filter the RGB crop before applying CLIP's per-channel normalization.
        constexpr float mean[]={.48145466f,.4578275f,.40821073f},sd[]={.26862954f,.26130258f,.27577711f};
        vector<float> pixels(3*plane);
        for(int y=0;y<side;y++) for(int x=0;x<side;x++) {
            int x0=x*size/side,x1=max(x0+1,(x+1)*size/side);
            int y0=y*size/side,y1=max(y0+1,(y+1)*size/side);
            int sum[3]={};
            for(int j=y0;j<y1;j++) for(int i=x0;i<x1;i++)
                for(int k=0;k<3;k++) sum[k]+=image[3*(j*stride+i)+k];
            for(int k=0;k<3;k++)
                pixels[k*plane+y*side+x]=(sum[k]/(255.f*(x1-x0)*(y1-y0))-mean[k])/sd[k];
        }
        auto cpu=Ort::MemoryInfo::CreateCpu(OrtArenaAllocator,OrtMemTypeDefault);
        int64_t dims[]={1,3,side,side};
        auto input=Ort::Value::CreateTensor<float>(cpu,pixels.data(),pixels.size(),dims,4);
        const char *in="pixel_values",*out="image_embeds";
        auto result=session.Run(Ort::RunOptions{nullptr},&in,&input,1,&out,1);
        if(result[0].GetTensorTypeAndShapeInfo().GetElementCount()!=512) throw runtime_error("Wrong encoder");
        const float* v=result[0].GetTensorData<float>();
        float length=sqrt(inner_product(v,v+512,v,0.f));
        if(!(length>0)) throw runtime_error("Empty embedding");
        Scores scores{};
        for(size_t i=0;i<labels.size();i++)
            scores[i]=100*inner_product(v,v+512,labels[i].begin(),0.f)/length;
        return scores;
    }
};
#endif

// Heading is approximate. Restrict observations to a short forward cone.
// A closer view near the centre wins over one at the edge.
float weight(const Observation& o,Point p) {
    Point d=p-o.origin;
    float distance=hypotf(d.x,d.z);
    if(distance<2 || distance>85) return 0;
    float cosine=(d.x*o.direction.x+d.z*o.direction.z)/distance;
    return max(0.f,cosine-.84f)/(10+distance);
}
}
void StreetVision::observe(Point p,float heading,float fov,int width,int height,
                           const unsigned char* pixels,const string& jpg) {
#ifdef MAPWALKER_VISION
    if(jpg.empty() || heading<0 || width<128 || height<128) return;
    uint64_t hash=14695981039346656037ull;
    for(unsigned char ch:jpg) hash=(hash^ch)*1099511628211ull;
    string path="maps/streets/"+to_string(hash)+".clip2";
    Views views{};
    if(ifstream(path,ios::binary).read(reinterpret_cast<char*>(&views),sizeof views) &&
       all_of(views.begin(),views.end(),[](auto& row){
           return all_of(row.begin(),row.end(),[](float score){return abs(score)<=101;});
       })) ++cached;
    else try {
        static Encoder model;
        int size=min(width,int(height*.68f)),y=int(height*.12f);
        for(int i=0;i<2;i++) {
            if(streamCancel && *streamCancel) return;
            int x=i*(width-size);
            views[i]=model.predict(pixels+3*(y*width+x),width,size);
            // A tighter upper crop excludes cars and the road. Combine the
            // two views before deciding whether the evidence is distinctive.
            int crop=size*2/3;
            int left=x+(size-crop)/2,top=y+size/16;
            auto detail=model.predict(pixels+3*(top*width+left),width,crop);
            for(size_t j=0;j<detail.size();j++)
                views[i][j]=.55f*views[i][j]+.45f*detail[j];
        }
        ofstream(path,ios::binary).write(reinterpret_cast<const char*>(&views),sizeof views);
    } catch(const exception&) { ++failed; return; }
    ++processed;
    float half=(fov>=30 && fov<=120?fov:80)*DEG2RAD*.5f;
    float offset=atanf((1-min(1.f,.68f*height/width))*tanf(half));
    for(int i=0;i<2;i++) {
        float angle=heading*DEG2RAD+(i?offset:-offset);
        observations.push_back({p,{sinf(angle),-cosf(angle)},architecture(views[i]),canopy(views[i])});
    }
#endif
}

void StreetVision::apply(World& w) const {
#ifdef MAPWALKER_VISION
    w.visionStatus=to_string(processed)+" photos, "+to_string(cached)+" cached";
    if(failed) w.visionStatus+=" (model unavailable)";
#else
    w.visionStatus="disabled";
#endif
    auto visible=[&](Point from,Point to,const Building* target) {
        for(auto& other:w.blocks) {
            if(&other==target || other.base>3 || other.height<2) continue;
            if(other.lo.x>max(from.x,to.x) || other.hi.x<min(from.x,to.x) ||
               other.lo.z>max(from.z,to.z) || other.hi.z<min(from.z,to.z)) continue;
            if(other.intersects(from,to)) return false;
        }
        return true;
    };
    for(auto& b:w.blocks) {
        if(!b.allowPhotoStyle || b.mappedWall) continue;
        float best=0;
        Front choice=Front::Unknown;
        for(auto& o:observations) {
            if(o.front==Front::Unknown) continue;
            Point centre=(b.lo+b.hi)*.5f;
            float score=weight(o,centre);
            if(score>best && visible(o.origin,centre,&b)) { choice=o.front; best=score; }
        }
        if(best && adaptBuilding(b,choice)) ++w.styledBuildings;
    }
    for(auto& t:w.trees) {
        if(t.mappedType) continue;
        float best=0;
        for(auto& o:observations) {
            if(o.crown==CrownType::Default) continue;
            float score=weight(o,t.p);
            if(score>best && visible(o.origin,t.p,nullptr)) { best=score; t.form=o.crown; }
        }
        if(best) { t.conifer=t.form==CrownType::Pine; ++w.styledTrees; }
    }
}

void testVision() {
    Scores scores{};
    scores[2]=26; scores[8]=25.9f; scores[10]=27;
    if(architecture(scores)!=Front::Unknown || canopy(scores)!=CrownType::Palm)
        throw runtime_error("Ambiguous street classification");
    scores[8]=22;
    if(architecture(scores)!=Front::Bay) throw runtime_error("Bay classification");
    World w;
    w.trees={{{0,-20},8,1},{{0,20},8,2},{{0,-30},7,3},{{0,-150},6,4}};
    w.trees[2].mappedType=true;
    StreetVision v;
    v.observations.push_back({{},{0,-1},Front::Unknown,CrownType::Palm});
    v.apply(w);
    if(w.styledTrees!=1 || w.trees[0].form!=CrownType::Palm)
        throw runtime_error("Tree observation range or precedence");
}
