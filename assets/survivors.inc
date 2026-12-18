// Rest-pose coordinates in millimetres, using the same joint numbers as flux.inc.
struct Look {
    const char* name;
    float height,build;
    unsigned skin,hair,shirt,pants,accent;
};
constexpr Look looks[]={
    {"Flux",    1,1,0,0,0,0,0},
    {"Cinder",.98f,.94f,0xb96a42,0x312128,0xe55837,0x273951,0xffe59a},
    {"Vex",     .96f,1.03f,0xe7a47b,0xc39042,0x44b7bf,0x243f65,0xffcb58},
    {"Quartz",  1,1,0xb8724b,0x392420,0xe58a30,0x1b7875,0xf7dc91},
    {"Zephyr", 1.09f,.96f,0xcc835a,0x36232a,0xeae8d5,0x2265a3,0xff7948},
    {"Onyx", .97f,1.09f,0xd29469,0x805e4b,0x233f58,0xd58b24,0xf8b438},
    {"Ember",   1,.83f,0xe3ac85,0x58392b,0x344264,0x303342,0x81edf6},
    {"Sable",  .99f,.95f,0xd9945e,0xe6ad4c,0xfbdb8b,0x945137,0xbc4d3a},
    {"Drift", 1.08f,.82f,0xbf764d,0xaf7239,0x153e51,0x1bb4ad,0x86ede8},
    {"Summit", 1,.98f,0xad6841,0x251c24,0x146b64,0xe2cc9a,0xffce66},
    {"Helix",  1.055f,1.18f,0xe3a177,0x984328,0x534038,0x303440,0xe7af4f},
    {"Glint",  1.02f,.94f,0xd78b63,0x402821,0x41669c,0xeadcc3,0xfaf5ea},
    {"Slate",   .89f,1.04f,0xd68c61,0x40251f,0x20212b,0x615849,0xe22632},
    {"Prism",  1.03f,.93f,0xd9a27d,0x261d23,0x333644,0x1c2330,0x959db2},
    {"Flint",.975f,1.15f,0xb77852,0x5d4941,0x7b372e,0x534c39,0xe8c694},
    {"Volt",   1,.96f,0xd79976,0x31232b,0xd5e6ee,0x293456,0xe74b53}
};
static_assert(std::size(looks)==int(Survivor::Count));

struct Outfit {
    std::vector<FluxVertex> verts;
    std::vector<FluxFace> tris;
    struct Ring { float y,x,z,w,d; };
    void loft(int joint,unsigned color,std::initializer_list<Ring> rings,int n=12) {
        int start=int(verts.size());
        auto tri=[&](int a,int b,int c) {
            tris.push_back({(unsigned short)a,(unsigned short)b,(unsigned short)c,color});
        };
        for(auto r:rings) {
            int row=int(verts.size());
            for(int i=0;i<n;i++) {
                float angle=2*PI*(i+.5f)/n;
                verts.push_back({short(lroundf(r.x+r.w*sinf(angle))),short(r.y),
                    short(lroundf(r.z+r.d*cosf(angle))),static_cast<unsigned short>(joint),0,0,0});
            }
            if(row!=start) for(int i=0;i<n;i++) {
                int a=row+i,b=row+(i+1)%n;
                tri(a-n,b-n,b); tri(a-n,b,a);
            }
        }
        int end=int(verts.size())-n;
        for(int i=1;i<n-1;i++) {
            tri(start,start+i+1,start+i);
            tri(end,end+i,end+i+1);
        }
    }
    void oval(int j,unsigned c,float x,float y,float z,float w,float h,float d,int n=10) {
        loft(j,c,{{y-h,x,z,w*.35f,d*.35f},{y-h*.6f,x,z,w*.84f,d*.84f},
                  {y,x,z,w,d},{y+h*.65f,x,z,w*.8f,d*.8f},{y+h,x,z,w*.3f,d*.3f}},n);
    }
    void bar(int j,unsigned c,float x,float y,float z,float w,float h,float d) {
        loft(j,c,{{y-h,x,z,w*1.414f,d*1.414f},{y+h,x,z,w*1.414f,d*1.414f}},4);
    }
    void band(int j,unsigned c,float x,float y,float z,float w,float h,float d) {
        loft(j,c,{{y-h,x,z,w,d},{y+h,x,z,w,d}});
    }
    explicit Outfit(Survivor id) {
        using S=Survivor;
        if(id==S::Flux) {
            verts.assign(std::begin(vertices),std::end(vertices));
            tris.assign(std::begin(faces),std::end(faces));
            return;
        }
        auto [name,height,b,skin,hair,top,pants,trim]=looks[int(id)];
        constexpr unsigned dark=0x222332,white=0xfff4de,gold=0xe5ac48;
        bool belly=id==S::Vex || id==S::Slate;
        bool flip=id==S::Vex || id==S::Zephyr;
        bool shorts=flip || id==S::Drift || id==S::Slate || id==S::Quartz;
        bool tank=id==S::Zephyr || id==S::Quartz || id==S::Flint || id==S::Helix;
        bool jacket=id==S::Glint || id==S::Prism || id==S::Onyx || id==S::Drift;
        float gut=belly?56.f:0.f;
        float waist=185*b+gut;
        loft(0,top,{{953,0,0,212*b+gut*.4f,148},{1100,0,gut*.53f,waist,132+gut*.8f},
            {1220,0,gut*.53f,waist,139+gut*.8f},{1420,0,0,235*b,161},
            {1523,0,0,257*b,128},{1585,0,0,119,95}},16);
        band(0,trim,0,987,0,222*b+gut*.48f,14,155+gut*.27f);
        // Bridge the hips beneath the shirt as the legs move independently.
        loft(0,pants,{{874,0,0,166*b,94},{934,0,0,208*b,124},{988,0,0,204*b,124}});
        band(0,trim,0,1570,0,126,17,110);
        band(1,skin,0,1632,7,79,90,80);
        for(int k=0;k<2;k++) {
            float side=k?1.f:-1.f,x=112*side;
            int thigh=2+k,leg=4+k,foot=6+k,arm=8+k,fore=10+k;
            unsigned calf=shorts?skin:pants;
            loft(thigh,pants,{{509,x,0,86*b,91},{665,x,0,101*b,105},
                {890,x,0,113*b,128},{984,x*.85f,0,92*b,104}});
            if(shorts) band(thigh,trim,x,543,0,91*b,14,97);
            if(id==S::Slate) {
                band(thigh,pants,x,679,0,113,199,132);
                bar(thigh,0x756956,x+side*104,637,0,22,77,73);
                bar(thigh,pants,x+side*110,697,0,23,20,81);
            }
            loft(leg,calf,{{76,x,0,58*b,69},{218,x,-9,67*b,71},
                {388,x,-14,85*b,94},{562,x,0,79*b,85}});
            oval(leg,calf,x,534,9,82*b,62,86);
            bool boots=id==S::Onyx || id==S::Helix || id==S::Flint;
            if(boots) band(leg,dark,x,199,0,83,117,98);
            band(foot,flip?pants:white,x,23,58,86,15,175);
            loft(foot,flip?skin:boots?dark:top,{{34,x,57,84,170},{flip?66.f:94.f,x,54,81,164},
                {flip?106.f:141.f,x,0,66,87}});
            if(flip) {
                for(float r:{-1.f,1.f})
                    loft(foot,trim,{{64,x+73*r,68,17,32},{111,x+29*r,107,16,21},
                        {97,x+7*r,151,13,19}},6);
                bar(foot,trim,x,77,151,9,16,15);
            } else {
                bar(foot,boots?pants:trim,x,99,100,55,8,25);
                if(!boots) band(leg,white,x,151,0,65*b,20,73);
            }
            float shoulder=side*(247+88*(b-1)),elbow=side*321;
            unsigned sleeve=tank?skin:top;
            loft(arm,sleeve,{{1155,elbow,-35,70*b,78*b},{1300,side*308,-19,86*b,95*b},
                {1460,shoulder,0,103*b,111*b},{1535,shoulder,0,86*b,89*b},{1565,shoulder,0,46,52}});
            if(id==S::Slate) {
                loft(arm,top,{{1190,elbow,-32,110,117},{1445,shoulder,0,112,121}});
                band(arm,white,elbow,1210,-32,112,10,119);
                band(arm,trim,side*313,1250,-28,112,17,119);
            } else if(!tank && !jacket) {
                loft(arm,skin,{{1138,elbow,-35,74*b,81*b},{1320,side*304,-20,88*b,96*b}});
                band(arm,trim,side*304,1325,-19,93*b,15,102*b);
            }
            unsigned cuff=jacket?top:skin;
            loft(fore,cuff,{{870,side*330,50,54*b,65*b},{1055,side*331,0,76*b,86*b},
               {1185,elbow,-35,78*b,82*b},{1221,elbow,-35,60*b,65*b}});
            band(fore,id==S::Helix?dark:trim,side*330,923,38,66*b,id==S::Helix?68.f:19.f,78*b);
            oval(fore,skin,side*340,805,77,67,82,80);
            oval(fore,skin,side*288,825,120,29,46,34,8);
        }
        // Clothing details follow the chest rather than the head or sleeves.
        if(id==S::Onyx) {
            loft(0,pants,{{950,0,0,239,157},{1200,0,0,219,158},{1356,0,0,237,166}});
            for(float s:{-1.f,1.f}) {
                bar(0,trim,s*124,1431,128,24,111,16);
                bar(0,dark,s*124,1380,148,27,17,8);
            }
            bar(0,trim,0,1205,153,90,70,12);
        } else if(id==S::Glint || id==S::Prism || id==S::Volt) {
            unsigned inner=id==S::Prism?dark:white;
            loft(0,inner,{{1240,0,143,9,8},{1490,0,147,99,11},{1550,0,121,84,11}},8);
            for(float s:{-1.f,1.f}) {
                loft(0,id==S::Volt?white:top,{{1260,s*17,144,10,12},{1490,s*109,136,44,22},
                    {1545,s*102,109,32,21}},6);
            }
            if(id==S::Volt) loft(0,trim,{{1043,0,149,4,6},{1094,0,149,37,9},{1496,0,162,14,8},
                {1539,0,145,28,13}},6);
            if(id==S::Glint) bar(0,white,131,1421,136,45,11,9);
            if(id==S::Prism) for(float s:{-1.f,1.f}) band(0,top,s*91,1500,-94,109,84,86);
        } else if(id==S::Summit) {
            bar(0,trim,0,1420,156,13,125,11);
            for(int i=0;i<5;i++) bar(0,trim,0,1330+i*38,157,37,5,9);
            band(0,trim,0,1545,0,220,8,133);
        } else if(id==S::Helix) {
            for(int i=-4;i<=4;i++) oval(0,i%2?0x786452:0x988168,i*63.f,1518-10*abs(i),54,74,74,117);
            band(0,dark,0,1080,0,233,52,146);
            oval(0,gold,0,1080,145,52,46,14);
            loft(0,0x966138,{{1120,-138,108,37,15},{1310,0,160,40,13},{1510,132,143,37,16}});
        } else if(id==S::Sable || id==S::Quartz) {
            for(int i=-6;i<=6;i++) oval(0,i%2?0x783f2c:trim,20*i,1370+4*i*i,165-i*i,13,15,13,7);
            oval(0,gold,0,1336,160,31,35,11);
            if(id==S::Sable) {
                bar(0,trim,0,1327,173,4,27,3);
                for(float s:{-1.f,1.f}) loft(0,trim,{{1310,s*18,173,5,4},{1330,0,173,4,4}});
            }
        } else if(id==S::Ember) {
            for(float s:{-1.f,1.f}) {
                loft(0,trim,{{1354,s*70,154,13,7},{1402,s*30,163,13,7},{1450,s*70,151,13,7}});
            }
            loft(0,white,{{1340,-14,164,8,7},{1464,14,164,8,7}});
        } else if(id==S::Drift || id==S::Cinder || id==S::Zephyr) {
            for(int i=0;i<2;i++) loft(0,i?trim:pants,{{1260.f+i*48,-167,82,20,9},
                {1320.f+i*48,-95,138,27,9},{1390.f+i*48,0,157,28,9},
                {1460.f+i*48,106,123,30,10},{1500.f+i*48,167,76,22,9}},6);
        } else if(belly) {
            if(id==S::Vex) for(float s:{-1.f,1.f}) for(int i=0;i<3;i++) {
                float x=s*(i%2?140:84),y=1110+i*128,z=i==2?139:196;
                for(int a=0;a<5;a++) oval(0,white,x+24*sinf(a*1.257f),y+24*cosf(a*1.257f),z,15,16,10,6);
                oval(0,trim,x,y,z+7,14,14,8,6);
            } else {
                // Oversized, double-striped jersey with block numerals.
                band(0,top,0,1074,22,259,155,198);
                band(0,white,0,951,22,261,10,200);
                band(0,trim,0,989,22,261,15,200);
                for(float x:{-52.f,52.f}) {
                    for(int row=0;row<3;row++) bar(0,white,x,1470-row*72,155+row*15,42,10,13);
                    bar(0,white,x-32,1434,159,11,36,13);
                    loft(0,white,{{1326,x+32,184,13,14},{1470,x+32,155,13,14}},8);
                }
            }
        }
        // Face, ears, brows, nose and jaw.
        bool rugged=id==S::Helix || id==S::Flint;
        float jaw=rugged?105.f:84.f;
        loft(1,skin,{{1625,0,52,62,72},{1669,0,34,jaw,103},{1750,0,15,123,130},
            {1838,0,8,119,129},{1903,0,1,92,102},{1931,0,-5,47,62}},16);
        for(float s:{-1.f,1.f}) {
            oval(1,skin,s*120,1740,4,21,39,25);
            bar(1,white,s*51,1761,137,24,10,6);
            bar(1,dark,s*48,1761,145,10,12,4);
            bar(1,hair,s*54,1791,135,31,rugged?10.f:7.f,9);
        }
        loft(1,skin,{{1711,0,148,21,17},{1725,0,153,18,21},{1779,0,135,9,8}},8);
        bar(1,0x713e34,0,1680,140,36,5,5);
        if(id==S::Flint) {
            bar(1,0x402830,0,1683,142,53,15,6);
            for(int i:{-3,-2,0,2,3}) bar(1,white,14*i,1687,150,6,9,4);
            loft(1,0x88422e,{{1734,-82,124,4,5},{1815,-48,147,5,6}});
        }
        if(id==S::Slate) {
            loft(1,hair,{{1593,0,117,29,23},{1648,0,126,53,22},{1666,0,134,42,14}});
            for(float s:{-1.f,1.f}) oval(1,hair,s*28,1697,144,31,10,10);
        }
        if(id==S::Quartz || id==S::Helix || id==S::Onyx) {
            float length=id==S::Helix?133:id==S::Quartz?72:24;
            loft(1,hair,{{1620-length,0,100,46,49},{1648,0,62,106,103},
                {1670,0,55,113,101},{1680,0,40,111,94}});
            for(float s:{-1.f,1.f}) {
                oval(1,hair,s*36,1698,145,42,13,14);
                loft(1,hair,{{1650,s*76,98,39,43},{1709,s*99,54,21,44},{1760,s*111,28,11,17}});
                if(id==S::Helix) band(1,gold,s*34,1548,134,16,11,15);
            }
        }
        bool longHair=id==S::Sable || id==S::Ember;
        bool cap=id==S::Slate || id==S::Volt;
        if(id!=S::Onyx) {
            bool receding=id==S::Vex || id==S::Ember;
            if(id==S::Cinder || id==S::Summit) {
                // Close crop, with a higher hairline and finer coverage for Summit.
                bool fine=id==S::Summit;
                loft(1,hair,{{fine?1875.f:1843.f,0,6,fine?110.f:124.f,fine?119.f:134.f},
                    {1907,0,1,96,106},{fine?1934.f:1939.f,0,-5,50,65}},16);
                oval(1,hair,0,1834,-63,122,94,75);
                for(float s:{-1.f,1.f}) oval(1,hair,s*111,1826,-2,15,54,fine?56.f:81.f);
            } else if(receding) {
                oval(1,hair,0,1836,-67,129,108,91);
                for(float s:{-1.f,1.f}) oval(1,hair,s*109,1820,-9,28,72,94);
                if(id==S::Vex) oval(1,hair,0,1913,54,53,36,84);
            } else {
                loft(1,hair,{{1818,0,-19,130,132},{1872,0,6,132,145},
                    {1930,0,0,103,109},{1949,0,-5,51,70}});
                oval(1,hair,0,1795,-72,124,93,77);
            }
            if(longHair) for(int i=-4;i<=4;i++) {
                float x=i*31.f,z=abs(i)==4?37.f:-108+4.f*i*i;
                float width=id==S::Ember?20.f:38.f;
                loft(1,hair,{{1566.f+abs(i)*13,x*1.16f,z-30,width*.6f,26},
                    {1700,x*1.12f,z,width,51},{1835,x,z,width,72},{1903,x*.75f,z,width,49}},8);
            }
            if(id==S::Quartz || id==S::Helix) {
                oval(1,hair,0,1959,-84,74,77,75);
                band(1,trim,0,1929,-73,72,10,71);
            }
            if(id==S::Prism) {
                for(float s:{-1.f,1.f}) oval(1,hair,s*114,1810,-12,21,66,93);
                oval(1,hair,-31,1899,69,94,57,87);
            }
            if(id==S::Drift || id==S::Glint || id==S::Sable)
                for(int i=-2;i<=2;i++) {
                    float lift=id==S::Drift?47.f:20.f;
                    loft(1,hair,{{1845,i*39.f,90,35,51},{1915,i*41.f,80,47,67},
                        {1930+lift-abs(i)*10,i*42.f+34,49,17,32}},8);
                }
            if(cap) {
                float s=id==S::Slate?-1.f:1.f;
                loft(1,id==S::Slate?trim:pants,{{1825,0,0,142,157},{1900,0,0,138,150},{1967,0,0,78,86}});
                band(1,trim,0,1832,s*140,139,11,115);
                if(id==S::Slate) {
                    bar(1,hair,0,1850,153,52,22,5);
                    bar(1,trim,0,1833,159,57,8,4);
                    for(int i=-2;i<=2;i++) bar(1,dark,i*16,1833,164,3,3,2);
                }
                oval(1,trim,0,1967,0,17,10,18);
            }
        }
        if(id==S::Ember || id==S::Sable || id==S::Glint) {
            for(float s:{-1.f,1.f}) {
                unsigned frame=id==S::Sable?gold:dark;
                if(id==S::Sable) {
                    oval(1,gold,s*57,1760,148,48,46,9);
                    oval(1,0x764247,s*57,1760,155,43,41,8);
                } else {
                    bar(1,frame,s*57,1760,148,48,34,6);
                    bar(1,id==S::Ember?0xb0d9de:0x263549,s*57,1760,154,41,26,5);
                    if(id==S::Ember) bar(1,dark,s*48,1760,161,9,11,3);
                }
                bar(1,frame,s*106,1765,74,5,6,74);
            }
            bar(1,dark,0,1769,155,16,5,5);
        }
    }
};

const Outfit& outfit(Survivor id) {
    static const auto models=[] {
        std::vector<Outfit> result;
        for(int i=0;i<int(Survivor::Count);i++) result.emplace_back(Survivor(i));
        return result;
    }();
    return models.at(int(id));
}
