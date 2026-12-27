// Rest-pose coordinates in millimetres, using the same joint numbers as flux.inc.
struct Look {
    const char* name;
    float height,build;
    unsigned skin,hair,shirt,pants,accent;
};
constexpr Look looks[]={
    {"Flux",    1,1,0,0,0,0,0},
    {"Cinder",.98f,.94f,0xd68d64,0x49352e,0xe55837,0x273951,0xffe59a},
    {"Vex",     .96f,1.03f,0xd8926c,0x201e22,0xf6f8ff,0x009c81,0x087061},
    {"Quartz",  1,.96f,0xc8875c,0x624534,0x422e2d,0x887763,0x61422d},
    {"Zephyr", 1.09f,.96f,0xcb805e,0x151b22,0xffd884,0x2265a3,0xff7948},
    {"Onyx", .97f,.96f,0xb57550,0x282120,0x1b2031,0x52545d,0xb63e41},
    {"Ember",   1,.98f,0xc18b70,0x392e2c,0x15151b,0x505055,0xd17547},
    {"Sable",  .99f,.95f,0xdf996e,0xd2a354,0x1c2935,0x161f29,0x37d7cd},
    {"Drift", 1.08f,.82f,0xc58869,0x261d1c,0x153e51,0x1bb4ad,0x86ede8},
    {"Summit", 1,.98f,0xbd805c,0x342728,0x26252b,0x383431,0x27335d},
    {"Helix",  1.055f,1.13f,0xc78a60,0x20191a,0x382e2c,0x293043,0xc1a777},
    {"Glint",  1.02f,.94f,0xb87a5c,0x1d191a,0x385d55,0xab845e,0xf2f5fa},
    {"Slate",   .89f,1.04f,0xb77c5d,0x201d21,0xe5e9f4,0x315577,0xf4f4ef},
    {"Prism",  1.03f,1.f,0xd39c77,0x19191e,0xc1e986,0x22252a,0x393e43},
    {"Flint",.975f,1.055f,0xd49b7b,0x2c2423,0xd49b7b,0x416fa2,0x89b1cf},
    {"Volt",   1,1.07f,0xc48b69,0x271f21,0x11151e,0x222329,0xca4146}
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
    // Woven cowl. Drop the front of the loop over the left chest and
    // fold the upper and lower edges back towards the collar.
    void scarf() {
        constexpr unsigned linen=0xf4e7cc,ink=0x292426;
        constexpr int steps=56;
        int start=int(verts.size());
        for(int row=0;row<=14;row++) {
            float t=row/14.f,fold=sinf(PI*t);
            for(int i=0;i<steps;i++) {
                float a=2*PI*i/steps;
                float front=std::max(0.f,cosf(a));
                float drop=front*front*(1-.33f*sinf(a));
                float x=(191+22*fold-47*t)*sinf(a)-55*front;
                float y=1500+128*t-(284-147*t)*drop;
                float z=(146+27*fold)*cosf(a)+front*(33+6*cosf(row*1.6f))
                    +65*sinf(a)*sinf(a)*sinf(PI*front);
                verts.push_back({short(x),short(y),short(z),0,0,0,0});
            }
            if(!row) continue;
            for(int i=0;i<steps;i++) {
                unsigned short a=start+(row-1)*steps+i,b=start+(row-1)*steps+(i+1)%steps;
                unsigned short c=b+steps,d=a+steps;
                bool border=row==2 || row==12;
                bool pattern=row>=4 && row<=10;
                unsigned color=border || (pattern && (i+row)%2)?ink:linen;
                tris.push_back({a,b,c,color});
                tris.push_back({a,c,d,pattern && i%3==0?ink:color});
            }
        }
        for(int i=-2;i<=2;i++) {
            float x=-80+i*19.f;
            loft(0,linen,{{1146.f+abs(i)*16,x+8,165,4,5},{1198,x,178,6,6},{1238,x,170,7,7}},6);
        }
    }
    void cinderHeadwear() {
        constexpr unsigned frame=0x242327;
        loft(1,0x252428,{{1825,0,0,135,149},{1887,0,-4,133,145},
            {1932,0,-7,110,118},{1953,0,-8,67,76},{1959,0,-8,23,28}},20);
        oval(1,frame,0,1962,-8,13,6,13);
        // Curve the bill down at the temples.
        auto start=verts.size();
        band(1,0x323135,0,1838,134,139,6,107);
        for(auto i=start;i<verts.size();i++) {
            auto& v=verts[i];
            v.y-=short(v.x*v.x/650);
        }
        for(float s:{-1.f,1.f}) {
            // Bend both lens and rim around the cheekbone.
            start=verts.size();
            loft(1,frame,{{1726,s*57,150,36,8},{1734,s*57,150,47,10},
                {1780,s*59,150,58,11},{1792,s*59,150,52,10},{1797,s*59,150,35,8}},16);
            loft(1,0x292835,{{1732,s*57,157,33,6},{1740,s*57,157,43,8},
                {1779,s*59,157,51,9},{1789,s*59,157,43,7},{1791,s*59,157,32,6}},16);
            for(auto i=start;i<verts.size();i++) {
                auto& v=verts[i];
                v.z-=short(v.x*v.x/270);
                v.y+=short((abs(v.x)-55)/9);
            }
            bar(1,frame,s*117,1774,60,7,7,54);
            bar(1,0x68656a,s*124,1775,92,1,2,15);
        }
        bar(1,frame,0,1782,155,16,7,6);
    }
    void summit(const Look& look) {
        constexpr unsigned rib=0x19191e,cream=0xffefd4,ochre=0xba8046;
        auto skin=look.skin,denim=look.pants,navy=look.accent;
        // Outline linked loops on the actual panels so the knit follows the
        // curve of the chest and bends with each section of the sleeve.
        auto knit=[&](int joint,std::initializer_list<Ring> rings,int sides) {
            loft(joint,look.shirt,rings,sides);
            for(auto r=rings.begin()+1;r!=rings.end();++r) for(int i=0;i<sides;i++) {
                int start=int(verts.size());
                for(int k=0;k<8;k++) {
                    float angle=PI*(k+.5f)/4;
                    for(float radius:{.53f,.47f}) {
                        float u=radius*cosf(angle),t=.5f+radius*sinf(angle);
                        u+=.22f*(t-.5f)*((r-rings.begin())%2?1:-1);
                        auto point=[&](Ring p) {
                            float a=2*PI*(i+1)/sides;
                            float along=2*u*sinf(PI/sides),out=cosf(PI/sides);
                            return Ring{p.y,p.x+(p.w+3)*(out*sinf(a)+along*cosf(a)),
                                p.z+(p.d+3)*(out*cosf(a)-along*sinf(a)),0,0};
                        };
                        auto p=point(r[-1]),q=point(*r);
                        auto mix=[&](float a,float b){return short(lroundf(a+(b-a)*t));};
                        verts.push_back({mix(p.x,q.x),mix(p.y,q.y),mix(p.z,q.z),
                            static_cast<unsigned short>(joint),0,0,0});
                    }
                }
                for(int k=0;k<8;k++) {
                    unsigned short a=start+2*k,b=start+2*((k+1)%8),c=b+1,d=a+1;
                    constexpr unsigned thread=0x625d5e;
                    tris.push_back({a,b,c,thread});
                    tris.push_back({a,c,d,thread});
                }
            }
        };
        knit(0,{{995,0,9,227,166},{1065,0,10,233,169},{1135,0,12,220,161},
            {1205,0,11,216,163},{1275,0,7,219,164},{1345,0,3,229,163},
            {1415,0,0,242,161},{1485,0,0,252,145},{1545,0,0,214,119},
            {1580,0,0,113,100}},18);
        band(0,rib,0,982,8,219,27,157);
        band(0,rib,0,1579,0,123,14,107);
        band(0,0xa5342f,0,1595,0,105,6,92);
        band(0,cream,0,1603,0,100,4,90);
        band(1,skin,0,1655,-4,86,68,85);
        loft(0,denim,{{870,0,0,180,111},{955,0,0,210,138},{986,0,0,199,127}});
        // Canvas waist pack, flap and zipper pull.
        band(0,0x24231e,0,940,0,222,28,157);
        loft(0,0x403d2d,{{816,30,153,80,36},{854,30,157,140,64},
            {936,30,149,170,81},{963,30,133,153,62}});
        loft(0,0x514e39,{{889,30,209,100,22},{936,30,183,157,60},{951,30,161,153,59}});
        bar(0,rib,30,931,238,64,5,4);
        bar(0,0xb39a6a,85,919,244,5,14,3);
        for(int k=0;k<2;k++) {
            float s=k?1.f:-1.f,x=112*s;
            int thigh=2+k,leg=4+k,foot=6+k,arm=8+k,fore=10+k;
            loft(thigh,denim,{{433,x,0,109,116},{660,x,0,111,120},
                {863,x,0,117,132},{975,x*.86f,0,106,120}});
            band(thigh,0x423d38,x,444,0,111,11,118);
            bar(thigh,0x433e38,x+s*108,785,-21,10,71,58);
            bar(thigh,0x51493f,x+s*115,841,-21,8,17,60);
            loft(leg,skin,{{81,x,0,57,65},{216,x,-9,63,70},{370,x,-14,81,89},{559,x,0,79,85}});
            oval(leg,skin,x,534,9,82,62,86);
            band(foot,0x99603b,x,21,58,86,13,175);
            loft(foot,navy,{{32,x,57,85,172},{79,x,56,82,167},
                {101,x,34,77,139},{138,x,-5,69,91}});
            band(foot,0x40528a,x,111,-20,72,17,78);
            for(int i=0;i<4;i++) bar(foot,cream,x,136-i*9,84+i*21,43,5,7);
            for(float d:{-1.f,1.f}) for(float z:{26.f,70.f})
                loft(foot,cream,{{40,x+d*80,z,5,12},{71,x+d*80,z+29,5,12},
                    {103,x+d*74,z,5,12}},6);
            knit(arm,{{1150,s*321,-35,88,96},{1220,s*319,-28,91,99},
                {1290,s*308,-20,95,104},{1360,s*285,-11,101,110},
                {1430,s*262,0,110,116},{1500,s*245,0,107,110},{1551,s*234,0,69,78}},9);
            knit(fore,{{912,s*330,38,74,80},{980,s*331,19,85,91},{1050,s*331,1,91,99},
                {1120,s*326,-18,95,103},{1190,s*321,-35,89,97}},9);
            band(fore,rib,s*330,893,46,69,32,77);
            oval(fore,skin,s*340,805,77,67,82,80);
            oval(fore,skin,s*288,825,120,29,46,34,8);
        }
        // Taper the jaw and shade the stubble directly on the cheek surface.
        int jaw=int(tris.size());
        loft(1,skin,{{1613,0,79,38,56},{1626,0,56,66,86},{1651,0,39,89,104},
            {1682,0,27,103,116},{1712,0,11,111,129},{1740,0,0,118,141},
            {1765,0,0,118,133},{1792,0,0,118,143},{1850,0,-4,113,138},
            {1904,0,-5,86,107}},28);
        for(int i=jaw;i<int(tris.size());i++) {
            auto& f=tris[i];
            auto v=verts[f.a];
            if(v.y<1626) f.rgb=0x4a3531;
            else if(v.y<1651 || (v.y<1682 && abs(v.x)>49)) f.rgb=0x684a40;
            else if(v.y<1682 || (v.y<1740 && abs(v.x)>68+(v.y-1682)/2)) f.rgb=0x92624b;
        }
        loft(1,skin,{{1701,0,144,14,12},{1712,0,153,20,23},
            {1724,0,150,16,22},{1780,0,132,12,15}},14);
        constexpr unsigned frame=0x151317;
        bar(1,frame,0,1780,163,17,8,5);
        for(float s:{-1.f,1.f}) {
            oval(1,skin,s*117,1748,0,18,36,22);
            oval(1,0x895239,s*128,1749,10,8,23,13);
            oval(1,skin,s*127,1735,16,8,11,9);
            oval(1,skin,s*20,1710,146,12,9,14);
            oval(1,0x75412e,s*16,1706,157,6,3,4);
            loft(1,look.hair,{{1740,s*110,40,7,14},{1786,s*111,20,11,53},
                {1820,s*109,0,14,68}},12);
            // A thick brow and rounded lower rim wrap back toward the hinges.
            int lens=int(verts.size());
            loft(1,frame,{{1720,s*57,156,26,6},{1728,s*58,156,43,8},
                {1759,s*59,156,52,9},{1785,s*60,156,56,10},{1794,s*59,156,46,8}},16);
            loft(1,0x242126,{{1726,s*57,164,23,4},{1733,s*58,164,37,5},
                {1759,s*59,164,46,5},{1783,s*60,164,47,5},{1787,s*60,164,37,4}},16);
            oval(1,0x433d40,s*78,1779,169,16,3,2);
            for(int i=lens;i<int(verts.size());i++) {
                auto& v=verts[i];
                v.z-=short((abs(v.x)-55)*.28f);
            }
            bar(1,frame,s*113,1778,78,6,7,66);
            loft(1,look.hair,{{1670,s*54,124,8,10},{1684,s*39,137,24,14},
                {1697,s*23,143,24,10},{1701,s*16,142,13,8}},12);
        }
        oval(1,0x83483c,0,1671,143,43,9,8);
        oval(1,0x462828,0,1673,148,39,4,5);
        oval(1,0xb2735e,0,1665,146,30,5,7);
        oval(1,look.hair,0,1652,144,16,6,6);
        loft(1,0x251e20,{{1599,0,115,16,17},{1612,0,123,30,23},
            {1631,0,133,29,19},{1645,0,140,17,10}},14);
        // Tilt the trucker cap as one piece, including its projecting bill.
        int first=int(verts.size()),panel=int(tris.size());
        loft(1,ochre,{{1796,0,-4,128,149},{1840,0,-5,131,152},
            {1902,0,-8,114,135},{1940,0,-8,68,81},{1949,0,-8,23,28}},20);
        for(int i=panel;i<panel+4*20*2;i++) {
            int sector=(tris[i].a-first)%20;
            if(sector<2 || sector>=17) tris[i].rgb=cream;
        }
        band(1,0x84512f,0,1798,-5,129,5,150);
        band(1,0x35343c,0,1800,141,133,8,104);
        loft(1,navy,{{1832,0,139,49,16},{1902,0,119,49,16}},4);
        loft(1,cream,{{1848,0,146,29,4},{1886,0,135,29,4}},4);
        oval(1,ochre,0,1950,-8,14,7,15);
        for(int i=first;i<int(verts.size());i++) verts[i].y+=short(verts[i].z*.21f);
    }
    void glint(const Look& look) {
        auto skin=look.skin,green=look.shirt,khaki=look.pants,white=look.accent;
        constexpr unsigned rib=0x294640,sole=0xcbd3da,blue=0x627789;
        // Crew neck and a slightly bloused hem.
        loft(0,green,{{936,0,3,218,151},{958,0,3,218,151},{988,0,6,205,143},
            {1024,0,8,208,146},{1098,0,5,188,132},{1198,0,0,186,136},
            {1380,0,0,230,155},{1466,0,0,248,148},{1524,0,0,244,124},
            {1578,0,0,99,86}},22);
        loft(0,rib,{{935,0,3,219,152},{943,0,3,219,152}},22);
        band(1,skin,0,1622,0,76,79,80);
        loft(0,rib,{{1567,0,0,130,100},{1582,0,0,102,92},{1586,0,0,90,84}},20);
        loft(0,khaki,{{856,0,0,166,111},{925,0,0,201,132},{965,0,0,199,130}},18);
        for(int k=0;k<2;k++) {
            float s=k?1.f:-1.f,x=s*112;
            int thigh=2+k,leg=4+k,foot=6+k,arm=8+k,fore=10+k;
            loft(thigh,skin,{{505,x,0,75,79},{610,x,0,82,87}},14);
            loft(thigh,khaki,{{563,x,0,103,107},{602,x,0,101,105},
                {752,x,0,104,113},{878,x,0,110,129},{945,x*.80f,0,89,99}},16);
            loft(thigh,0xc29b72,{{561,x,0,104,108},{570,x,0,104,108}},16);
            loft(leg,skin,{{95,x,0,50,54},{230,x,-7,56,65},{374,x,-15,76,82},
                {466,x,-5,70,75},{552,x,0,74,80}},14);
            oval(leg,skin,x,526,13,75,59,74);
            // White running shoes with blue-grey panels and raised laces.
            loft(foot,sole,{{10,x,57,83,168},{40,x,57,88,174}},16);
            loft(foot,white,{{39,x,57,87,173},{81,x,54,83,164},
                {99,x,40,79,146},{145,x,-4,69,88}},16);
            oval(foot,blue,x,125,78,49,40,41);
            for(int i=0;i<4;i++) bar(foot,white,x,108+i*12,164-i*18,45-i*2,4,8);
            for(int i=0;i<3;i++) loft(foot,blue,{{53,x+s*84,33.f+i*24,5,7},
                {96,x+s*76,10.f+i*24,5,7}},6);
            loft(arm,skin,{{1137,s*321,-35,67,74},{1248,s*313,-27,77,83},
                {1388,s*284,-8,82,90}},14);
            loft(arm,green,{{1310,s*305,-19,92,99},{1400,s*278,-6,99,107},
                {1474,s*248,0,105,111},{1530,s*238,0,84,87},{1556,s*219,0,43,53}},16);
            loft(arm,rib,{{1307,s*305,-19,93,100},{1316,s*304,-18,94,101}},16);
            loft(fore,skin,{{860,s*335,53,47,55},{944,s*332,30,54,61},
                {1087,s*327,-13,70,77},{1182,s*321,-35,70,76},{1210,s*321,-35,55,58}},14);
            if(!k) {
                band(fore,0x292528,-333,909,41,54,12,64);
                bar(fore,0xd8d5c8,-333,909,104,21,13,4);
                bar(fore,0x555053,-333,909,109,5,5,2);
            }
            oval(fore,skin,s*340,805,77,55,78,67);
            oval(fore,skin,s*298,818,111,23,43,31);
        }
        glintHead(skin,look.hair);
    }
    // A strip follows the face from left to right. Each point gives the
    // lower and upper contours at the same depth.
    struct Slice { short x,low,high,z; };
    void strip(unsigned color,std::initializer_list<Slice> line,int side=1) {
        int first=int(verts.size());
        for(auto p:line) {
            auto i=static_cast<unsigned short>(verts.size());
            for(short y:{p.low,p.high}) verts.push_back({short(side*p.x),y,p.z,1,0,0,0});
            if(i==first) continue;
            auto a=static_cast<unsigned short>(i-2),b=static_cast<unsigned short>(i-1);
            auto d=static_cast<unsigned short>(i+1);
            if(side<0) std::swap(b,i);
            tris.push_back({a,i,b,color});
            tris.push_back({b,i,d,color});
        }
    }
    void vexHead(unsigned skin,unsigned hair) {
        constexpr unsigned beard=0x392b28,grey=0x766b65;
        loft(1,skin,{{1608,0,71,54,67},{1648,0,38,91,104},{1682,0,21,108,124},
            {1714,0,10,119,136},{1742,0,6,123,139},{1762,0,4,123,134},
            {1786,0,2,122,141},{1832,0,0,121,139},{1878,0,-3,111,129},
            {1912,0,-5,87,104},{1932,0,-6,54,69}},32);
        loft(1,skin,{{1699,0,144,14,12},{1708,0,153,21,21},{1719,0,154,17,22},
            {1746,0,140,12,19},{1789,0,134,14,12}},16);
        for(int s:{-1,1}) {
            oval(1,skin,s*121,1738,5,17,38,22);
            oval(1,0xa86046,s*126,1738,20,8,22,6);
            oval(1,skin,s*18,1710,148,13,10,14);
            oval(1,0x743e30,s*15,1705,160,7,3,4,8);
            // Relaxed brows and crescent-shaped lids above raised cheeks.
            strip(0x382422,{{19,1783,1791,144},{35,1788,1800,140},{56,1789,1801,131},
                {72,1786,1794,118},{85,1779,1782,105}},s);
            strip(0xb16c50,{{23,1754,1762,140},{39,1750,1769,135},{54,1749,1771,129},
                {67,1751,1767,119},{82,1756,1760,105}},s);
            strip(0xf2d8b9,{{26,1757,1759,139},{40,1759,1763,135},{53,1760,1765,129},
                {66,1759,1763,120},{76,1757,1759,111}},s);
            strip(0x422621,{{24,1757,1760,141},{40,1763,1768,136},{53,1765,1770,130},
                {66,1763,1767,121},{79,1757,1760,110}},s);
            oval(1,0x322020,49*s,1762,132,9,5,4,10);
            oval(1,0xffe5c6,49*s-3,1764,136,1.5f,1.5f,1,6);
            strip(0xc58160,{{31,1746,1747,140},{53,1742,1745,134},{73,1746,1747,119}},s);
            strip(0xae674a,{{36,1705,1709,143},{56,1693,1696,133},{65,1675,1681,121}},s);
        }

        // Dark cheek line and moustache, with silver concentrated at the chin.
        loft(1,beard,{{1580,0,88,39,48},{1591,0,77,68,73},{1617,0,56,95,100},
            {1640,0,44,106,106},{1662,0,37,106,98}},24);
        loft(1,0x544842,{{1582,0,118,36,21},{1595,0,120,57,33},
            {1617,0,119,62,39},{1633,0,119,54,37},{1640,0,123,30,27}},20);
        for(float s:{-1.f,1.f}) {
            loft(1,beard,{{1606,s*59,78,29,51},{1650,s*79,71,34,65},
                {1691,s*98,59,23,51},{1721,s*111,40,14,37},{1771,s*118,15,7,26}},14);
            loft(1,0x2c201f,{{1641,s*61,125,12,14},{1678,s*54,133,16,17},
                {1682,s*33,142,32,12},{1692,s*30,143,36,15},{1703,s*20,144,24,10}},12);
            for(int i=0;i<9;i++) {
                float x=4+7*i,z=156-x*x*.0067f;
                float y=1607+5*sinf(i*4.f+s)+(i>5?30.f:0.f);
                oval(1,i%3==0?0x61524b:i%3==1?grey:0x8e837c,
                    s*x,y,z,5,12+i%4*3,4,8);
            }
        }
        oval(1,0x352320,0,1646,145,22,11,7,12);
        strip(0xa55543,{{-55,1677,1682,141},{-32,1658,1680,151},{0,1651,1678,155},
            {32,1658,1680,151},{55,1677,1682,141}});
        strip(0x4f2824,{{-54,1678,1681,143},{-32,1662,1679,153},{0,1657,1676,157},
            {32,1662,1679,153},{54,1678,1681,143}});
        strip(0xffebcf,{{-43,1675,1679,150},{-27,1668,1678,156},{0,1665,1676,159},
            {27,1668,1678,156},{43,1675,1679,150}});

        // High hairline and greying temples.
        oval(1,0x433936,0,1814,-67,122,110,80,22);
        for(float s:{-1.f,1.f}) {
            loft(1,0x554945,{{1757,s*119,7,7,29},{1810,s*112,-5,15,58},
                {1865,s*101,-18,18,54},{1890,s*91,-20,18,52},
                {1908,s*75,-29,16,43}},16);
            for(int i=0;i<4;i++)
                loft(1,i%2?grey:0x877974,{{1776.f+i*6,s*122,9.f+i*11,3,4},
                    {1803.f+i*8,s*(126-i*2),i*12.f,3,6},{1831.f+i*9,s*(121-i*3),i*11.f,2,3}},6);
        }
        // Leave the scalp exposed above both temples. The narrow forelock
        // widens gradually as it meets the hair behind the glasses.
        loft(1,0x322929,{{1877,0,-41,108,97},{1904,0,-31,101,98},
            {1925,0,-11,79,96},{1937,0,-8,45,62}},28);
        loft(1,0x392f2e,{{1884,0,118,10,7},{1891,0,109,23,14},
            {1904,0,93,33,19},{1917,0,74,46,28},{1931,0,40,56,32}},20);
        // Tilt the aviators back over the crown, with the arms behind the ears.
        for(float s:{-1.f,1.f}) {
            loft(1,hair,{{1763,s*129,-14,4,9},{1812,s*130,-1,4,8},
                {1907,s*112,57,5,9},{1927,s*105,66,5,8}},8);
            loft(1,hair,{{1904,s*59,109,30,8},{1916,s*58,95,51,10},
                {1947,s*58,43,53,11},{1955,s*58,26,37,8}},16);
            loft(1,0x39363a,{{1909,s*59,110,28,6},{1918,s*58,99,45,9},
                {1944,s*58,56,46,10},{1951,s*58,41,32,6}},16);
            oval(1,0x9e9993,s*63,1944,66,29,3,4,10);
        }
        bar(1,hair,0,1942,59,16,4,6);
    }
    void glintHead(unsigned skin,unsigned hair) {
        // Flatten the front of the skull, lifting the cheeks below the sockets.
        int start=int(verts.size());
        constexpr int sides=32;
        loft(1,skin,{{1609,0,93,23,31},{1616,0,81,44,56},{1636,0,53,73,88},
            {1663,0,29,94,113},{1685,0,16,102,130},{1711,0,9,109,136},
            {1738,0,5,116,141},{1760,0,4,117,135},{1784,0,3,117,142},
            {1820,0,2,116,138},{1859,0,1,111,130},{1900,0,0,94,105},
            {1926,0,0,56,62}},sides);
        for(int i=start;i<int(verts.size());i++) {
            auto& v=verts[i];
            float a=2*PI*((i-start)%sides+.5f)/sides;
            if(cosf(a)>0) v.z+=short(lroundf(32*sinf(a)*sinf(a)*cosf(a)));
        }
        // Tint the lower jaw for a close shave with a darker edge at the chin.
        for(auto& f:tris) if(f.a>=start) {
            auto v=verts[f.a];
            if(v.y<=1616) f.rgb=0x48312a;
            else if(v.y<=1636 || (v.y<1738 && abs(v.x)>80+(v.y-1663)/3))
                f.rgb=0x674638;
            else if(v.y==1663 && abs(v.x)>53) f.rgb=0x895944;
        }
        loft(1,skin,{{1701,0,143,13,8},{1709,0,151,21,16},
            {1718,0,154,16,21},{1750,0,139,11,17},{1785,0,134,12,12}},12);
        for(int s:{-1,1}) {
            oval(1,skin,s*116,1733,3,17,36,21);
            oval(1,0x96553e,s*121,1735,17,8,23,6);
            oval(1,skin,s*17,1711,149,11,8,11);
            oval(1,0x915038,s*14,1706,159,6,2,3,8);
            strip(hair,{{19,1786,1794,146},{38,1792,1802,142},{61,1793,1803,134},
                        {76,1789,1796,121},{88,1783,1786,111}},s);
            // Rounded dark lenses with a straight brow bar and swept temples.
            strip(0x19171a,{{5,1770,1791,164},{14,1738,1793,163},{33,1721,1794,161},
                {61,1718,1794,155},{86,1727,1792,146},{103,1754,1789,132},{110,1776,1787,122}},s);
            strip(0x302e32,{{15,1778,1787,165},{35,1782,1789,163},{78,1781,1788,152},
                {98,1775,1784,139}},s);
            loft(1,hair,{{1767,114.f*s,70,7,65},{1783,114.f*s,70,7,65}},8);
            strip(0x52352b,{{1,1688,1698,151},{17,1688,1703,151},{39,1688,1699,147},
                            {56,1682,1691,141},{61,1672,1686,137}},s);
            strip(0xb76a48,{{55,1681,1686,139},{62,1687,1690,135},{66,1695,1697,131}},s);
        }
        bar(1,hair,0,1781,164,15,7,4);
        strip(0x8d4939,{{-59,1687,1690,137},{-39,1665,1687,145},{-18,1655,1689,150},
            {0,1653,1687,151},{18,1655,1689,150},{39,1665,1687,145},{59,1687,1690,137}});
        strip(0x642b24,{{-55,1685,1687,140},{-35,1669,1684,148},{0,1661,1683,154},
            {35,1669,1684,148},{55,1685,1687,140}});
        strip(0xfff4df,{{-45,1681,1685,146},{-31,1671,1684,152},{-15,1667,1682,155},
            {0,1666,1682,156},{15,1667,1682,155},{31,1671,1684,152},{45,1681,1685,146}});
        // Cropped temples and a short, swept-back wave above the forehead.
        oval(1,hair,0,1820,-65,120,112,89,18);
        for(float s:{-1.f,1.f})
            loft(1,hair,{{1740,s*114,35,5,14},{1796,s*109,5,13,77},
                {1852,s*100,0,22,93},{1899,s*78,0,27,74}},12);
        loft(1,hair,{{1866,0,0,117,135},{1886,0,-2,119,143},
            {1924,-4,-8,99,116},{1942,-9,-8,65,79},{1947,-10,-8,31,42}},20);
        for(int i=-3;i<=3;i++) {
            float x=i*27.f,z=121.f-5*i*i,y=1856.f-2*i*i+4*sinf(2.f*i);
            float crest=1951.f-4*i*i-3*i;
            loft(1,i%2?0x302728:hair,{{y,x,z,12,14},{y+20,x+4,z,25,24},
                {crest-26,x-8,z-29,25,33},{crest,x-19,z-70,14,27}},10);
        }
    }
    void zephyrHead(unsigned skin,unsigned hair) {
        loft(1,skin,{{1622,0,48,66,80},{1675,0,33,101,106},{1750,0,15,123,130},
            {1838,0,8,119,129},{1903,0,1,92,102},{1931,0,-5,47,62}},16);
        // Swept top with a part just to the right of centre.
        oval(1,hair,0,1811,-65,124,118,79,16);
        loft(1,hair,{{1846,0,-7,124,134},{1900,0,-5,126,136},
            {1935,-6,-9,103,113},{1953,-11,-12,57,71}},16);
        loft(1,0x1c2530,{{1850,-36,111,68,24},{1894,-41,98,80,54},
            {1935,-38,63,75,81},{1964,-26,14,47,62}},14);
        loft(1,hair,{{1832,84,83,35,23},{1875,78,85,43,45},
            {1933,61,47,46,66},{1948,53,12,27,44}});
        // Full beard, with a small opening beneath the moustache.
        loft(1,hair,{{1565,0,101,32,38},{1589,0,85,75,70},{1627,0,61,100,101},
            {1653,0,49,109,109},{1666,0,40,108,96}},16);
        for(float s:{-1.f,1.f}) {
            oval(1,skin,120*s,1742,7,22,41,23);
            oval(1,0xa15740,125*s,1744,25,10,22,6);
            loft(1,hair,{{1610,62*s,88,34,51},{1661,77*s,78,38,58},
                {1709,99*s,57,23,49},{1763,115*s,28,10,29},
                {1816,111*s,6,16,63},{1878,96*s,0,23,81}});
            loft(1,hair,{{1650,56*s,124,15,21},{1683,49*s,139,23,20},
                {1696,29*s,146,37,19},{1710,20*s,145,21,12}});
            loft(1,hair,{{1782,s*33,139,16,5},{1792,s*52,132,34,9},
                {1800,s*64,125,18,5}},10);
            oval(1,0x854432,s*53,1756,130,32,13,9);
            oval(1,0xffdfc7,s*53,1757,136,24,7,6);
            oval(1,0x272129,s*50,1757,142,11,8,4);
            oval(1,0xffebd8,s*50-3,1760,146,3,2,2,6);
            // Two halves of a single silver hoop on his right ear.
            loft(1,0xe2ded6,{{1663,-134,24,5,4},{1670,-134+s*13,24,4,4},
                {1688,-134+s*17,24,4,4},{1705,-134+s*12,24,4,4},{1710,-134,24,5,4}},8);
        }
        loft(1,skin,{{1706,0,149,19,17},{1719,0,156,23,22},{1775,0,133,10,12}});
        for(int i=-3;i<=3;i++)
            oval(1,0x874134,i*12,1670+i*i*.9f,151-i*i*.5f,10,5,6,8);
        oval(1,hair,0,1652,151,24,10,9);
    }
    void prismHead(unsigned skin) {
        // Broad cheeks, inset sockets and a rounded chin. Flatten the face
        // towards the temples while keeping the back of the skull round.
        constexpr int n=32;
        int first=int(verts.size());
        loft(1,skin,{{1610,0,77,31,54},{1621,0,58,61,84},{1644,0,36,87,108},
            {1668,0,20,102,124},{1692,0,11,110,136},{1718,0,7,116,141},
            {1740,0,5,117,142},{1759,0,4,116,135},{1780,0,3,116,142},
            {1822,0,0,114,139},{1860,0,-2,108,127},{1890,0,-5,93,109},
            {1916,0,-7,66,76},{1928,0,-8,36,41}},n);
        for(int i=first;i<int(verts.size());++i) {
            auto& v=verts[i];
            float a=2*PI*((i-first)%n+.5f)/n;
            if(cosf(a)>0) v.z+=short(lroundf(40*sinf(a)*sinf(a)*cosf(a)));
        }
        // Soft five o'clock shadow follows the jaw and climbs by the ears.
        for(auto& f:tris) if(f.a>=first) {
            auto v=verts[f.a];
            if(v.y<1621) f.rgb=0x88675a;
            else if(v.y<1644 || (v.y<1740 && abs(v.x)>73+(v.y-1668)/2))
                f.rgb=0xae8066;
            else if(v.y<1668) f.rgb=0xc18e70;
        }
        loft(1,skin,{{1702,0,148,12,9},{1710,0,158,20,16},{1719,0,160,17,21},
            {1742,0,144,12,19},{1780,0,136,13,11}},16);
        for(int s:{-1,1}) {
            oval(1,skin,s*115,1737,4,18,38,24);
            oval(1,0xa56650,s*120,1740,21,9,23,7);
            oval(1,skin,s*17,1712,151,12,9,12);
            oval(1,0x7b4737,s*15,1707,161,6,2,3,8);
            strip(0x49302a,{{18,1778,1786,147},{40,1785,1795,145},{59,1785,1796,137},
                {76,1780,1788,126},{87,1774,1776,113}},s);
            strip(0x704235,{{21,1755,1757,144},{34,1754,1765,143},{51,1753,1769,138},
                {65,1754,1766,131},{79,1756,1758,119}},s);
            strip(0xffe4c9,{{25,1756,1757,145},{41,1755,1763,143},{57,1755,1764,137},
                {74,1757,1759,126}},s);
            strip(0x34201b,{{40,1756,1763,146},{44,1753,1765,145},{54,1754,1765,141},
                {57,1757,1763,139}},s);
            oval(1,0xffe8cf,s*46,1762,146,2,2,2,6);
            strip(0xb47859,{{28,1742,1744,147},{53,1738,1741,141},{73,1743,1746,131},
                {85,1750,1751,117}},s);
            strip(0x995940,{{59,1680,1684,138},{65,1687,1691,135},{68,1701,1702,133}},s);
            // Closed smile with raised corners and a fuller lower lip.
            strip(0xc07760,{{0,1662,1678,148},{21,1663,1678,147},{43,1670,1680,144},
                {59,1681,1685,139}},s);
            strip(0x603128,{{0,1671,1675,150},{20,1671,1675,149},{42,1675,1679,146},
                {57,1681,1686,140},{63,1685,1686,137}},s);
        }
        // High temples and a cropped, slightly uneven crest.
        constexpr unsigned brown=0x382923;
        oval(1,brown,0,1814,-71,117,107,80,24);
        for(float s:{-1.f,1.f})
            loft(1,brown,{{1746,s*114,19,5,15},{1795,s*111,3,10,59},
                {1845,s*103,-2,17,75},{1884,s*85,-3,18,74}},16);
        loft(1,brown,{{1860,0,-18,112,115},{1882,0,-3,106,123},
            {1910,0,-4,91,107},{1932,0,-4,60,75},{1940,0,-3,31,42}},24);
        for(int i=-5;i<=5;i++) {
            float x=i*13.f, y=1937.f-i*i*.85f;
            loft(1,i%3?0x402e26:0x51392e,{{1881,x,105-i*i*1.1f,13,13},
                {y-13,x+3,65,14,31},{y+i%3,x+8,32,5,15}},8);
        }
    }
    void prismPrint() {
        // Pixel art adapted from the shirt. Dots leave the fabric visible.
        constexpr char print[][17]={
            "........###.....",
            "...#..##YY##.#..",
            "..#.##YYYYYY#...",
            ".....#YYYYYYY#..",
            "....#YYYYYYY#...",
            "...###Y###YYY#..",
            "..#WWW#WWW#Y#...",
            "..#W#W#W#W#YY#..",
            "...#WW#WWW#Y#...",
            "..#YYY####YY#...",
            "..#####YYY#Y#...",
            ".#TTTTT#YYY#....",
            "..#####T#YY#....",
            "...#TTTT#Y#.....",
            "....####YY##....",
            "...#WW#YY#WW#...",
            "....#WW##WW#....",
            "...#WWWWWW#..#..",
            "..#WWWWWWWW##.#.",
            "..#WWWWWW#W#....",
            ".#WWWWWW#.#.....",
            ".#WWWWWWW#Y#....",
            "..#WWWWWWW#.....",
            "...##WWWW#......",
            ".....####......."
        };
        // Follow the chest curvature, sharing vertices across colour changes.
        int start=int(verts.size());
        for(int row=0;row<=int(std::size(print));row++) {
            int y=1484-16*row;
            float depth=y>1420?161-(y-1420)*.32f:
                y>1220?139+(y-1220)*.11f:139+(y-1220)*.058f;
            for(int col=0;col<=16;col++) {
                int x=(col-8)*14;
                float z=depth+4-x*x*(y>1220?.00155f:.00195f);
                verts.push_back({short(x),short(y),short(z),0,0,0,0});
                if(!row || !col) continue;
                char pixel=print[row-1][col-1];
                if(pixel=='.') continue;
                unsigned ink=pixel=='Y'?0xffda32:pixel=='W'?0xfffef3:pixel=='T'?0xdca763:0x394031;
                unsigned short a=start+(row-1)*17+col-1,b=a+1,c=a+17,d=c+1;
                tris.push_back({a,c,b,ink});
                tris.push_back({b,c,d,ink});
            }
        }
    }
    void driftHead(unsigned hair) {
        constexpr unsigned beard=0x352624,frame=0x32282a,cap=0x22232d;
        oval(1,hair,0,1811,-71,126,108,78);
        loft(1,hair,{{1837,0,0,124,142},{1892,0,0,119,132},{1929,0,0,76,96}},16);
        loft(1,beard,{{1586,0,88,46,48},{1601,0,71,74,76},
            {1639,0,57,96,96},{1666,0,45,99,94}},16);
        oval(1,0x965d4d,0,1670,145,39,9,8);
        bar(1,0x512e29,0,1676,152,38,3,3);
        for(float s:{-1.f,1.f}) {
            oval(1,hair,s*113,1813,5,16,70,57);
            loft(1,beard,{{1619,s*56,101,33,39},{1671,s*77,88,29,49},
                {1707,s*98,62,18,35},{1758,s*116,25,9,21}},10);
            loft(1,beard,{{1648,s*51,130,20,14},{1684,s*43,142,23,13},
                {1698,s*24,147,28,13},{1709,s*15,145,18,9}},10);
            // Rectangular frames with an open centre and a lighter lower rim.
            bar(1,frame,s*56,1782,154,47,4,4);
            bar(1,0x614740,s*56,1733,154,41,2,3);
            for(float edge:{-1.f,1.f})
                loft(1,frame,{{1732,s*56+edge*40,154,4,3},
                    {1740,s*56+edge*46,154,3,3},{1783,s*56+edge*46,154,4,4}},6);
            bar(1,frame,s*108,1776,145,7,4,12);
            bar(1,frame,s*115,1776,71,4,4,69);
        }
        bar(1,frame,0,1778,157,13,4,4);

        // Lift one side of the cap and swing its curved bill off centre.
        auto crown=verts.size();
        loft(1,cap,{{1848,0,0,138,151},{1904,0,-4,130,142},
            {1943,0,-7,94,109},{1961,0,-7,41,51}},16);
        oval(1,cap,0,1964,-7,14,6,14);
        auto bill=verts.size();
        band(1,0x30313d,0,1856,133,135,6,108);
        for(auto i=crown;i<verts.size();i++) {
            auto& v=verts[i];
            if(i>=bill) {
                float x=v.x,z=v.z;
                v.y+=short((z-125)*.19f-x*x/620);
                v.x=short(.8f*x-.6f*z);
                v.z=short(.6f*x+.8f*z);
            }
            v.y-=short(v.x*.16f);
        }
    }
    void helixHead(unsigned skin,unsigned hair) {
        constexpr unsigned frame=0xfff9e9,lens=0x363943;
        loft(1,skin,{{1625,0,52,65,75},{1672,0,33,108,106},{1750,0,14,125,131},
            {1839,0,7,121,130},{1903,0,0,96,106},{1931,0,-5,53,62}},16);
        // Smooth swept-back crown and close-cut sides leave a high forehead.
        oval(1,hair,0,1807,-69,122,119,77,16);
        loft(1,hair,{{1848,0,-21,125,137},{1888,0,-7,119,126},
            {1920,0,-9,104,108},{1943,0,-18,72,78},{1949,0,-25,37,47}},20);
        loft(1,skin,{{1710,0,146,22,19},{1723,0,151,19,22},{1776,0,137,10,9}});
        // Rounded beard below the jaw, with a gap around the lower lip.
        loft(1,hair,{{1568,0,101,40,40},{1588,0,80,80,72},
            {1626,0,59,111,101},{1652,0,48,110,106},{1662,0,43,103,91}},18);
        oval(1,hair,0,1654,149,24,11,10);
        oval(1,0x743e36,0,1678,143,44,7,8,16);
        oval(1,0xb36d59,0,1671,145,33,5,6);
        for(float s:{-1.f,1.f}) {
            oval(1,skin,s*122,1737,3,21,40,24);
            loft(1,0x34292a,{{1744,s*119,12,8,26},{1814,s*114,0,15,60},
                {1870,s*99,-7,22,79}},10);
            loft(1,hair,{{1607,s*65,85,38,54},{1655,s*82,79,36,55},
                {1703,s*103,55,21,46},{1758,s*116,28,9,22}});
            loft(1,hair,{{1650,s*52,122,16,17},{1680,s*53,133,13,14},
                {1696,s*30,145,33,12},{1706,s*18,146,19,9}});
            oval(1,hair,s*55,1798,130,36,7,9);
            // Wide ivory rims, tapered lenses and a thin reflected skyline.
            float x=s*61;
            loft(1,frame,{{1719,x,150,28,7},{1726,x,150,43,9},{1740,x,150,52,10},
                {1784,x,150,61,10},{1793,x,150,51,8}},16);
            loft(1,lens,{{1726,x,158,26,5},{1733,x,158,39,7},{1745,x,158,46,8},
                {1778,x,158,52,8},{1786,x,158,45,6}},16);
            bar(1,0x7b8085,x-5,1771,166,32,2,2);
            bar(1,0x959a9c,x-19,1775,166,10,3,2);
            bar(1,frame,s*118,1781,147,9,8,9);
            bar(1,frame,s*121,1778,81,5,6,69);
        }
        bar(1,frame,0,1781,155,17,6,5);
    }
    void voltHead(unsigned hair) {
        // Brushed-up crown with shorter, greying temples.
        oval(1,hair,0,1812,-67,125,116,78,16);
        loft(1,hair,{{1833,0,-5,126,137},{1885,0,0,133,143},
            {1928,0,-2,111,122},{1950,0,-5,68,81}},16);
        for(int i=-3;i<=3;i++) {
            float x=30*i,drop=3.f*i*i;
            loft(1,i%2?0x362d2d:hair,{{1859-drop,x,125-drop*1.6f,20,14},
                {1900-drop,x+3,117-drop,33,39},{1947-drop,x+9,62,28,66},
                {1961-drop,x+13,19,14,25}},10);
        }
        loft(1,hair,{{1598,0,79,51,50},{1619,0,60,86,81},
            {1640,0,49,108,103},{1659,0,41,105,96}},16);
        for(float s:{-1.f,1.f}) {
            loft(1,0x544743,{{1752,s*118,8,7,32},{1814,s*113,0,17,69},
                {1867,s*105,0,22,79}});
            oval(1,hair,s*54,1790,130,33,7,9);
            oval(1,0x814733,s*53,1757,130,28,11,9);
            oval(1,0xffe4cc,s*53,1757,136,22,6,6);
            oval(1,hair,s*51,1758,142,10,8,4);
            loft(1,hair,{{1634,s*62,97,37,35},{1670,s*81,84,32,43},
                {1705,s*101,61,20,39},{1768,s*115,25,10,20}});
            loft(1,hair,{{1677,s*59,132,8,10},{1695,s*34,143,34,13},
                {1707,s*17,146,21,9}},10);
        }
        oval(1,0x65332e,0,1677,145,52,18,10,16);
        for(int i=-3;i<=3;i++)
            bar(1,0xffefd9,i*12,1678+i*i,155-i*i,6,7,3);
        oval(1,0xa95c4b,0,1665,152,25,4,5);
        oval(1,hair,0,1655,144,20,8,8);
    }
    void sableHead(unsigned hair) {
        constexpr unsigned highlight=0xe7c078,beard=0xa5753d,wire=0x594136;
        oval(1,hair,0,1814,-65,124,119,82);
        loft(1,hair,{{1830,0,2,127,140},{1888,0,0,129,142},
            {1935,5,0,99,112},{1954,8,5,53,65}},16);
        for(int i=-3;i<=3;i++) {
            float x=32*i;
            loft(1,i%2?highlight:hair,{{1833.f-2*i*i,x,121.f-5*i*i,20,21},
                {1885,x+5,113.f-5*i*i,32,38},{1931.f-4*i*i,x+14,80.f-4*i*i,29,39},
                {1956.f-6*i*i,x+24,46,13,22}},8);
        }
        loft(1,beard,{{1588,0,89,40,43},{1608,0,69,78,82},
            {1647,0,52,109,103},{1666,0,48,104,93}},16);
        for(float s:{-1.f,1.f}) {
            oval(1,hair,s*113,1818,3,18,64,75);
            loft(1,beard,{{1621,s*62,93,38,36},{1675,s*83,80,32,55},
                {1728,s*105,49,16,38},{1796,s*116,24,9,30}},10);
            loft(1,beard,{{1650,s*55,125,18,17},{1689,s*52,136,13,13},
                {1702,s*31,145,32,12},{1710,s*17,146,17,8}},8);
            // Open wire rims keep the eyes visible through the glasses.
            for(float edge:{-1.f,1.f}) {
                float x=55*s;
                loft(1,wire,{{1737,x,157,9,3},{1742,x+edge*25,156,7,3},
                    {1751,x+edge*39,155,4,3},{1762,x+edge*43,154,3,3},
                    {1773,x+edge*37,155,5,3},{1780,x+edge*24,156,8,3},
                    {1783,x,157,10,3}},6);
            }
            bar(1,wire,s*102,1765,145,7,3,11);
            bar(1,wire,s*111,1765,74,3,3,66);
        }
        bar(1,wire,0,1766,157,14,3,3);
        oval(1,0x692f2a,0,1677,146,52,19,11,16);
        for(int i=-3;i<=3;i++)
            bar(1,0xfff4e4,i*12,1681+i*i,157-i*i,6,7,3);
        oval(1,0xb96754,0,1665,154,27,5,5);
    }
    void flintHead(unsigned hair) {
        // Close crop with a shallow widow's peak and tapered temples.
        loft(1,hair,{{1857,0,-1,118,135},{1888,0,-2,108,122},
            {1923,0,-4,82,94},{1939,0,-5,41,54}},20);
        loft(1,hair,{{1848,0,129,9,8},{1866,0,113,65,23},{1892,0,99,61,20}},12);
        oval(1,hair,0,1829,-68,121,99,75,16);
        for(float s:{-1.f,1.f}) {
            loft(1,hair,{{1760,s*118,19,6,20},{1810,s*111,-4,14,68},
                {1858,s*102,1,18,76},{1892,s*87,0,16,59}},10);
            loft(1,0x41312d,{{1633,s*59,95,33,40},{1664,s*83,87,26,39},
                {1703,s*103,54,17,33},{1752,s*117,29,6,17}},12);
            loft(1,hair,{{1664,s*54,127,10,12},{1690,s*38,141,25,13},
                {1706,s*19,145,22,9}},10);
        }
        // Blend silver streaks into the chin and keep the small gap in his smile.
        int first=int(tris.size());
        loft(1,0x493d39,{{1599,0,84,43,52},{1614,0,71,70,76},
            {1637,0,53,96,100},{1659,0,44,103,99}},24);
        for(int i=first;i<int(tris.size());i++) {
            auto& face=tris[i];
            auto v=verts[face.a];
            if(v.z>98 && (v.y<1637 || abs(v.x)<41))
                face.rgb=(i/2)%3?0x988b81:0x74665f;
        }
        oval(1,0x3a2421,0,1675,143,45,10,6,12);
        for(int i:{-3,-2,0,1,2,3}) bar(1,0xf1dbc3,10*i,1677,149,5,4,3);
        oval(1,0x995f4f,0,1666,146,33,4,4);
    }
    void flintTorso(unsigned skin) {
        // Shape the chest and waist on one continuous surface so the side
        // contour stays smooth as the spine twists during a strike.
        int start=int(verts.size());
        loft(0,skin,{{981,0,0,191,120},{1065,0,0,183,126},{1145,0,0,174,128},
            {1220,0,0,180,124},{1310,0,0,206,134},{1352,0,0,221,143},
            {1396,0,0,234,154},{1450,0,0,244,151},{1510,0,0,254,127},
            {1545,0,0,229,104},{1590,0,0,100,84}},32);
        for(int i=start;i<int(verts.size());i++) {
            auto& v=verts[i];
            if(v.z<0) continue;
            float x=(abs(v.x)-108)/87.f,y=(v.y-1396)/60.f;
            v.z+=short(32*expf(-x*x-y*y));
        }
        for(float s:{-1.f,1.f}) oval(0,0xa16a56,s*126,1380,155,11,8,4,8);
        oval(0,0x995f49,0,1121,128,10,6,4,8);
        band(0,0x22242c,0,1004,0,199,17,130);
        band(0,0x365b86,0,977,0,222,19,135);
        band(0,0x779ac0,0,962,0,223,4,136);
        oval(0,0xb59061,0,979,134,11,11,5,8);
    }
    void quartzHead(unsigned skin,unsigned hair) {
        // A high bridge and a full beard tapering down below the chin.
        constexpr unsigned beard=0x493127;
        loft(1,skin,{{1709,0,148,22,17},{1722,0,161,18,22},
            {1753,0,146,14,14},{1788,0,134,10,9}},10);
        loft(1,beard,{{1584,0,104,39,42},{1597,0,85,69,72},
            {1628,0,64,94,99},{1657,0,54,103,104},{1673,0,46,106,89}},16);
        bar(1,0x773f30,0,1677,148,33,5,6);
        for(float s:{-1.f,1.f}) {
            loft(1,beard,{{1623,s*54,109,33,34},{1666,s*71,97,33,47},
                {1702,s*96,63,24,40},{1749,s*113,33,10,24}},10);
            loft(1,beard,{{1661,s*54,135,14,13},{1689,s*39,149,27,15},
                {1704,s*18,148,21,12}},10);
            oval(1,0x231e22,s*138,1732,10,7,11,10,8);
        }

        // Staggered waves around the crown and down the nape. Leave the
        // forehead and earlobes open, with lighter tips on the outer curls.
        oval(1,hair,0,1864,-12,151,125,159,16);
        oval(1,hair,0,1750,-98,134,130,89,14);
        constexpr unsigned tones[]={0x73513b,0x593e32,0x856047,0x674836,0x906c4b};
        auto curl=[&](float x,float y,float z,float r,int i) {
            float sway=i%2?r*.38f:-r*.38f;
            loft(1,tones[i%5],{{y-r,x+sway,z,r*.45f,r*.54f},
                {y-r*.5f,x-sway*.4f,z+r*.12f,r*.94f,r*.97f},
                {y+r*.12f,x-sway*.67f,z,r,r},
                {y+r*.69f,x+sway*.4f,z,r*.84f,r*.83f},
                {y+r,x+sway,z,r*.43f,r*.5f}},8);
        };
        for(int i=0;i<16;i++) {
            float a=i*PI/8,front=cosf(a),side=sinf(a);
            curl(125*side,1825+37*front+9*sinf(5*a),138*front-13,44+6*sinf(3*a),i);
            curl(94*sinf(a+.19f),1918+9*cosf(3*a),99*cosf(a+.19f)-8,52,i+7);
            if(front<-.1f) {
                curl(114*side,1853+13*sinf(4*a),137*front-19,44,i+2);
                curl(126*side,1760+10*sinf(3*a),132*front-31,43,i+11);
                curl(108*side,1694+29*side*side,114*front-47,41,i+5);
            }
        }
        for(int i=0;i<7;i++)
            curl(51*sinf(i*.90f),1953+8*cosf(i*2.f),52*cosf(i*.90f),45,i+4);
    }
    void quartzCardigan(unsigned wool) {
        constexpr unsigned cream=0xf0dbac,edge=0x513839;
        // The shirt and the two open knit edges follow the torso through turns.
        // A curved front panel shared by the fabric and its printed motifs.
        auto shirt=[](float x,float y) {
            float z=y<1150?162-(y-999)*.035f:y<1400?157+(y-1150)*.105f:183.25f-(y-1400)*.22f;
            return z-.00155f*x*x;
        };
        auto patch=[&](float x,float y,float u,float v,float w,float h,float a,float b,unsigned color) {
            unsigned short start=static_cast<unsigned short>(verts.size());
            auto point=[&](float px,float py) {
                verts.push_back({short(px),short(py),short(shirt(px,py)+(color==cream?0:3)),0,0,0,0});
            };
            point(x,y); point(u,v); point(w,h); point(a,b);
            tris.push_back({start,(unsigned short)(start+1),(unsigned short)(start+2),color});
            tris.push_back({start,(unsigned short)(start+2),(unsigned short)(start+3),color});
        };
        for(int row=0;row<14;row++) {
            float y=999+row*40.f;
            auto width=[](float h){return 91.f+std::max(0.f,(h-1140)*.074f);};
            for(int col=-5;col<5;col++) {
                float l=col*.2f,r=(col+1)*.2f;
                patch(l*width(y),y,r*width(y),y,r*width(y+40),y+40,l*width(y+40),y+40,cream);
            }
        }
        for(float s:{-1.f,1.f}) {
            loft(0,edge,{{916,s*115,119,23,20},{1090,s*90,134,20,18},
                {1270,s*102,147,19,21},{1430,s*130,133,24,26},
                {1535,s*129,101,27,26},{1585,s*92,65,24,27}},10);
            loft(0,cream,{{1473,s*69,158,6,8},{1530,s*66,137,42,21},
                {1578,s*73,98,24,19}},6);
        }
        loft(0,wool,{{912,0,0,239,161},{965,0,0,236,155},{1120,0,0,187,136}},16);
        // Small sprigs printed on the cream fabric.
        for(int row=0;row<6;row++) for(int col=0;col<3;col++) {
            float x=(col-1)*53.f+(row%2?7:-7),y=1038+row*80.f;
            unsigned leaf=(row+col)%3?0x414343:0xa07b45;
            patch(x-4,y-25,x+1,y-25,x+5,y+27,x,y+25,leaf);
            patch(x,y-10,x+16,y+2,x+20,y+18,x+3,y+7,leaf);
            patch(x,y-6,x-5,y+12,x-21,y+21,x-16,y+6,leaf);
        }
    }
    void onyx(const Look& look) {
        auto skin=look.skin,hair=look.hair,navy=look.shirt,denim=look.pants,red=look.accent;
        constexpr unsigned cotton=0xe3e6ec,ink=0x191921;
        // Shared rings keep the stripes continuous around the body and sleeves.
        auto striped=[&](int joint,std::initializer_list<Ring> rings) {
            size_t start=tris.size();
            loft(joint,cotton,rings,20);
            for(size_t i=start;i<tris.size();++i) {
                auto& f=tris[i];
                int y=(verts[f.a].y+verts[f.b].y+verts[f.c].y)/3;
                if(((y-960)/52)%2) f.rgb=navy;
            }
        };
        striped(0,{{960,0,3,214,151},{1012,0,5,215,146},{1064,0,4,204,138},
            {1116,0,2,192,132},{1168,0,0,187,131},{1220,0,0,192,136},
            {1272,0,0,203,143},{1324,0,0,215,149},{1376,0,0,226,154},
            {1428,0,0,235,155},{1480,0,0,246,145},{1532,0,0,240,120},{1584,0,0,107,91}});
        band(0,cotton,0,1576,0,121,13,101);
        band(1,skin,0,1622,0,73,77,77);
        // Faded round chest graphic with a broken inner ring.
        oval(0,0x354653,0,1336,147,83,85,10,22);
        for(int i=0;i<24;i++) {
            float a=2*PI*i/24;
            if(i%7) oval(0,0x829097,61*sinf(a),1336+61*cosf(a),155,6,6,3,6);
        }
        for(int i=0;i<16;i++) {
            float a=i*.49f,r=8+2.5f*i;
            oval(0,0x73848b,r*cosf(a),1336+r*sinf(a),157,7,6,3,6);
        }
        loft(0,denim,{{862,0,0,161,101},{933,0,0,203,132},{983,0,0,194,123}});
        band(0,0x733532,0,955,0,204,7,136);
        for(int k=0;k<2;k++) {
            float s=k?1.f:-1.f,x=112*s;
            int thigh=2+k,leg=4+k,foot=6+k,arm=8+k,fore=10+k;
            loft(thigh,denim,{{509,x,0,84,91},{692,x,0,94,106},
                {876,x,0,108,127},{975,97*s,0,96,113}},16);
            oval(leg,denim,x,532,5,83,57,87);
            loft(leg,denim,{{133,x,0,72,81},{182,x,0,76,84},{223,x,-5,68,75},
                {372,x,-14,83,90},{469,x,-4,80,83},{553,x,0,81,86}},16);
            band(leg,0x393b44,x,145,0,76,10,85);
            loft(foot,0xe8dac6,{{10,x,58,83,169},{39,x,58,87,174}},16);
            loft(foot,red,{{38,x,58,86,173},{85,x,54,82,163},
                {108,x,35,76,137},{151,x,-4,68,89}},16);
            oval(foot,0xd85857,x,133,71,50,44,44);
            for(int i=0;i<4;i++) bar(foot,ink,x,109+i*12,168-i*18,46-i*2,4,7);
            striped(arm,{{1154,321*s,-35,75,82},{1168,321*s,-35,79,84},
                {1220,319*s,-29,81,90},{1272,312*s,-22,85,92},{1324,300*s,-15,87,95},
                {1376,285*s,-8,92,100},{1428,265*s,0,99,108},{1480,250*s,0,101,104},
                {1532,243*s,0,81,81},{1561,224*s,0,41,48}});
            loft(fore,skin,{{863,337*s,55,46,54},{965,332*s,23,55,64},{1101,326*s,-16,69,74}},14);
            striped(fore,{{1046,332*s,0,78,87},{1064,331*s,-2,82,90},
                {1116,327*s,-19,80,86},{1168,321*s,-35,80,83},{1206,321*s,-35,65,69}});
            if(k) {
                band(fore,ink,334,911,40,55,23,64);
                oval(fore,ink,384,911,48,14,36,33);
                oval(fore,0x43515b,396,911,48,5,27,25);
            }
            oval(fore,skin,340*s,805,77,55,78,67);
            oval(fore,skin,298*s,818,111,23,43,31);
        }
        // Shaved dome, narrow cheeks and a low, tapered beard.
        loft(1,skin,{{1617,0,48,59,72},{1660,0,31,88,103},{1715,0,12,108,124},
            {1755,0,6,110,128},{1791,0,4,112,136},{1838,0,-1,111,132},
            {1873,0,-5,103,123},{1906,0,-7,85,103},{1931,0,-9,58,72},
            {1944,0,-10,26,34},{1946,0,-10,9,13}},28);
        loft(1,hair,{{1563,0,105,32,43},{1584,0,90,63,68},{1629,0,55,91,105},
            {1657,0,47,99,101},{1672,0,40,89,93}},20);
        oval(1,0x713b32,0,1668,147,36,6,5);
        for(float s:{-1.f,1.f}) {
            oval(1,skin,111*s,1737,7,17,38,20);
            oval(1,0x904a35,116*s,1737,21,8,23,6);
            oval(1,0xe6d7b9,116*s,1709,23,5,5,4);
            loft(1,hair,{{1610,58*s,77,33,62},{1654,67*s,79,33,59},
                {1693,85*s,62,25,48},{1724,98*s,39,14,36},{1757,106*s,23,6,16}});
            loft(1,hair,{{1655,46*s,128,13,16},{1682,38*s,141,25,16},
                {1699,21*s,144,26,13},{1706,15*s,141,14,9}});
            oval(1,0x85452f,47*s,1756,122,30,14,9);
            oval(1,0xe2c2a5,47*s,1756,127,24,7,6);
            oval(1,ink,45*s,1756,133,9,9,4);
            loft(1,hair,{{1775,29*s,136,16,6},{1787,49*s,130,37,11},{1795,56*s,126,24,9}});
            oval(1,skin,16*s,1715,148,12,9,11);
        }
        loft(1,skin,{{1705,0,146,11,14},{1717,0,152,18,22},{1779,0,132,11,11}},14);
    }
    void slate(const Look& look) {
        auto skin=look.skin,hair=look.hair,tee=look.shirt,denim=look.pants,white=look.accent;
        constexpr unsigned seam=0xc7cdda,sole=0x282930,lace=0x36383f,black=0x16171e;
        // A soft diagonal hem drapes over the belt.
        int hem=int(verts.size());
        loft(0,tee,{{934,0,8,242,165},{962,0,10,238,164},{1024,0,13,227,155},
            {1058,0,15,233,161},{1098,0,13,223,155},{1225,0,13,219,156},
            {1370,0,3,247,170},{1470,0,0,259,150},{1528,0,0,250,126},
            {1563,0,-2,176,108},{1580,0,-2,108,93}},24);
        loft(0,seam,{{935,0,8,243,166},{944,0,8,242,166}},24);
        for(int i=hem;i<int(verts.size());i++) {
            auto& v=verts[i];
            if(v.y<1100) v.y-=short((1100-v.y)*.00085f*v.x);
        }
        band(1,skin,0,1623,4,84,73,86);
        loft(0,seam,{{1571,0,0,119,105},{1584,0,0,113,101},{1591,0,0,99,91}},20);
        // OCEAN & EARTH, in five rows of small strokes following the chest.
        constexpr unsigned letters[][5]={
            {7,5,5,5,7},{7,4,4,4,7},{7,4,6,4,7},{2,5,7,5,5},{5,7,7,7,5},
            {2,5,2,5,3},{7,4,6,4,7},{2,5,7,5,5},{6,5,6,5,5},{7,2,2,2,2},{5,5,7,5,5}
        };
        auto print=[&](float x,float y,float height,unsigned ink) {
            unsigned short a=static_cast<unsigned short>(verts.size()),b=a+1,c=a+2,d=a+3;
            for(float py:{y,y+height}) for(float px:{x-3,x+3}) {
                float z=176-(py-1370)*.23f-px*px*.00143f;
                verts.push_back({short(px),short(py),short(lroundf(z)),0,0,0,0});
            }
            tris.push_back({a,b,c,ink});
            tris.push_back({c,b,d,ink});
        };
        for(int col=0;col<43;col++) {
            float x=(col-21)*6.f;
            for(int row=0;row<5;row++) {
                if(!(letters[col/4][row] & (4>>(col%4)))) continue;
                print(x,1412-row*5.f,5,0x232d48);
            }
            print(x,1381,4,0x933a4d);
        }
        loft(0,denim,{{803,0,0,174,113},{901,0,0,222,144},{980,0,0,213,135}},18);
        // Follow the right thigh so the belt end stays above the moving jeans.
        loft(3,black,{{768,86,137,22,7},{843,83,141,22,7},{930,86,142,22,7},
            {958,86,118,22,7}},8);
        bar(3,0xb5aa94,86,777,144,20,6,3);
        for(int k=0;k<2;k++) {
            float s=k?1.f:-1.f,x=112*s;
            int thigh=2+k,leg=4+k,foot=6+k,arm=8+k,fore=10+k;
            // Overlapping denim at the knee keeps the joint covered during kicks.
            loft(thigh,denim,{{494,x,1,104,109},{575,x,2,108,116},
                {768,x,-2,117,132},{888,x,0,119,141},{980,97*s,0,110,127}},16);
            oval(leg,denim,x,531,4,104,82,111,16);
            loft(leg,denim,{{127,x,10,99,104},{157,x,7,109,112},
                {180,x,-3,98,101},{203,x,2,103,107},{232,x,-5,97,101},
                {391,x,-8,105,111},{491,x,1,100,107},{548,x,0,103,110}},16);
            band(leg,0x25435e,x,132,10,101,8,106);
            loft(thigh,0x24425e,{{520,s*214,0,5,10},{760,s*227,0,5,11},{931,s*225,0,5,11}},6);
            loft(leg,0x24425e,{{158,s*218,7,5,10},{230,s*206,-5,5,10},
                {391,s*214,-8,5,10},{520,s*212,1,5,10}},6);
            loft(thigh,0x426688,{{837,s*197,96,5,5},{874,s*166,126,5,5},
                {906,s*120,139,5,5},{964,s*97,128,5,5}},6);
            // Black trainers with a separate heel, padded tongue and raised laces.
            loft(foot,sole,{{9,x,57,84,171},{24,x,57,89,175},{44,x,57,89,175}},16);
            loft(foot,0x13151a,{{42,x,57,88,174},{78,x,55,86,166},{93,x,41,81,147},
                {134,x,-2,74,97},{151,x,-6,71,87}},16);
            oval(foot,black,x,129,64,51,38,46);
            for(int i=0;i<4;i++) bar(foot,lace,x,105+11*i,162-18*i,44-i*2,4,7);
            // Dropped shoulders, loose short sleeves and bare forearms.
            loft(arm,skin,{{1133,321*s,-35,69,74},{1250,314*s,-28,79,85},
                {1374,292*s,-11,81,90}},14);
            loft(arm,tee,{{1324,303*s,-18,93,101},{1351,298*s,-15,93,105},
                {1456,260*s,0,101,114},{1527,245*s,0,84,93},{1560,223*s,0,45,59}},16);
            loft(arm,seam,{{1322,303*s,-18,94,102},{1330,302*s,-17,94,102}},16);
            loft(fore,skin,{{862,333*s,54,47,55},{943,332*s,31,53,64},
                {1088,327*s,-13,73,78},{1178,321*s,-34,72,75},{1210,321*s,-36,56,61}},14);
            // Keep the palm centre aligned with the two-handed weapon grip.
            oval(fore,skin,340*s,805,77,55,78,67);
            oval(fore,skin,298*s,818,111,23,43,31);
            for(int i=0;i<4;i++)
                oval(fore,skin,(310+i*18)*s,767+abs(1-i)*5,100,14,39,23,8);
        }

        // Broad cheekbones taper to a narrower, rounded jaw.
        loft(1,skin,{{1604,0,81,40,59},{1619,0,57,67,89},{1646,0,39,91,107},
            {1671,0,28,102,121},{1704,0,16,112,130},{1737,0,9,119,136},
            {1760,0,5,120,133},{1788,0,2,120,143},{1825,0,0,119,141},
            {1863,0,0,115,132},{1901,0,-4,99,115},{1927,0,-5,65,77}},32);
        for(int s:{-1,1}) {
            oval(1,skin,117*s,1732,5,17,36,20);
            oval(1,0x91543e,122*s,1733,17,8,22,6);
            // The outer brow bends down around the temple.
            strip(hair,{{20,1787,1794,146},{33,1789,1802,142},{57,1792,1805,131},
                {70,1790,1801,121},{85,1781,1787,105},{90,1778,1780,98}},s);
            strip(0x985f48,{{23,1756,1766,139},{38,1750,1771,134},{52,1749,1774,127},
                {67,1751,1770,117},{79,1757,1762,106}},s);
            strip(0xf0d6bb,{{24,1759,1761,140},{38,1757,1765,135},{51,1757,1768,129},
                {65,1757,1766,120},{77,1758,1760,109}},s);
            strip(0x452722,{{23,1759,1761,141},{38,1765,1769,136},{51,1768,1772,130},
                {65,1766,1770,121},{79,1758,1761,108}},s);
            oval(1,0x583629,s*49,1763,130,10,7,5,12);
            oval(1,0x241e20,s*49,1763,135,6,6,3,10);
            oval(1,white,s*49-3,1765,138,2,2,1,8);
            oval(1,skin,18*s,1705,149,12,10,13);
            oval(1,0x6f382a,16*s,1701,160,7,3,4,8);
            strip(0xa06850,{{50,1666,1672,136},{56,1670,1674,132},{61,1681,1684,127}},s);
        }
        loft(1,skin,{{1696,0,147,11,12},{1704,0,154,19,21},{1716,0,155,17,23},
            {1736,0,144,14,21},{1766,0,135,11,16},{1790,0,136,14,10}},16);
        // Closed lips, with one corner slightly higher than the other.
        strip(0x9b5647,{{-52,1669,1672,135},{-32,1660,1673,146},{-13,1657,1675,151},
            {0,1656,1673,152},{16,1657,1674,151},{35,1662,1674,145},{53,1671,1675,135}});
        strip(0x633831,{{-52,1669,1672,136},{-31,1667,1670,148},{0,1665,1669,154},
            {30,1667,1670,149},{53,1671,1675,136}});
        strip(0xbd7861,{{-31,1661,1666,148},{0,1657,1665,154},{29,1662,1666,149}});
        // Keep the cheeks and upper lip clear. A narrow central strip joins
        // the chin beard, leaving skin visible on either side.
        loft(1,hair,{{1569,0,111,34,27},{1580,0,101,56,47},{1602,0,89,69,67},
            {1617,0,87,66,67},{1626,0,107,41,41}},24);
        loft(1,hair,{{1609,0,148,22,9},{1626,0,146,13,8},{1648,0,144,12,7}},12);
        for(float s:{-1.f,1.f})
            loft(1,hair,{{1593,46*s,104,19,33},{1610,52*s,105,17,37},
                {1628,56*s,106,12,27},{1644,58*s,115,5,11}},12);
        // Close buzz cut with a higher hairline at the temples.
        oval(1,0x58433e,0,1807,-69,118,104,78,24);
        for(float s:{-1.f,1.f})
            loft(1,0x674c42,{{1765,117*s,2,5,25},{1810,111*s,0,12,66},
                {1860,100*s,0,18,76},{1890,89*s,0,15,65}},16);
        loft(1,0x393034,{{1864,0,-11,116,130},{1890,0,-4,110,128},
            {1918,0,-5,88,103},{1936,0,-5,58,68},{1943,0,-5,24,31}},32);
    }
    Outfit()=default;
    explicit Outfit(Survivor id) {
        using S=Survivor;
        if(id==S::Flux) {
            verts.assign(std::begin(vertices),std::end(vertices));
            tris.assign(std::begin(faces),std::end(faces));
            return;
        }
        if(id==S::Glint) {
            glint(looks[int(id)]);
            return;
        }
        if(id==S::Onyx) {
            onyx(looks[int(id)]);
            return;
        }
        if(id==S::Slate) {
            slate(looks[int(id)]);
            return;
        }
        if(id==S::Summit) {
            summit(looks[int(id)]);
            return;
        }
        auto [name,height,b,skin,hair,top,pants,trim]=looks[int(id)];
        constexpr unsigned dark=0x222332,white=0xfff4de,gold=0xe5ac48;
        bool vex=id==S::Vex;
        bool prism=id==S::Prism;
        bool diver=id==S::Sable;
        constexpr unsigned ocean=0x126692;
        bool flint=id==S::Flint;
        bool quartz=id==S::Quartz;
        bool ember=id==S::Ember;
        bool zephyr=id==S::Zephyr;
        bool volt=id==S::Volt;
        bool plainTrim=flint || vex || prism || diver || quartz || ember || zephyr || volt;
        bool flip=vex || zephyr || quartz;
        bool shorts=flint || (flip && !quartz) || prism || ember || volt || id==S::Drift;
        bool tank=flint;
        bool jacket=quartz || id==S::Helix || id==S::Drift;
        float gut=vex?22.f:0.f;
        float waist=185*b+gut;
        if(flint) flintTorso(skin);
        else loft(0,top,{{953,0,0,212*b+gut*.4f,148},{1100,0,gut*.53f,waist,132+gut*.8f},
            {1220,0,gut*.53f,waist,139+gut*.8f},{1420,0,0,235*b,161},
            {1523,0,0,257*b,128},{1585,0,0,119,95}},16);
        if(!plainTrim) band(0,id==S::Helix?0x211e20:trim,0,987,0,222*b+gut*.48f,14,155+gut*.27f);
        // Bridge the hips beneath the shirt as the legs move independently.
        loft(0,pants,{{874,0,0,166*b,94},{934,0,0,208*b,124},{988,0,0,204*b,124}});
        if(!flint) band(0,(plainTrim || id==S::Helix)?top:trim,0,1570,0,126,17,110);
        band(1,skin,0,1632,7,79,90,80);
        for(int k=0;k<2;k++) {
            float side=k?1.f:-1.f,x=112*side;
            int thigh=2+k,leg=4+k,foot=6+k,arm=8+k,fore=10+k;
            unsigned calf=shorts?skin:pants;
            loft(thigh,pants,{{509,x,0,86*b,91},{665,x,0,101*b,105},
                {890,x,0,113*b,128},{984,x*.85f,0,92*b,104}});
            if(flint) {
                // Washed denim with double stitching and a turned hem.
                int first=int(tris.size());
                loft(thigh,pants,{{498,x,0,105,110},{513,x,0,109,113},{640,x,0,114,121},
                    {762,x,0,121,129},{871,x,0,123,137},{952,x*.86f,0,109,124}},20);
                for(int i=first;i<int(tris.size());i++) {
                    auto& face=tris[i];
                    auto v=verts[face.a];
                    if(v.z>80 && v.y>=513 && v.y<871) face.rgb=v.z>111?0x729cca:0x5987b3;
                }
                // Anchor the cuff below the knee so it follows the calf on kicks.
                loft(leg,pants,{{440,x,-7,108,112},{505,x,0,110,114},{546,x,1,105,110}});
                oval(leg,pants,x,522,0,109,95,112,16);
                band(leg,0x335d8a,x,456,-7,113,16,118);
                for(float y:{447.f,466.f}) band(leg,trim,x,y,-7,114,2,119);
                loft(thigh,trim,{{824,x+side*78,107,4,4},{861,x+side*43,130,4,5},
                    {904,x+side*25,128,4,5},{942,x+side*20,119,4,5}},6);
            } else if(volt) {
                loft(thigh,pants,{{493,x,0,108,115},{680,x,0,112,121},{890,x,0,122,138}});
                band(thigh,top,x,508,0,110,16,117);
                if(k) bar(thigh,0x555353,x+108,831,32,12,34,21);
            } else if(prism || ember) {
                loft(thigh,pants,{{474,x,0,105,111},{665,x,0,108,118},{890,x,0,113,128}});
                band(thigh,ember?0x45454a:trim,x,487,0,106,5,113);
            } else if(shorts) band(thigh,trim,x,543,0,91*b,14,97);
            loft(leg,calf,{{76,x,0,58*b,69},{218,x,-9,67*b,71},
                {388,x,-14,85*b,94},{562,x,0,79*b,85}});
            if(!flint) oval(leg,calf,x,534,9,82*b,62,86);
            if(quartz) {
                loft(leg,pants,{{103,x,0,86,96},{158,x,0,89,99},{355,x,-10,90,103},{539,x,0,85,94}});
                band(leg,0x776653,x,124,0,89,9,99);
            }
            bool boots=id==S::Helix;
            if(boots) band(leg,dark,x,199,0,83,117,98);
            band(foot,ember?0x302c29:flip || diver?pants:white,x,23,58,86,15,175);
            unsigned shoe=flint?0x323543:ember?0x655540:flip?skin:boots || prism?dark:top;
            loft(foot,shoe,{{34,x,57,84,170},{flip?66.f:94.f,x,54,81,164},
                {flip?106.f:141.f,x,0,66,87}});
            if(volt) {
                band(leg,0xf4f4f8,x,179,-4,74,65,81);
                band(leg,0xd8dce5,x,230,-5,76,8,83);
                for(int i=0;i<3;i++) bar(foot,0x30323a,x,104+i*10,144-i*25,41,4,7);
            } else if(ember) {
                band(leg,trim,x,151,0,66,16,77);
                for(int i=0;i<3;i++) bar(foot,0xd6c09a,x,104+i*10,144-i*25,41,4,7);
            } else if(diver) {
                band(leg,top,x,151,0,67,58,82);
                band(leg,trim,x,207,0,68,5,83);
                oval(leg,0x374553,x,506,75,67,96,28);
                loft(thigh,ocean,{{584,x+side*75,0,12,34},{758,x+side*90,0,16,57},
                    {907,x+side*94,0,14,42}});
            } else if(flip) {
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
            if(diver) {
                loft(arm,ocean,{{1340,side*296,-14,85,99},{1460,shoulder,0,102,111},
                    {1536,shoulder,0,86,90},{1569,shoulder,0,48,54}});
                band(arm,trim,side*296,1340,-14,88,6,101);
            } else if(!tank && !jacket) {
                if(prism)
                    loft(arm,skin,{{1138,elbow,-35,76,84},{1195,elbow,-26,86,97},
                        {1258,side*315,-12,96,107},{1320,side*304,-19,91,99}},16);
                else loft(arm,skin,{{1138,elbow,-35,74*b,81*b},{1320,side*304,-20,88*b,96*b}});
                band(arm,plainTrim?top:trim,side*304,1325,-19,93*b,15,102*b);
            }
            unsigned cuff=jacket || diver?top:skin;
            loft(fore,cuff,{{870,side*330,50,54*b,65*b},{1055,side*331,0,76*b,86*b},
               {1185,elbow,-35,78*b,82*b},{1221,elbow,-35,60*b,65*b}});
            if(diver) {
                band(fore,pants,side*330,903,42,62,34,75);
                band(fore,trim,side*330,937,35,64,5,77);
            } else if(flint && k==1) {
                band(fore,0x58372b,side*330,891,45,62,5,75);
            } else if(quartz) {
                band(fore,0x352526,side*330,901,43,60,35,72);
            } else if(id==S::Helix) {
                band(arm,trim,side*279,1405,-6,117,11,126);
                band(arm,0x211d20,side*279,1385,-6,117,8,125);
                band(fore,0x211d20,side*330,901,44,70,33,80);
                band(fore,0x59463b,side*330,938,36,75,5,85);
            } else if(!plainTrim) band(fore,trim,side*330,923,38,66*b,19,78*b);
            oval(fore,skin,side*340,805,77,67,82,80);
            oval(fore,skin,side*288,825,120,29,46,34,8);
        }
        // Clothing details follow the chest rather than the head or sleeves.
        if(prism) {
            prismPrint();
            prismHead(skin);
            return;
        } else if(volt) {
            // Open polo collar, short zip and embroidered chest patch.
            loft(0,skin,{{1496,0,144,5,6},{1540,0,114,51,23},{1590,0,67,74,40}});
            for(float s:{-1.f,1.f})
                loft(0,0x222733,{{1478,s*81,140,6,6},{1530,s*76,121,46,18},
                    {1588,s*88,53,33,37}},8);
            loft(0,0xd6dce5,{{1409,0,161,4,4},{1496,0,139,5,6}},6);
            bar(0,0xb3c2ce,121,1458,133,42,5,9);
            bar(0,0x80909e,121,1442,137,25,4,8);
            bar(0,trim,121,1416,143,45,11,8);
            oval(0,0x9f3842,127,1426,145,25,11,7);
        } else if(id==S::Helix) {
            // Leather jacket, brass zip, shoulder piping and embroidered badge.
            band(0,trim,0,1405,0,269,10,165);
            band(0,0x211d20,0,1385,0,266,8,164);
            loft(0,0x16161b,{{1260,0,149,12,9},{1470,0,154,108,14},{1555,0,110,98,20}});
            bar(0,0x94362d,0,1538,134,84,8,8);
            bar(0,trim,0,1110,142,5,144,8);
            bar(0,trim,0,1202,158,10,21,6);
            oval(0,0x806039,178,1470,115,65,39,19);
            oval(0,trim,178,1470,131,39,23,6);
            oval(0,0x554333,178,1470,136,30,16,5);
            for(int i=0;i<4;i++) {
                float x=57+42*i,z=161-.0015f*x*x;
                bar(0,trim,x,1310,z,5,46,8);
                if(!i) {
                    bar(0,trim,x+24,1310,z-4,5,46,8);
                    bar(0,trim,x+12,1310,z,12,5,8);
                } else if(i>=2) bar(0,trim,x+11,1269,z-6,14,5,8);
            }
            scarf();
        } else if(diver) {
            band(0,pants,0,1596,0,100,31,100);
            band(0,trim,0,1622,0,101,5,101);
            for(float s:{-1.f,1.f}) {
                loft(0,ocean,{{1006,s*165,57,22,28},{1190,s*143,70,32,36},
                    {1390,s*163,85,48,39},{1520,s*195,53,49,54}});
                loft(0,trim,{{1070,s*138,86,5,8},{1220,s*116,104,6,9},
                    {1390,s*117,133,6,9},{1520,s*155,101,6,9}},8);
            }
            // Back zipper and pull tab.
            loft(0,0x536578,{{1000,0,-142,7,6},{1100,0,-130,7,6},{1220,0,-137,7,6},
                {1420,0,-159,7,6},{1523,0,-127,7,6},{1585,0,-99,7,6}},8);
            bar(0,trim,0,1537,-127,12,23,6);
        } else if(quartz) {
            quartzCardigan(top);
        } else if(zephyr) {
            // Dark piping and a strand of alternating wood and metal beads.
            for(float s:{-1.f,1.f}) {
                loft(0,hair,{{1424,0,161,9,7},{1504,s*85,125,10,8},{1576,s*115,53,10,9}},8);
                loft(0,0xffe3a0,{{1473,s*77,140,8,8},{1530,s*120,105,49,16},
                    {1580,s*100,49,29,19}},8);
            }
            for(int i=-8;i<=8;i++) {
                float angle=i*.18f;
                oval(0,i%4==0?0xc9aa81:i%2?0x27242a:0x684436,
                    108*sinf(angle),1588-74*cosf(angle),141*cosf(angle),11,10,10,8);
            }
            zephyrHead(skin,hair);
            return;
        } else if(id==S::Drift || id==S::Cinder) {
            for(int i=0;i<2;i++) loft(0,i?trim:pants,{{1260.f+i*48,-167,82,20,9},
                {1320.f+i*48,-95,138,27,9},{1390.f+i*48,0,157,28,9},
                {1460.f+i*48,106,123,30,10},{1500.f+i*48,167,76,22,9}},6);
        }
        // Face, ears, brows, nose and jaw.
        if(vex) {
            vexHead(skin,hair);
            return;
        }
        if(id==S::Helix) {
            helixHead(skin,hair);
            return;
        }
        bool rugged=ember || volt || id==S::Flint;
        float jaw=rugged?105.f:id==S::Cinder?99.f:84.f;
        loft(1,skin,{{1625,0,52,62,72},{1669,0,34,jaw,103},{1750,0,15,123,130},
            {1838,0,8,119,129},{1903,0,1,92,102},{1931,0,-5,47,62}},16);
        for(float s:{-1.f,1.f}) {
            oval(1,skin,s*120,1740,4,21,39,25);
            if(id==S::Cinder) continue;
            if(volt) continue;
            bar(1,white,s*51,1761,137,24,10,6);
            bar(1,dark,s*48,1761,145,10,12,4);
            bar(1,hair,s*54,1791,135,31,rugged?10.f:7.f,9);
        }
        if(quartz) {
            quartzHead(skin,hair);
            return;
        }
        loft(1,skin,{{1711,0,148,21,17},{1725,0,153,18,21},{1779,0,135,9,8}},8);
        if(volt) {
            voltHead(hair);
            return;
        }
        if(id==S::Drift) {
            driftHead(hair);
            return;
        }
        if(diver) {
            sableHead(hair);
            return;
        }
        bar(1,0x713e34,0,1680,140,36,5,5);
        if(id==S::Flint) {
            flintHead(hair);
            return;
        }
        if(id==S::Cinder) {
            cinderHeadwear();
            oval(1,hair,0,1659,136,11,7,5);
            loft(1,0x59504b,{{1600,0,87,34,44},{1613,0,73,69,71},
                {1633,0,61,91,80},{1646,0,55,88,71}},16);
            for(float s:{-1.f,1.f}) {
                loft(1,hair,{{1682,s*49,128,5,5},{1695,s*27,139,26,8},
                    {1703,s*15,143,15,5}},8);
                loft(1,0x69544a,{{1623,s*61,92,23,29},{1653,s*84,74,14,34},
                    {1692,s*101,49,6,14}},8);
                for(int i=0;i<5;i++) {
                    float x=6+12*i,z=144-x*x/150;
                    loft(1,i%2?0x928982:0xc0bab2,{{1604.f+i*3,s*x*.8f,z-13,4,5},
                        {1619.f+i*2,s*x,z,8,5},{1641.f-i%3*4,s*x,z-7,5,4}},6);
                }
            }
        }
        if(ember) {
            // Taper the beard into the sideburns and leave the lip exposed.
            loft(1,hair,{{1598,0,90,44,43},{1617,0,69,79,79},
                {1645,0,49,105,102},{1660,0,40,109,96}},16);
            oval(1,hair,0,1660,139,18,10,8);
            for(float s:{-1.f,1.f}) {
                loft(1,hair,{{1633,s*61,100,35,35},{1671,s*80,85,32,40},
                    {1709,s*102,57,19,40},{1778,s*116,26,10,20}});
                loft(1,hair,{{1650,s*52,122,14,12},{1687,s*48,136,12,10},
                    {1698,s*27,144,32,12},{1708,s*17,146,17,8}},8);
            }
        }
        if(!ember) {

            if(id==S::Cinder) {
                loft(1,hair,{{1843,0,6,124,134},{1907,0,1,96,106},{1939,0,-5,50,65}},16);
                oval(1,hair,0,1834,-63,122,94,75);
                for(float s:{-1.f,1.f}) oval(1,hair,s*111,1826,-2,15,54,81);
            } else {
                loft(1,hair,{{1818,0,-19,130,132},{1872,0,6,132,145},
                    {1930,0,0,103,109},{1949,0,-5,51,70}});
                oval(1,hair,0,1795,-72,124,93,77);
            }
        }
        if(ember) {
            // Open rectangular rims keep the eyes visible in the portrait.
            constexpr unsigned frame=0x262126;
            for(float s:{-1.f,1.f}) {
                bar(1,frame,s*58,1786,153,48,5,4);
                bar(1,frame,s*58,1737,153,46,3,4);
                for(float x:{14.f,102.f}) bar(1,frame,s*x,1762,153,4,24,4);
                bar(1,frame,s*110,1778,78,5,5,76);
            }
            bar(1,frame,0,1773,154,14,4,4);
            oval(1,0x542e2b,0,1680,143,43,15,9);
            loft(1,white,{{1675,0,150,18,4},{1681,0,151,32,4},{1686,0,151,36,4}});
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
