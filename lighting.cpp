#include "lighting.h"
#include "streaming.h"
#include "facades.h"
#include <rlgl.h>
#include <raymath.h>
#include <algorithm>
#include <cmath>
#include <limits>

namespace {
constexpr int resolution=3072;
constexpr int shadowSlot=7,waterSlot=6,trackSlot=5,coverageSlot=4,lightsSlot=3;
constexpr char vertexShader[]=R"glsl(
#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;
out vec3 surfaceNormal;
in vec2 vertexTexCoord;
in vec4 vertexColor;
uniform mat4 mvp;
uniform vec3 sectionOffset;
out vec3 world;
out vec3 tint;
out vec2 facadeUV;
flat out int finish;
void main() {
    world=vertexPosition+sectionOffset;
    surfaceNormal=vertexNormal;
    tint=vertexColor.rgb;
    facadeUV=vertexTexCoord-vec2(32.,0.);
    finish=vertexTexCoord.x>=31.5?32:int(vertexTexCoord.x+0.5);
    gl_Position=mvp*vec4(world,1.0);
}
)glsl";

constexpr char fragmentShader[]=R"glsl(
#version 330
in vec3 world;
in vec3 surfaceNormal;
in vec3 tint;
in vec2 facadeUV;
uniform sampler2D texture0;
flat in int finish;
out vec4 finalColor;
uniform sampler2D shadowMap;
uniform mat4 lightMatrix;
uniform vec3 sun;
uniform vec2 cycle;
uniform float texelMetres;
uniform float elapsed;
uniform vec3 origin;
uniform vec3 toEye;
uniform sampler2D reflected;
uniform mat4 mirrorMatrix;
uniform vec4 weather; // cloud cover, rain, snow, extinction per metre
uniform vec2 snowCover;
uniform sampler2D tracks;
uniform vec3 trackArea;
uniform vec2 flight; // altitude + 1 (zero outside flight), cloud deck in scene coordinates
uniform sampler2D coverage;
uniform vec3 coverageArea; // map-space centre and inverse width, zero when unavailable
uniform sampler2D nightLights;
uniform vec3 lightArea;
uniform vec4 observer; // viewing position and virtual overhead distance
uniform vec3 hazeColor;
uniform vec2 drift;

// Hash in surface coordinates so grain and block variations stay attached
// to the masonry. Fade fine detail when one pixel spans multiple courses.
float hash(vec2 cell) {
    vec3 p=fract(cell.xyx*vec3(.1031,.1030,.0973));
    p+=dot(p,p.yzx+33.33);
    return fract((p.x+p.y)*p.z);
}
float noise(vec2 p) {
    vec2 i=floor(p),f=fract(p);
    f=f*f*(3.-2.*f);
    return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),
               mix(hash(i+vec2(0,1)),hash(i+vec2(1)),f.x),f.y)-.5;
}
float seam(float d,float size,float pixel) {
    return 1.-smoothstep(size-pixel,size+pixel,d);
}
// Metre-scale patterns. Filter the smallest grains as the camera pulls back.
vec3 detailedLandscape(vec3 n,vec2 p,float pixel) {
    float fine=1.-smoothstep(.035,.15,pixel);
    float broad=noise(p*.31), medium=noise(p*2.9)*(1.-smoothstep(.12,.45,pixel));
    float grains=noise(p*18.)*fine;
    if(finish==12) {
        float patch=noise(p*.15)+.45*broad+.26*medium;
        vec3 grass=mix(vec3(.19,.365,.15),vec3(.55,.62,.29),smoothstep(-.63,.77,patch));
        float blades=noise(p*vec2(49.,14.)+medium)*fine;
        return grass*(1.+.17*medium+.29*grains+.37*blades);
    }
    if(finish==13) {
        vec2 grid=p/vec2(.81,.52);
        grid.x+=mod(floor(grid.y),2.)*.5;
        vec2 edge=abs(fract(grid)-.5);
        float joint=seam(.5-max(edge.x,edge.y),.018,max(.001,pixel*.65));
        float fade=1.-smoothstep(.12,.42,pixel);
        float stone=(hash(floor(grid))-.5)*.17;
        return tint*(.97+.12*broad+.07*medium+.15*grains+fade*(stone-.24*joint));
    }
    if(finish==14) {
        float wear=noise(p*.8+medium*.19);
        return tint*vec3(.85,.79,.77)*(.96+.17*broad+.20*wear+.32*grains);
    }
    if(finish==15 || finish==18)
        return tint*(.93+.18*broad+.23*medium+.44*grains);
    if(finish==17) {
        vec2 q=p+world.y*vec2(.61,-.76);
        float leaf=noise(q*6.)*(1.-smoothstep(.06,.24,pixel))+.55*noise(q*17.)*fine;
        float flecks=smoothstep(.02,.47,leaf);
        return tint*(.86+flecks*.49+.30*noise(q*1.4)+.10*n.y);
    }
    return tint;
}
vec3 landscape(vec3 n) {
    vec2 p=world.xz+origin.xz;
    // A grazing view can span metres per pixel even on nearby ground.
    // Use the surface footprint so zooming and flying filter the same way.
    float pixel=finish==17?length(fwidth(world)):length(fwidth(p));
    float detail=1.-smoothstep(.20,1.05,pixel);
    vec3 base=finish==14?tint*vec3(.82,.76,.74):finish==12?vec3(.37,.49,.22):tint*.96;
    if(detail<=0.) return base;
    return mix(base,detailedLandscape(n,p,pixel),detail);
}
vec3 regionalLand(vec3 n) {
    vec2 p=world.xz+origin.xz;
    float relief=noise(p*.0013)+.45*noise(p*.004)+.19*noise(p*.014);
    vec2 plots=mat2(.92,.39,-.39,.92)*p*vec2(.006,.009)+relief*.38;
    // Filter field borders over a screen pixel to avoid shimmering in motion.
    vec2 pixel=max(fwidth(plots),vec2(.0001));
    vec2 cell=floor(plots+.5);
    vec2 blend=smoothstep(-.5*pixel,.5*pixel,plots-cell);
    float fields=mix(mix(hash(cell-1.),hash(cell-vec2(0,1)),blend.x),
                     mix(hash(cell-vec2(1,0)),hash(cell),blend.x),blend.y);
    fields=mix(fields,.5,smoothstep(.5,1.,max(pixel.x,pixel.y)));
    vec3 meadow=mix(vec3(.35,.47,.24),vec3(.68,.62,.37),fields);
    vec3 forest=mix(vec3(.14,.30,.21),vec3(.25,.41,.26),noise(p*.026)+.5);
    vec3 land=mix(meadow,forest,smoothstep(.02,.29,relief));
    // Elevation provides the fallback where mapped land use is missing.
    float height=world.y+origin.y;
    float rock=max(smoothstep(.06,.40,1.-n.y),smoothstep(1700.,3100.,height));
    float detail=1.-smoothstep(.3,1.,length(fwidth(p))*.06);
    vec3 ground=mix(land,vec3(.55,.51,.46),rock);
    if(flight.x>0. && coverageArea.z>0.) {
        vec2 uv=(p-coverageArea.xy)*coverageArea.z;
        float edge=max(abs(uv.x),abs(uv.y));
        // Mipmaps keep arterial roads continuous as they narrow to one pixel.
        vec4 mask=texture(coverage,uv+.5)*(1.-smoothstep(.41,.5,edge));
        // Resolve roof-sized patches inside mapped urban areas only. These
        // are colour variations, not additional buildings or obstacles.
        vec2 street=mat2(.94,.34,-.34,.94)*p/vec2(93.,76.)+relief*.24;
        vec2 footprint=fwidth(street)*5.;
        float resolve=1.-smoothstep(.28,1.,max(footprint.x,footprint.y));
        float district=hash(floor(street));
        vec2 lots=fract(street)*vec2(3.+floor(4.*district),3.+floor(3.*fract(district*5.)));
        float lot=hash(floor(lots)+floor(street)*8.);
        vec2 gap=abs(fract(lots)-.5);
        vec3 roofs=mix(vec3(.42,.46,.48),vec3(.77,.55,.39),lot);
        roofs*=1.-.33*smoothstep(.26,.44,max(gap.x,gap.y));
        if(lot+district*.36<.34) roofs=forest;
        vec2 lane=abs(fract(street)-.5);
        roofs=mix(roofs,vec3(.31,.30,.28),smoothstep(.43,.49,max(lane.x,lane.y)));
        ground=mix(ground,mix(vec3(.47,.43,.38),roofs,resolve),mask.r);
        ground=mix(ground,forest,mask.g);
        ground=mix(ground,vec3(.12,.32,.41),mask.a);
        // Full-resolution sections already carry their own draped roads.
        if(finish==24) ground=mix(ground,vec3(.29,.30,.31),mask.b);
    }
    return ground*(1.+.12*detail*noise(p*.06));
}
vec3 material(vec3 n) {
    if(finish==24) return regionalLand(n);
    if(finish==25) {
        // Suggest window rows on distant walls without modelling each pane.
        if(abs(n.y)>.01) return tint;
        vec3 p=world+origin;
        vec2 uv=vec2(dot(p.xz,vec2(n.z,-n.x))/3.,p.y/3.2);
        vec2 pixel=max(fwidth(uv),vec2(.001));
        vec2 pane=1.-smoothstep(vec2(.21)-pixel*.5,vec2(.21)+pixel*.5,abs(fract(uv)-.5));
        float glass=mix(pane.x*pane.y,.18,smoothstep(.25,.85,max(pixel.x,pixel.y)));
        return mix(tint,vec3(.17,.27,.38),glass*.83);
    }
    if(flight.x>0. && finish==13 && facadeUV.y<-.5 && facadeUV.y>-1.5)
        return mix(landscape(n),regionalLand(n),smoothstep(100.,600.,length(world-observer.xyz)));
    if(finish==32) {
        vec3 photo=texture(texture0,facadeUV).rgb;
        return facadeUV.y<0. || facadeUV.y>1.?tint:photo;
    }
    if(finish>=12 && finish<=18) return landscape(n);

    if(finish<2) {
        if(abs(n.y)>.99 && world.y<.01)
            return tint*(1.+.055*noise(world.xz*.55)+.065*noise(world.xz*5.)*(1.-smoothstep(.08,.26,length(fwidth(world.xz)))));
        return tint;
    }
    bool roof=abs(n.y)>.01;
    vec3 across=abs(n.y)>.9999?vec3(1,0,0):normalize(vec3(n.z,0,-n.x));
    vec3 up=cross(n,across);
    vec3 anchored=world+origin;
    vec2 uv=vec2(dot(anchored,across),dot(anchored,up));
    vec2 footprint=max(fwidth(uv),vec2(.0001));
    float pixel=max(footprint.x,footprint.y);
    if(finish==2 || finish==23 || finish==26) return tint;
    if(finish==22) {
        // Cut out the gaps in balcony ironwork. Fade fine bars at distance.
        float bar=abs(fract(uv.x/.145)-.5)*.145;
        if(bar>max(.014,min(.037,pixel*.38))) discard;
        return tint;
    }
    if(finish==10) {
        float glint=smoothstep(.22,.65,noise(uv*vec2(.45,.17))+.30);
        glint+=.42*smoothstep(.1,.9,fract(uv.y/3.2));
        return tint*vec3(.84,1.,1.12)+vec3(.04,.075,.10)*glint;
    }
    float coarse=noise(uv*.59), grain=noise(uv*4.7);
    float grit=noise(uv*27.)*(1.-smoothstep(.018,.08,pixel));
    vec3 base=tint*(1.+.10*coarse+.085*grain+.14*grit);
    if(!roof) base*=.78+.22*smoothstep(0.,1.45,world.y);
    if(finish==19) {
        float lap=fract(uv.y/.155);
        float fade=1.-smoothstep(.035,.16,pixel);
        float grain=noise(uv*vec2(.7,52.));
        return base*(1.+fade*(.10*grain+.14*(lap-.5)-.36*seam(lap,.07,footprint.y/.155)));
    }
    if(finish==20) {
        vec2 tile=vec2(.23,.11);
        vec2 f=fract(uv/tile);
        vec2 edge=min(f,1.-f)*tile;
        float fade=1.-smoothstep(.04,.16,pixel);
        float grout=seam(min(edge.x,edge.y),.004,pixel);
        return mix(base*(1.+.12*fade*(hash(floor(uv/tile))-.5)),base*.64,fade*grout);
    }
    if(finish==21) {
        vec2 strip=uv/vec2(1.1,5.4);
        strip.y+=.31*floor(strip.x);
        vec2 f=fract(strip);
        float joint=min(min(f.x,1.-f.x)*1.1,min(f.y,1.-f.y)*5.4);
        return base*(1.+.09*(hash(floor(strip))-.5)-.2*seam(joint,.018,pixel)*(1.-smoothstep(.08,.4,pixel)));
    }
    if(finish==5) return base; // rough plaster
    if(finish==6) {
        float joint=min(fract(uv.y*5.),1.-fract(uv.y*5.));
        float rings=noise(uv*vec2(1.,65.))*(1.-smoothstep(.01,.05,pixel));
        return base*(1.+.28*rings-.33*seam(joint,.04,5.*pixel)*(1.-smoothstep(.06,.17,pixel)));
    }
    if(finish==9) {
        float x=fract(uv.x/.61);
        float fade=1.-smoothstep(.10,.31,pixel);
        return base*(.97+.08*noise(vec2(floor(uv.x/.61),uv.y*.18))
                    +fade*(.23*seam(x,.032,pixel/.61)-.29*seam(1.-x,.05,pixel/.61)));
    }
    // Dimensions in metres for ashlar, brick, slate, terracotta and concrete.
    vec2 size=vec2(.86,.39);
    if(finish==4) size=vec2(.245,.087);
    if(finish==7) size=vec2(.32,.20);
    if(finish==8) size=vec2(.235,.34);
    if(finish==11) size=vec2(2.5,1.25);
    vec2 grid=uv/size;
    if(finish!=8 && finish!=11) grid.x+=.5*mod(floor(grid.y),2.);
    vec2 cell=floor(grid), f=fract(grid);
    vec2 edge=min(f,1.-f)*size;
    float fade=1.-smoothstep(.26,.93,pixel/size.y);
    float variation=hash(cell)-.5;
    base*=1.+fade*variation*(finish==4?.34:.19);
    if(finish==3 || finish==4) {
        float veins=noise(uv*vec2(2.7,19.)+cell);
        base+=vec3(.055,.029,-.007)*variation*fade;
        base*=1.+.13*veins*(1.-smoothstep(.02,.10,pixel));
    }
    if(finish==7 || finish==8) {
        float rib=finish==8?.14*cos(f.x*6.28318):0.;
        float overlap=seam(f.y*size.y,.025,footprint.y);
        float line=seam(edge.x,.006,footprint.x);
        return base*(1.+fade*(rib-.36*overlap-.18*line+.065*f.y));
    }
    float width=finish==4?.005:.009;
    float joint=max(seam(edge.x,width,footprint.x),seam(edge.y,width,footprint.y));
    vec3 mortar=finish==4?vec3(.76,.69,.60):base*.67;
    base*=1.+.09*fade*seam((1.-f.y)*size.y,width*2.,footprint.y);
    return mix(base,mortar,fade*joint);
}

float visibility(vec3 n,float facing) {
    // Offset the receiver in world units, scaled to the shadow texel size.
    vec3 pos=world+texelMetres*(n*(1.45*(1.-facing))+.42*sun);
    vec3 q=(lightMatrix*vec4(pos,1.)).xyz*.5+.5;
    if(any(lessThan(q,vec3(0))) || any(greaterThanEqual(q,vec3(1)))) return 1.;
    vec2 size=vec2(textureSize(shadowMap,0));
    vec2 st=q.xy*size-.5;
    ivec2 centre=ivec2(floor(st));
    vec2 f=fract(st);
    float sum=0.;
    for(int y=-1;y<=2;y++) for(int x=-1;x<=2;x++) {
        ivec2 t=clamp(centre+ivec2(x,y),ivec2(0),ivec2(size)-1);
        vec2 w=clamp(2.-abs(vec2(x,y)-f),0.,1.);
        sum+=w.x*w.y*step(q.z,texelFetch(shadowMap,t,0).r);
    }
    return sum/9.;
}
vec3 waterSurface(float light) {
    vec2 p=world.xz+origin.xz;
    float distant=finish==23?smoothstep(750.,1500.,length(world-observer.xyz)):0.;
    vec3 farSea=vec3(.13,.31,.43)*(.71+light*.43);
    if(distant>=1.) return farSea;
    float t=elapsed;
    float fade=1.-smoothstep(.08,.36,length(fwidth(p)));
    float curl=noise(p*.69+t*.12);
    vec2 wave=vec2(sin(dot(p,vec2(1.1,4.4))+1.65*t+curl*4.),
                   cos(dot(p,vec2(5.7,-1.9))-1.9*t+curl*3.));
    wave+=fade*vec2(noise(p*vec2(3.,11.)+t*.66),noise(p*vec2(8.,4.)-t*.72))*1.8;
    bool sea=finish==23;
    float pixel=length(fwidth(p));
    if(sea) {
        // Long swells and short wind ripples fade at different distances.
        vec2 q=mat2(.92,.39,-.39,.92)*p;
        float swell=noise(q*vec2(.42,.12)+vec2(.28,.06)*t);
        float chop=noise(q*vec2(1.7,.53)-vec2(.57,.18)*t);
        wave=vec2(swell,curl)*(1.-smoothstep(.5,3.,pixel))*1.6+
             vec2(chop,-chop)*fade*2.1+wave*.25*fade;
    }
    vec3 normal=normalize(vec3(wave.x*.091,1.,wave.y*.09));
    vec4 mirror=mirrorMatrix*vec4(world,1.);
    vec2 uv=mirror.xy/max(.0001,mirror.w)*.5+.5;
    vec3 reflection=mirror.w<=0.?vec3(.60,.79,.89):
                    texture(reflected,clamp(uv+wave*.0038,.002,.998)).rgb;
    vec3 body=mix(vec3(.035,.21,.23),vec3(.10,.43,.42),.5+noise(p*.155));
    float fresnel=pow(1.-max(0.,dot(normal,toEye)),3.);
    if(sea) {
        float haze=smoothstep(.25,4.,pixel);
        body=mix(vec3(.018,.19,.30),vec3(.04,.36,.44),.5+noise(p*.05));
        body=mix(body,vec3(.13,.31,.43),haze);
        fresnel*=.43;
    }
    vec3 water=mix(body,reflection,.34+fresnel*.53);
    float glint=pow(max(dot(normal,normalize(sun+toEye)),0.),115.);
    return mix(water*(.71+light*.43+.048*wave.x)+vec3(1.,.93,.73)*glint*light*.85,farSea,distant);
}
void main() {
    vec3 n=normalize(cross(dFdx(world),dFdy(world)));
    if(finish>=2) n=normalize(surfaceNormal);
    vec3 base=material(n);
    float diffuse=max(dot(n,sun),0.);
    float light=diffuse>0.?diffuse*visibility(n,diffuse):0.;
    float cover=weather.x;
    float shade=0.;
    if(cover>0.) {
        vec2 q=(world.xz+origin.xz-drift)*.015;
        float field=noise(q)+.45*noise(q*2.3);
        shade=mix(cover,smoothstep(.28,.75,cover+field*.66),.62)*smoothstep(0.,.24,cover);
        light*=1.-.91*shade;
    }
    vec3 sky=vec3(.55,.605,.70)+vec3(.075,.074,.068)*n.y;
    float day=cycle.x, dusk=cycle.y;
    vec3 ambient=mix(vec3(.17,.235,.37),sky,day);
    ambient=mix(ambient,ambient.bgr*vec3(.77,.95,1.05),cover*.55);
    ambient*=1.-.17*max(weather.y,weather.z);
    if(weather.y>0. && finish>2 && finish<23 && n.y>.45) {
        float exposed=smoothstep(.45,.93,n.y);
        base*=1.-.29*exposed*weather.y;
    }
    // Negative V marks only static land and building meshes. Keep water,
    // facade photos, characters and weapons free of accumulated snow.
    if(facadeUV.y<-.5 && finish!=32 && finish!=16 && finish!=23 && n.y>.36) {
        float depth=facadeUV.y<-1.5?snowCover.y:snowCover.x;
        if(depth>0.) {
            vec2 p=world.xz+origin.xz;
            float variation=noise(p*.38)*.56+noise(p*1.65)*.26+noise(p*6.4)*.10;
            float slope=1.-smoothstep(.36,.94,n.y);
            float threshold=.49+variation+slope*.42;
            float coverage=smoothstep(threshold-.19,threshold+.19,depth*1.25-.12);
            vec3 snow=vec3(.88,.93,.99)*(1.+variation*.10);
            if(facadeUV.y>-1.5 && trackArea.z>0.) {
                vec2 uv=(p-trackArea.xy)*vec2(1.,-1.)*trackArea.z+.5;
                if(all(lessThan(abs(uv-.5),vec2(.5)))) {
                    // Red stores the remaining impression and green the amount
                    // of snow at contact. Bare patches cannot gain old prints.
                    vec2 mark=texture(tracks,uv).rg;
                    float pressed=mark.r*smoothstep(threshold-.19,threshold+.19,mark.g*1.25-.12);
                    snow=mix(snow,vec3(.27,.37,.49),pressed);
                }
            }
            base=mix(base,snow,coverage*(1.-slope)*.96);
        }
    }
    vec3 direct=mix(vec3(.16,.21,.33),vec3(.58,.515,.414),day);
    direct=mix(direct,vec3(.80,.36,.15),dusk);
    vec3 lit=base*(ambient+direct*light);
    if(finish==26) lit=mix(lit,vec3(1.,.87,.59),1.-day);
    if(day<1. && lightArea.z>0. && facadeUV.y<-.5 && facadeUV.y>-1.5 && finish!=16 && finish!=23) {
        vec2 uv=(world.xz-lightArea.xy)*lightArea.z+.5;
        float glow=texture(nightLights,uv).r;
        if(finish==24) glow*=1.-smoothstep(.41,.5,max(abs(uv.x-.5),abs(uv.y-.5)));
        lit+=vec3(1.,.68,.34)*(1.-day)*glow*(.28+base);
    }
    if(finish==16 || finish==23) lit=waterSurface(light)*mix(vec3(.26,.39,.57),vec3(1.),day);
    // The pale glass panes are scattered by the facade generator.
    if(finish==10 && tint.r>.46 && tint.r<.52)
        lit=mix(lit,vec3(1.,.74,.40),.87*(1.-day));
    float distanceToEye=length(world-observer.xyz)+observer.w;
    // A little aerial perspective separates successive blocks on clear days.
    // Keep the orthographic map and the flight cloud model independent.
    float haze=observer.w==0.?min(.42,.00055*max(0.,distanceToEye-28.)):0.;
    float mist=1.-exp(-weather.w*max(0.,distanceToEye-3.)-haze);
    if(flight.x>0.) {
        // A ground weather report describes a finite layer. Integrate only
        // the part of each view ray below it, leaving the aircraft clear.
        vec3 ray=world-observer.xyz;
        float lengthAir=max(0.,distanceToEye-32.);
        float inside=clamp((flight.y-observer.y)/min(-.1,ray.y),0.,1.);
        float below=observer.y<flight.y?1.:1.-inside;
        float extinction=mix(weather.w,.0007*cover+.0018*weather.y+.002*weather.z,
                             smoothstep(20.,350.,flight.x));
        mist=1.-exp(-lengthAir*(.000045+extinction*below));
        if(cover>.01 && world.y<flight.y && observer.y>flight.y) {
            vec2 p=(observer.xz+ray.xz*inside+origin.xz-drift)*.0019;
            float f=noise(p)+.52*noise(p*2.25)+.27*noise(p*5.3)+.12*noise(p*12.);
            float edge=.58-cover*.98;
            float mask=smoothstep(edge-.14,edge+.15,f)*smoothstep(0.,.16,cover);
            mask*=smoothstep(0.,280.,observer.y-flight.y)*smoothstep(30.,250.,distanceToEye);
            vec3 cloud=mix(vec3(.14,.18,.26),vec3(.94,.96,1.),day);
            cloud=mix(cloud,vec3(.98,.69,.56),dusk*.46)*(.88+.18*f-.08*weather.y);
            lit=mix(lit,cloud,mask);
            mist*=1.-.84*mask;
        }
    }
    if(flight.x>0. || finish==24 || finish==23)
        mist=mix(mist,1.,smoothstep(19000.,34000.,length(world.xz-observer.xz)));
    finalColor=vec4(mix(lit,hazeColor,mist),1.);
}
)glsl";

constexpr char skyFragment[]=R"glsl(
#version 330
uniform vec3 forwardRay, rightRay, upRay, horizon, sun;
uniform vec2 screen, offset;
uniform vec4 skyState;
out vec4 finalColor;
float hash(vec2 p) {
    vec3 q=fract(p.xyx*vec3(.1031,.1030,.0973));
    q+=dot(q,q.yzx+33.33);
    return fract((q.x+q.y)*q.z);
}
float field(vec2 p) {
    vec2 i=floor(p), f=fract(p);
    f=f*f*(3.-2.*f);
    return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),
               mix(hash(i+vec2(0,1)),hash(i+vec2(1)),f.x),f.y);
}
void main() {
    vec2 uv=gl_FragCoord.xy/screen*2.-1.;
    vec3 ray=normalize(forwardRay+rightRay*uv.x+upRay*uv.y);
    float day=skyState.x, dusk=skyState.y, cover=skyState.z, fog=skyState.w;
    float height=max(ray.y,0.);
    vec3 zenith=mix(vec3(.018,.035,.093),vec3(.19,.48,.81),day);
    vec3 sky=mix(horizon,zenith,sqrt(height));
    float alignment=max(0.,dot(ray,sun));
    sky+=vec3(1.,.84,.56)*(pow(alignment,4800.)+.28*pow(alignment,14.))*day;
    if(cover>0. && height>0.) {
        vec2 p=ray.xz*2.6/(height+.09)+offset;
        float density=0., amplitude=.52;
        for(int i=0;i<5;i++) {
            density+=field(p)*amplitude;
            p=mat2(1.71,1.18,-1.18,1.71)*p;
            amplitude*=.5;
        }
        float edge=.87-.77*cover;
        float mask=smoothstep(edge-.08,edge+.07,density)*smoothstep(0.,.1,cover);
        vec3 cloud=mix(vec3(.13,.17,.25),vec3(.99,.99,1.),day);
        cloud=mix(cloud,vec3(.96,.64,.5),.56*dusk);
        cloud*=1.-.28*cover-.25*smoothstep(edge,edge+.35,density);
        sky=mix(sky,cloud,mask);
    }
    finalColor=vec4(mix(horizon,sky,smoothstep(0.,.16,height)*(1.-fog)),1.);
}
)glsl";

void triangle(const Face& f,bool shadowPass,bool land=false,bool distant=false) {
    if(!shadowPass) {
        // Use a constant plane basis. Derivatives of large world positions
        // can rotate tiny mortar joints as the player walks.
        auto edge=[&](Vertex v) {
            return Vector3{v.p.x-f.a.p.x,v.y-f.a.y,v.p.z-f.a.p.z};
        };
        auto n=Vector3CrossProduct(edge(f.b),edge(f.c));
        rlNormal3f(n.x,n.y,n.z);
        rlTexCoord2f(float(distant?Finish::DistantWall:f.finish),land?-1.f:-2.f);
        rlColor4ub((f.rgb>>16)&255,(f.rgb>>8)&255,f.rgb&255,255);
    }
    rlVertex3f(f.a.p.x,f.a.y,f.a.p.z);
    rlVertex3f(f.b.p.x,f.b.y,f.b.p.z);
    rlVertex3f(f.c.p.x,f.c.y,f.c.p.z);
}
} // namespace

static void drawPhotographed(const Building& b,bool fine,const PhotoLayer& photos) {
    size_t shell=0,details=0,trim=0;
    auto until=[&](size_t s,size_t d,size_t t) {
        while(shell<s) triangle(b.shell[shell++],false);
        while(details<d) triangle(b.details[details++],false);
        if(fine) while(trim<t) triangle(b.trim[trim++],false);
    };
    rlBegin(RL_TRIANGLES);
    for(auto& wall:b.facades) {
        unsigned texture=photos.texture(wall.key);
        if(!texture) continue;
        until(wall.shell,wall.details,wall.trim);
        rlEnd();
        rlSetTexture(texture);
        rlBegin(RL_TRIANGLES);
        Point axis=wall.b-wall.a;
        float len2=axis.x*axis.x+axis.z*axis.z;
        rlNormal3f(axis.z,0,-axis.x);
        rlColor4ub(b.wall>>16,b.wall>>8,b.wall,255);
        for(;shell<wall.shellEnd;shell++) {
            auto& face=b.shell[shell];
            for(auto v:{face.a,face.b,face.c}) {
                Point d=v.p-wall.a;
                float u=(d.x*axis.x+d.z*axis.z)/len2;
                float top=b.height-b.rise;
                rlTexCoord2f(32+u,(b.ground+top-v.y)/(top-b.base));
                rlVertex3f(v.p.x,v.y,v.p.z);
            }
        }
        rlEnd();
        rlSetTexture(rlGetTextureIdDefault());
        rlBegin(RL_TRIANGLES);
        details=wall.detailsEnd;
        trim=wall.trimEnd;
    }
    until(b.shell.size(),b.details.size(),b.trim.size());
    rlTexCoord2f(0,0);
    rlNormal3f(0,1,0);
    rlEnd();
}

void drawBuilding(const Building& b,BuildingDetail detail,const PhotoLayer* photos) {
    if(detail==BuildingDetail::Hidden) return;
    bool shadowPass=detail==BuildingDetail::Shadow;
    bool shellOnly=detail==BuildingDetail::Shell;
    bool fine=detail==BuildingDetail::Trim;
    if(!shadowPass && !shellOnly && photos && photos->hasPhotos()) {
        drawPhotographed(b,fine,*photos);
        return;
    }
    rlBegin(RL_TRIANGLES);
    // Landmark masonry, street furniture and solid roofs have no window rows.
    for(auto& face:b.shell) triangle(face,shadowPass,false,shellOnly && !b.details.empty() && face.finish==b.facade);
    if(!shadowPass && !shellOnly) {
        for(auto& face:b.details) triangle(face,false);
        if(fine) for(auto& face:b.trim) triangle(face,false);
    }
    rlNormal3f(0,1,0);
    rlTexCoord2f(0,0);
    rlEnd();
}

bool Daylight::init() {
    shader=LoadShaderFromMemory(vertexShader,fragmentShader);
    if(!IsShaderValid(shader) || shader.id==rlGetShaderIdDefault()) return false;
    matrixLoc=GetShaderLocation(shader,"lightMatrix");
    cycleLoc=GetShaderLocation(shader,"cycle");
    weatherLoc=GetShaderLocation(shader,"weather");
    snowLoc=GetShaderLocation(shader,"snowCover");
    trackLoc=GetShaderLocation(shader,"tracks");
    trackAreaLoc=GetShaderLocation(shader,"trackArea");
    observerLoc=GetShaderLocation(shader,"observer");
    flightLoc=GetShaderLocation(shader,"flight");
    coverageLoc=GetShaderLocation(shader,"coverage");
    coverageAreaLoc=GetShaderLocation(shader,"coverageArea");
    sectionLoc=GetShaderLocation(shader,"sectionOffset");
    lightAreaLoc=GetShaderLocation(shader,"lightArea");
    lightsLoc=GetShaderLocation(shader,"nightLights");
    hazeLoc=GetShaderLocation(shader,"hazeColor");
    driftLoc=GetShaderLocation(shader,"drift");
    skyShader=LoadShaderFromMemory(nullptr,skyFragment);
    sunLoc=GetShaderLocation(shader,"sun");
    mapLoc=GetShaderLocation(shader,"shadowMap");
    texelLoc=GetShaderLocation(shader,"texelMetres");
    waterLoc=GetShaderLocation(shader,"reflected");
    reflectedLoc=GetShaderLocation(shader,"mirrorMatrix");
    originLoc=GetShaderLocation(shader,"origin");
    timeLoc=GetShaderLocation(shader,"elapsed");
    viewLoc=GetShaderLocation(shader,"toEye");
    shadow.id=rlLoadFramebuffer();
    if(!shadow.id) return false;
    shadow.texture.width=shadow.texture.height=resolution;
    shadow.depth.id=rlLoadTextureDepth(resolution,resolution,false);
    rlFramebufferAttach(shadow.id,shadow.depth.id,RL_ATTACHMENT_DEPTH,RL_ATTACHMENT_TEXTURE2D,0);
    return shadow.depth.id && rlFramebufferComplete(shadow.id);
}

void Daylight::close() {
    setOverview({});
    for(auto& entry:terrain) entry.release();
    terrain.clear();
    if(trackMask.id) UnloadRenderTexture(trackMask);
    if(sole.id) UnloadTexture(sole);
    if(skyShader.id && skyShader.id!=rlGetShaderIdDefault()) UnloadShader(skyShader);
    if(reflection.id) UnloadRenderTexture(reflection);
    if(shadow.id) rlUnloadFramebuffer(shadow.id); // Owns its depth attachment.
    if(shader.id && shader.id!=rlGetShaderIdDefault()) UnloadShader(shader);
}

static Texture2D lightTexture(const std::vector<unsigned char>& mask,int side) {
    if(mask.empty()) return {};
    Image image{const_cast<unsigned char*>(mask.data()),side,side,1,PIXELFORMAT_UNCOMPRESSED_GRAYSCALE};
    auto texture=LoadTextureFromImage(image);
    if(texture.id) {
        GenTextureMipmaps(&texture);
        SetTextureFilter(texture,TEXTURE_FILTER_TRILINEAR);
        SetTextureWrap(texture,TEXTURE_WRAP_CLAMP);
    }
    return texture;
}

void Daylight::setOverview(std::shared_ptr<const FlightOverview> next) {
    if(next==overview) return;
    if(coverage.id) UnloadTexture(coverage);
    if(regionalLights.id) UnloadTexture(regionalLights);
    regionalLights={};
    coverage={};
    overview=std::move(next);
    if(!overview) return;
    regionalLights=lightTexture(overview->lights,FlightOverview::side);
    Image image{const_cast<FlightOverview::Pixel*>(overview->pixels.data()),FlightOverview::side,
                FlightOverview::side,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    coverage=LoadTextureFromImage(image);
    if(coverage.id) {
        GenTextureMipmaps(&coverage);
        SetTextureFilter(coverage,TEXTURE_FILTER_TRILINEAR);
        SetTextureWrap(coverage,TEXTURE_WRAP_CLAMP);
    }
}

// Cache the impressions in a local, world-aligned texture. This keeps the
// fragment cost independent of the number of walkers and follows sloped land.
void Daylight::updateTracks(const Footprints& prints,Point centre) {
    constexpr int pixels=2048;
    constexpr float span=48,scale=pixels/span;
    if(prints.marks.empty()) { trackArea.z=0; return; }
    float strength=prints.marks.back().remaining;
    if(trackArea.z && trackRevision==prints.revision && fabsf(strength-lastStrength)<.02f &&
       fabsf(centre.x-trackArea.x)<6 && fabsf(centre.z-trackArea.y)<6) return;
    if(!trackMask.id) {
        trackMask=LoadRenderTexture(pixels,pixels);
        if(!IsRenderTextureValid(trackMask)) return;
        SetTextureFilter(trackMask.texture,TEXTURE_FILTER_BILINEAR);
        // A rounded forefoot, narrow inner arch, heel and transverse tread.
        Image image=GenImageColor(32,64,BLANK);
        for(int y=0;y<64;++y) for(int x=0;x<32;++x) {
            float u=(x-15.5f)/16, v=(y+.5f)/64;
            bool toe=hypotf(u,(v-.31f)/.31f)<1;
            bool heel=hypotf(u/.79f,(v-.83f)/.17f)<1;
            bool arch=v>.4f && v<.8f && u>-.23f && u<.72f;
            if(toe || heel || arch)
                ImageDrawPixel(&image,x,y,(y%10<2)?Color{153,255,255,255}:WHITE);
        }
        sole=LoadTextureFromImage(image);
        UnloadImage(image);
        SetTextureFilter(sole,TEXTURE_FILTER_BILINEAR);
    }
    trackRevision=prints.revision;
    lastStrength=strength;
    trackArea={centre.x,centre.z,1/span};
    BeginTextureMode(trackMask);
    ClearBackground(BLACK);
    for(const auto& mark:prints.marks) {
        Point p=mark.centre-centre;
        if(fabsf(p.x)>span/2 || fabsf(p.z)>span/2) continue;
        float w=scale*(mark.zombie?.175f:.135f),h=scale*(mark.zombie?.35f:.30f);
        Rectangle dest={pixels*.5f+p.x*scale,pixels*.5f+p.z*scale,w,h};
        float angle=atan2f(mark.direction.x,-mark.direction.z)*RAD2DEG+mark.side*(mark.zombie?18:6);
        Color tint={(unsigned char)(255*mark.remaining),(unsigned char)(255*mark.depth),0,255};
        DrawTexturePro(sole,{0,0,mark.side*32,64},dest,{w*.5f,h*.5f},angle,tint);
    }
    EndTextureMode();
}

Color skyHorizon(SkyLight sky,const Atmosphere& air) {
    Color clear=ColorLerp({13,23,49,255},{165,203,209,255},sky.daylight);
    clear=ColorLerp(clear,{235,144,101,255},sky.twilight);
    Color grey=ColorLerp({31,40,59,255},{173,183,193,255},sky.daylight);
    grey=ColorLerp(grey,{74,89,109,255},.48f*std::max(air.rain,air.snow));
    return ColorLerp(clear,grey,std::max(air.fog,air.clouds));
}

void Daylight::setWeather(const Atmosphere& air,Camera3D camera,Vector2 displacement,Color horizon,const Snowpack& pack,float altitude) {
    flight={altitude+1,camera.target.y-altitude+1200.f-500.f*std::max(air.rain,air.snow)};
    snowCover={pack.ground,pack.roofs};
    bool perspective=camera.projection==CAMERA_PERSPECTIVE;
    auto eye=perspective?camera.position:camera.target;
    observer={eye.x,eye.y,eye.z,perspective?0.f:std::min(10.f,camera.fovy*.35f)};
    // Compress long visibility ranges into the scale of the playable district.
    float extinction=.046f*air.fog*air.fog+.004f*air.rain+.008f*air.snow;
    weather={air.clouds,air.rain,air.snow,extinction};
    drift=displacement;
    haze={horizon.r/255.f,horizon.g/255.f,horizon.b/255.f};
}

void Daylight::drawSky(Camera3D camera) {
    if(camera.projection!=CAMERA_PERSPECTIVE || !skyShader.id || skyShader.id==rlGetShaderIdDefault()) return;
    Vector2 screen={float(GetRenderWidth()),float(GetRenderHeight())};
    auto forward=Vector3Normalize(Vector3Subtract(camera.target,camera.position));
    auto right=Vector3Normalize(Vector3CrossProduct(forward,camera.up));
    float scale=tanf(camera.fovy*DEG2RAD*.5f);
    auto up=Vector3Scale(Vector3CrossProduct(right,forward),scale);
    right=Vector3Scale(right,scale*screen.x/screen.y);
    Vector2 offset={(origin.x+camera.position.x-drift.x)*.015f,(origin.z+camera.position.z-drift.y)*.015f};
    float overhead=flight.x>0?std::clamp((flight.y+150-camera.position.y)/300,0.f,1.f):1.f;
    Vector4 state={cycle.x,cycle.y,weather.x*overhead,std::min(1.f,weather.w*40)*overhead};
    BeginShaderMode(skyShader);
    auto set=[&](const char* name,const void* value,int type=SHADER_UNIFORM_VEC3) {
        SetShaderValue(skyShader,GetShaderLocation(skyShader,name),value,type);
    };
    set("forwardRay",&forward);
    set("rightRay",&right);
    set("upRay",&up);
    set("sun",&sun);
    set("horizon",&haze);
    set("screen",&screen,SHADER_UNIFORM_VEC2);
    set("offset",&offset,SHADER_UNIFORM_VEC2);
    set("skyState",&state,SHADER_UNIFORM_VEC4);
    DrawRectangle(0,0,GetScreenWidth(),GetScreenHeight(),WHITE);
    EndShaderMode();
}

void drawPrecipitation(Camera3D camera,const Atmosphere& air,Vector3 origin,Vector2 displacement,float seconds,float daylight) {
    if(air.snow+air.rain<=0) return;
    bool perspective=camera.projection==CAMERA_PERSPECTIVE;
    auto forward=Vector3Normalize(Vector3Subtract(camera.target,camera.position));
    auto right=Vector3Normalize(Vector3CrossProduct(forward,camera.up));
    auto up=Vector3CrossProduct(right,forward);
    Vector3 centre=perspective?Vector3Add(camera.position,Vector3Scale(forward,7)):camera.target;
    float span=perspective?30:std::max(10.f,camera.fovy*2.2f);
    float height=perspective?18:std::max(10.f,span*.52f);
    auto wrap=[](float x,float size) { return x-size*floorf(x/size+.5f); };
    // Wrap a stable field around the viewer. Keep world depth tests but never
    // write translucent particles into the depth buffer.
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    rlDisableBackfaceCulling();
    rlBegin(RL_TRIANGLES);
    auto vertex=[](Vector3 v){ rlVertex3f(v.x,v.y,v.z); };
    for(bool snow:{false,true}) {
        float strength=snow?air.snow:air.rain;
        if(strength<=0) continue;
        unsigned seed=snow?1777:463;
        auto random=[&](){ seed=seed*1664525u+1013904223u; return float(seed>>8)/16777216.f; };
        float wind=snow?.42f:.25f;
        int count=int((perspective?3400:4600)*strength);
        for(int i=0;i<count;i++) {
            float speed=(snow?1.5f:11.f)*(.75f+.5f*random());
            float phase=seconds*1.7f+random()*6.28f;
            float x=wrap(random()*span+wind*displacement.x-origin.x-centre.x+(snow?.38f*sinf(phase):0),span);
            float z=wrap(random()*span+wind*displacement.y-origin.z-centre.z+(snow?.24f*cosf(phase):0),span);
            float y=wrap(random()*height-seconds*speed-origin.y-centre.y,height);
            Vector3 p=Vector3Add(centre,{x,y,z});
            float depth=Vector3DotProduct(Vector3Subtract(p,camera.position),forward);
            if(perspective && depth<.65f) continue;
            float pixel=(perspective?depth*1.45f:camera.fovy)/GetScreenHeight();
            float width=std::max(snow?.014f:.005f,pixel*(snow?1.35f:.8f));
            float alpha=(snow?.9f:.66f)*(.56f+.44f*daylight);
            if(perspective) alpha*=std::clamp((20-depth)*.13f,0.f,1.f);
            Vector3 side=Vector3Scale(right,width);
            Vector3 tail=snow?Vector3Scale(up,width*1.25f):
                Vector3Scale({-air.windX*wind,speed,-air.windZ*wind},std::max(.019f,pixel*.72f));
            auto a=Vector3Subtract(p,side),b=Vector3Add(p,side);
            auto top=Vector3Add(p,tail),bottom=Vector3Subtract(p,tail);
            rlColor4ub(snow?248:173,snow?250:213,255,(unsigned char)(alpha*255));
            vertex(a); vertex(b); vertex(top);
            vertex(b); vertex(a); vertex(bottom);
        }
    }
    rlEnd();
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
    rlEnableDepthMask();
}

void Daylight::beginShadow(Point player,float zoom,float angle,float ground,float slope) {
    hasReflection=false;
    sun=Vector3Normalize({sinf(angle),slope,cosf(angle)});
    float aspect=float(GetScreenWidth())/GetScreenHeight();
    float span=std::max(68.f,zoom*hypotf(aspect,1.32f)+12.f);
    texel=span/resolution;
    // Stabilise the projection on a light-space pixel grid while walking.
    Vector3 focus{player.x,ground,player.z};
    Vector3 right=Vector3Normalize(Vector3CrossProduct({0,1,0},sun));
    Vector3 up=Vector3CrossProduct(sun,right);
    for(Vector3 axis:{right,up}) {
        float dot=Vector3DotProduct(Vector3Add(focus,origin),axis);
        focus=Vector3Add(focus,Vector3Scale(axis,roundf(dot/texel)*texel-dot));
    }
    Camera3D camera{Vector3Add(focus,Vector3Scale(sun,520)),focus,up,span,CAMERA_ORTHOGRAPHIC};
    BeginTextureMode(shadow);
    ClearBackground(WHITE);
    BeginMode3D(camera);
    lightMatrix=MatrixMultiply(rlGetMatrixModelview(),rlGetMatrixProjection());
}

void Daylight::endShadow() {
    EndMode3D();
    EndTextureMode();
}

bool Daylight::beginReflection(Camera3D camera,float level) {
    int w=std::max(1,GetScreenWidth()/2),h=std::max(1,GetScreenHeight()/2);
    if(reflection.texture.width!=w || reflection.texture.height!=h) {
        if(reflection.id) UnloadRenderTexture(reflection);
        reflection=LoadRenderTexture(w,h);
        if(IsRenderTextureValid(reflection)) SetTextureFilter(reflection.texture,TEXTURE_FILTER_BILINEAR);
    }
    if(!IsRenderTextureValid(reflection)) return false;
    toEye=Vector3Normalize(Vector3Subtract(camera.position,camera.target));
    camera.position.y=2*level-camera.position.y;
    camera.target.y=2*level-camera.target.y;
    camera.up.y=-camera.up.y;
    BeginTextureMode(reflection);
    ClearBackground(weather.x+weather.w>0?ColorFromNormalized({haze.x,haze.y,haze.z,1}):Color{153,202,226,255});
    BeginMode3D(camera);
    reflectedMatrix=MatrixMultiply(rlGetMatrixModelview(),rlGetMatrixProjection());
    reflecting=true;
    beginScene();
    return true;
}

void Daylight::endReflection() {
    endScene();
    EndMode3D();
    EndTextureMode();
    reflecting=false;
    hasReflection=true;
}

void Daylight::beginScene(float seconds) {
    BeginShaderMode(shader);
    SetShaderValue(shader,originLoc,&origin,SHADER_UNIFORM_VEC3);
    SetShaderValueMatrix(shader,matrixLoc,lightMatrix);
    SetShaderValue(shader,cycleLoc,&cycle,SHADER_UNIFORM_VEC2);
    SetShaderValue(shader,weatherLoc,&weather,SHADER_UNIFORM_VEC4);
    SetShaderValue(shader,snowLoc,&snowCover,SHADER_UNIFORM_VEC2);
    SetShaderValue(shader,trackAreaLoc,&trackArea,SHADER_UNIFORM_VEC3);
    if(trackArea.z>0) {
        SetShaderValue(shader,trackLoc,&trackSlot,SHADER_UNIFORM_INT);
        rlActiveTextureSlot(trackSlot);
        rlEnableTexture(trackMask.texture.id);
        rlActiveTextureSlot(0);
    }
    SetShaderValue(shader,flightLoc,&flight,SHADER_UNIFORM_VEC2);
    Vector3 area{};
    if(coverage.id) {
        area={overview->centre.x,overview->centre.z,.5f/FlightOverview::radius};
        SetShaderValue(shader,coverageLoc,&coverageSlot,SHADER_UNIFORM_INT);
        rlActiveTextureSlot(coverageSlot);
        rlEnableTexture(coverage.id);
        rlActiveTextureSlot(0);
    }
    SetShaderValue(shader,coverageAreaLoc,&area,SHADER_UNIFORM_VEC3);
    SetShaderValue(shader,lightsLoc,&lightsSlot,SHADER_UNIFORM_INT);
    bindLights(regionalLights,{area.x-origin.x,area.y-origin.z,area.z});
    SetShaderValue(shader,observerLoc,&observer,SHADER_UNIFORM_VEC4);
    SetShaderValue(shader,hazeLoc,&haze,SHADER_UNIFORM_VEC3);
    SetShaderValue(shader,driftLoc,&drift,SHADER_UNIFORM_VEC2);
    SetShaderValue(shader,sunLoc,&sun,SHADER_UNIFORM_VEC3);
    SetShaderValue(shader,texelLoc,&texel,SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader,timeLoc,&seconds,SHADER_UNIFORM_FLOAT);
    if(hasReflection && !reflecting) {
        SetShaderValue(shader,viewLoc,&toEye,SHADER_UNIFORM_VEC3);
        SetShaderValueMatrix(shader,reflectedLoc,reflectedMatrix);
        SetShaderValue(shader,waterLoc,&waterSlot,SHADER_UNIFORM_INT);
        rlActiveTextureSlot(waterSlot);
        rlEnableTexture(reflection.texture.id);
        rlActiveTextureSlot(0);
    }
    else SetShaderValueMatrix(shader,reflectedLoc,Matrix{});
    // Reserve a high slot so raylib's automatic batch flushes keep the depth map.
    SetShaderValue(shader,mapLoc,&shadowSlot,SHADER_UNIFORM_INT);
    rlActiveTextureSlot(shadowSlot);
    rlEnableTexture(shadow.depth.id);
    rlActiveTextureSlot(0);
}

void Daylight::endScene() {
    EndShaderMode();
    rlActiveTextureSlot(lightsSlot);
    rlDisableTexture();
    if(coverage.id) {
        rlActiveTextureSlot(coverageSlot);
        rlDisableTexture();
    }
    rlActiveTextureSlot(trackSlot);
    rlDisableTexture();
    rlActiveTextureSlot(waterSlot);
    rlDisableTexture();
    rlActiveTextureSlot(shadowSlot);
    rlDisableTexture();
    rlActiveTextureSlot(0);
}

ViewBounds::ViewBounds(Point offset,float height,int detailHeight) {
    Matrix projection=rlGetMatrixProjection();
    pixelScale=.5f*(detailHeight?detailHeight:GetRenderHeight())*fabsf(projection.m5);
    clip=MatrixMultiply(rlGetMatrixModelview(),projection);
    clip.m12+=clip.m0*offset.x+clip.m4*height+clip.m8*offset.z;
    clip.m13+=clip.m1*offset.x+clip.m5*height+clip.m9*offset.z;
    clip.m14+=clip.m2*offset.x+clip.m6*height+clip.m10*offset.z;
    clip.m15+=clip.m3*offset.x+clip.m7*height+clip.m11*offset.z;
}

bool ViewBounds::visible(Point p,float y,float xh,float yh,float zh) const {
    // Test all six clip planes before the perspective divide.
    auto plane=[&](float a,float b,float c,float d) {
        return a*p.x+b*y+c*p.z+d+fabsf(a)*xh+fabsf(b)*yh+fabsf(c)*zh>=-.0001f;
    };
    auto inside=[&](float a,float b,float c,float d) {
        return plane(clip.m3+a,clip.m7+b,clip.m11+c,clip.m15+d) &&
               plane(clip.m3-a,clip.m7-b,clip.m11-c,clip.m15-d);
    };
    return inside(clip.m0,clip.m4,clip.m8,clip.m12) && inside(clip.m1,clip.m5,clip.m9,clip.m13)
        && inside(clip.m2,clip.m6,clip.m10,clip.m14);
}

float ViewBounds::pixelsPerMetre(Point p,float y,float xh,float yh,float zh) const {
    // Use the nearest part of the box so a long facade stays detailed up close.
    float depth=clip.m3*p.x+clip.m7*y+clip.m11*p.z+clip.m15
               -fabsf(clip.m3)*xh-fabsf(clip.m7)*yh-fabsf(clip.m11)*zh;
    return pixelScale/std::max(.001f,depth);
}

// Draw a low-resolution height field outside the detailed tiles. Its vertices
// stay fixed in map space, including when the active section changes.
void drawFlightTerrain(const MapStream& map,Point player) {
    auto region=map.flightTerrain();
    float datum=map.active().terrain.seaLevelOffset;
    ViewBounds view;
    // Split only nearby patches. With this distance rule, neighbouring
    // patches differ by at most one level, even across root boundaries.
    auto distanceSquared=[&](Point centre,float half) {
        Point d=centre-player;
        float x=std::max(0.f,std::abs(d.x)-half),z=std::max(0.f,std::abs(d.z)-half);
        return x*x+z*z;
    };
    auto split=[&](Point centre,float half) {
        return half>limit && distanceSquared(centre,half)<25*half*half;
    };
    auto surface=[](Vertex a,Vertex b,Vertex c,bool sea) {
        triangle({a,b,c,sea?0x307c98u:0x799253u,sea?Finish::Sea:Finish::Regional},false,true);
    };
    auto emit=[&](Vertex a,Vertex b,Vertex c) {
        if(!region) return surface(a,b,c,false);
        bool wetA=a.y+datum<=0,wetB=b.y+datum<=0,wetC=c.y+datum<=0;
        if(wetA==wetB && wetB==wetC) return surface(a,b,c,wetA);
        // Split only mixed triangles at sea level. Rotate the lone wet
        // (or dry) corner to the front without changing the winding.
        if(wetA==wetB) { std::swap(a,c); std::swap(b,c); }
        else if(wetA==wetC) { std::swap(a,b); std::swap(b,c); }
        bool sea=a.y+datum<=0;
        auto shore=[&](Vertex v) {
            Vertex water=sea?a:v,land=sea?v:a;
            float depth=std::max(1.f,-map.flightNode(water.p,true)-datum);
            float t=depth/(depth+land.y+datum);
            return Vertex{water.p+(land.p-water.p)*t,-datum};
        };
        Vertex ab=shore(b),ac=shore(c);
        surface(a,ab,ac,sea);
        surface(ab,b,c,!sea);
        surface(ab,c,ac,!sea);
    };
    auto detailed=[&](Point centre) {
        return map.hasLocalDetail(centre);
    };
    auto drawPatch=[&](Point centre,float half) {
        constexpr int side=4;
        static_assert(FlightTerrain::step*side==2*limit);
        if(half==limit && detailed(centre)) return;
        float step=2*half/side;
        Vertex nodes[side+1][side+1];
        float low=1e9f,high=-1e9f;
        for(int j=0;j<=side;j++) for(int i=0;i<=side;i++) {
            Point p=centre+Point{i*step-half,j*step-half};
            float h=map.flightNode(p);
            nodes[j][i]={p,h};
            low=std::min(low,h); high=std::max(high,h);
        }
        auto finer=[&](Point delta) {
            Point other=centre+delta*(2*half);
            return half==limit?detailed(other):split(other,half);
        };
        bool west=finer({-1,0}),east=finer({1,0}),north=finer({0,-1}),south=finer({0,1});
        if(!west && !east && !north && !south &&
           !view.visible(centre,(low+high)*.5f,half,(high-low)*.5f,half)) return;
        for(int j=0;j<side;j++) for(int i=0;i<side;i++) {
            Vertex a=nodes[j][i],b=nodes[j+1][i],c=nodes[j+1][i+1],d=nodes[j][i+1];
            bool stitch[]={i==0 && west,j==side-1 && south,i==side-1 && east,j==0 && north};
            if(!stitch[0] && !stitch[1] && !stitch[2] && !stitch[3]) {
                emit(a,b,c); emit(a,c,d);
                continue;
            }
            // Match the next finer patch at its midpoint, or all 10 m
            // edge vertices where regional terrain meets a walking tile.
            Vertex mid{(a.p+c.p)*.5f,(a.y+b.y+c.y+d.y)*.25f};
            Vertex ring[]={a,b,c,d,a};
            for(int k=0;k<4;k++) {
                Vertex prev=ring[k],end=ring[k+1];
                if(stitch[k]) {
                    Point delta=end.p-prev.p;
                    float first=((k%2?i:j)%2)?5.f:10.f;
                    if(k>=2) first=15-first;
                    if(half>limit) first=step*.5f;
                    for(float t=first;t<step;t+=(half>limit?step:Terrain::step)) {
                        Point p=ring[k].p+delta*(t/step);
                        Vertex next{p,map.flightNode(p)};
                        emit(mid,prev,next);
                        prev=next;
                    }
                }
                emit(mid,prev,end);
            }
        }
    };
    auto patch=[&](auto& self,Point centre,float half)->void {
        if(distanceSquared(centre,half)>34500.f*34500.f) return;
        // Reject entire branches before sampling. Allow for all valid DEM
        // elevations and the flat fallback at the active section's datum.
        if(!view.visible(centre,4500-datum,half,4600,half) && !view.visible(centre,0,half,1,half)) return;
        if(!split(centre,half)) return drawPatch(centre,half);
        float child=half*.5f;
        for(float dz:{-child,child}) for(float dx:{-child,child})
            self(self,centre+Point{dx,dz},child);
    };
    constexpr float root=8000;
    Point origin=map.origin();
    Point anchor{std::floor((origin.x+limit)/root)*root-origin.x-limit,
                 std::floor((origin.z+limit)/root)*root-origin.z-limit};
    rlBegin(RL_TRIANGLES);
    for(int z=-5;z<=5;z++) for(int x=-5;x<=5;x++)
        patch(patch,anchor+Point{(x+.5f)*root,(z+.5f)*root},root*.5f);
    rlEnd();
    rlNormal3f(0,1,0);
    rlTexCoord2f(0,0);
}

void Daylight::bindLights(Texture2D texture,Vector3 area) {
    if(!texture.id || cycle.x>=1) area={};
    else {
        rlActiveTextureSlot(lightsSlot);
        rlEnableTexture(texture.id);
        rlActiveTextureSlot(0);
    }
    SetShaderValue(shader,lightAreaLoc,&area,SHADER_UNIFORM_VEC3);
}

void Daylight::LandBuffer::release() {
    if(vao) rlUnloadVertexArray(vao);
    if(vbo) rlUnloadVertexBuffer(vbo);
    if(lights.id) UnloadTexture(lights);
}

void Daylight::retainLand(const MapStream& map) {
    terrain.erase(std::remove_if(terrain.begin(),terrain.end(),[&](LandBuffer& entry) {
        for(auto& [key,w]:map.sections())
            if(w.landRevision==entry.revision && map.localSection(key)) return false;
        entry.release();
        return true;
    }),terrain.end());
}

// Keep draped terrain on the GPU in section coordinates. Recentring then
// changes one translation, without rebuilding roads or re-uploading vertices.
const Daylight::LandBuffer& Daylight::buffer(const World& w) {
    for(auto& entry:terrain) if(entry.revision==w.landRevision) return entry;
    auto& entry=terrain.emplace_back();
    entry.revision=w.landRevision;
    entry.lights=lightTexture(w.lights,World::lightSide);
    struct Packed { Vector3 pos,normal; Vector2 uv; Color tint; };
    std::vector<Packed> vertices;
    vertices.reserve(3*w.land.size());
    for(auto& face:w.land) {
        auto pos=[](Vertex v){ return Vector3{v.p.x,v.y,v.p.z}; };
        auto a=pos(face.a),b=pos(face.b),c=pos(face.c);
        auto normal=Vector3CrossProduct(Vector3Subtract(b,a),Vector3Subtract(c,a));
        for(auto v:{a,b,c}) vertices.push_back({v,normal,{float(face.finish),-1},GetColor((face.rgb<<8)|255)});
    }
    entry.vao=rlLoadVertexArray();
    if(!entry.vao || !rlEnableVertexArray(entry.vao)) return entry;
    entry.vbo=rlLoadVertexBuffer(vertices.data(),int(vertices.size()*sizeof(Packed)),false);
    if(entry.vbo) {
        auto attribute=[&](int index,int size,int offset,bool bytes=false) {
            int loc=shader.locs[index];
            rlSetVertexAttribute(loc,size,bytes?RL_UNSIGNED_BYTE:RL_FLOAT,bytes,sizeof(Packed),offset);
            rlEnableVertexAttribute(loc);
        };
        attribute(SHADER_LOC_VERTEX_POSITION,3,offsetof(Packed,pos));
        attribute(SHADER_LOC_VERTEX_NORMAL,3,offsetof(Packed,normal));
        attribute(SHADER_LOC_VERTEX_TEXCOORD01,2,offsetof(Packed,uv));
        attribute(SHADER_LOC_VERTEX_COLOR,4,offsetof(Packed,tint),true);
    }
    rlDisableVertexArray();
    rlDisableVertexBuffer();
    return entry;
}

void drawLand(const World& world,bool shadowPass,const ViewBounds& view,float flightHeight,Daylight* lighting) {
    const auto* buffer=lighting && !shadowPass?&lighting->buffer(world):nullptr;
    bool cached=buffer && buffer->vbo;
    if(cached) {
        rlDrawRenderBatchActive();
        Matrix t=rlGetMatrixTransform();
        Vector3 offset{t.m12,t.m13,t.m14};
        SetShaderValue(lighting->shader,lighting->sectionLoc,&offset,SHADER_UNIFORM_VEC3);
        lighting->bindLights(buffer->lights,{offset.x,offset.z,.5f/limit});
    }
    auto batch=world.landBatches.begin();
    auto submit=[&](size_t end) {
        if(cached) {
            auto shader=lighting->shader;
            rlEnableShader(shader.id);
            rlSetUniformMatrix(shader.locs[SHADER_LOC_MATRIX_MVP],MatrixMultiply(rlGetMatrixModelview(),rlGetMatrixProjection()));
            rlEnableVertexArray(buffer->vao);
        } else rlBegin(RL_TRIANGLES);
        size_t first=end,stop=end;
        for(;batch!=world.landBatches.end() && batch->first<end;++batch) {
            const auto& e=batch->extent;
            if(!view.visible(batch->centre.p,batch->centre.y,e.p.x,e.y,e.p.z)) continue;
            if(cached) {
                // Merge contiguous visible runs without changing layer order.
                if(stop!=batch->first) {
                    if(stop>first) rlDrawVertexArray(int(3*first),int(3*(stop-first)));
                    first=batch->first;
                }
                stop=batch->end;
            } else for(size_t i=batch->first;i<batch->end;i++) triangle(world.land[i],shadowPass,true);
        }
        if(cached) {
            if(stop>first) rlDrawVertexArray(int(3*first),int(3*(stop-first)));
            rlDisableVertexArray();
            rlDisableShader();
        } else rlEnd();
    };
    submit(world.baseCount);
    if(!shadowPass) {
        // Test decals against the terrain, including nearer ridges. Keep the
        // base depth intact so intersecting decals still follow paint order.
        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        // Drape clips each decal to the same planes as the ground. In first
        // person the combined view/projection translation can be hundreds of
        // metres, even for a pixel at our feet. Bias the constant term by two
        // float steps at 256 m. After division by w this shrinks with distance.
        const Matrix projection=rlGetMatrixProjection();
        Matrix biased=projection;
        constexpr float epsilon=std::numeric_limits<float>::epsilon();
        // At cruising altitude the same rounding error scales with the
        // camera-to-ground distance. Keep runway paint and water continuous.
        biased.m14-=projection.m11!=0 ? (512.f+6*flightHeight)*epsilon : .00000048f;
        rlSetMatrixProjection(biased);
        submit(world.land.size());
        rlDrawRenderBatchActive();
        rlSetMatrixProjection(projection);
        rlEnableDepthMask();
    }
    if(cached) {
        Vector3 zero{};
        SetShaderValue(lighting->shader,lighting->sectionLoc,&zero,SHADER_UNIFORM_VEC3);
        if(auto& map=lighting->overview)
            lighting->bindLights(lighting->regionalLights,{map->centre.x-lighting->origin.x,map->centre.z-lighting->origin.z,.5f/map->radius});
        else lighting->bindLights({},{});
    }
    rlNormal3f(0,1,0);
    rlTexCoord2f(0,0);
}
