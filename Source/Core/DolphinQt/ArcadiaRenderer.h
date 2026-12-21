// Generated from Arcadia/tools/opening-renderer. Modified 2026-12-21.
// SPDX-License-Identifier: MIT
// Offscreen worker only. Never bind or borrow the game's graphics context.
#pragma once
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <vector>
#include <cstdint>
#include <cstring>
#include <chrono>
#include <cstdlib>

namespace arcadia_intro {
struct Layer { const char* name; int w, h, channels; };
struct Scene { const char* name; const char* code; const Layer* layers; int count; };

class Renderer {
    using U = unsigned;
    using I = int;
    using Clock = std::chrono::steady_clock;
    HWND window = nullptr;
    HDC dc = nullptr;
    HGLRC context = nullptr;
    HMODULE library = nullptr;
    HMODULE gdi = nullptr;
    HGLRC (WINAPI *create)(HDC) = nullptr;
    BOOL (WINAPI *destroy)(HGLRC) = nullptr;
    BOOL (WINAPI *bind)(HDC,HGLRC) = nullptr;
    PROC (WINAPI *address)(LPCSTR) = nullptr;
    struct Program { U id = 0, textures[8]{}; int time = -1, count = 0; };
    Program programs[2];
    int current = -1, w = 0, h = 0;

#define ARC_FUNCTIONS(X) \
    X(U, CreateShader, U) X(void, ShaderSource, U,I,const char**,const I*) \
    X(void, CompileShader,U) X(void, GetShaderiv,U,U,I*) X(void, DeleteShader,U) \
    X(U, CreateProgram,void) X(void, AttachShader,U,U) X(void, LinkProgram,U) \
    X(void, GetProgramiv,U,U,I*) X(void, UseProgram,U) X(I, GetUniformLocation,U,const char*) \
    X(void, Uniform1i,I,I) X(void, Uniform1f,I,float) X(void, GenTextures,I,U*) \
    X(void, ActiveTexture,U) X(void, BindTexture,U,U) X(void, TexParameteri,U,U,I) \
    X(void, TexImage2D,U,I,I,I,I,I,U,U,const void*) X(void, PixelStorei,U,I) \
    X(void, GenFramebuffers,I,U*) X(void, BindFramebuffer,U,U) \
    X(void, FramebufferTexture2D,U,U,U,U,I) X(U,CheckFramebufferStatus,U) \
    X(void, GenVertexArrays,I,U*) X(void, BindVertexArray,U) X(void, Viewport,I,I,I,I) \
    X(void, DrawArrays,U,I,I) X(void, ReadPixels,I,I,I,I,U,U,void*) X(U,GetError,void)
#define ARC_DECLARE(R,F,...) R (APIENTRY *F)(__VA_ARGS__) = nullptr;
    ARC_FUNCTIONS(ARC_DECLARE)
#undef ARC_DECLARE

    template<class T> bool resolve(T& fn, const char* name, HMODULE lib) {
        auto p = GetProcAddress(lib, name);
        if (!p && address) p = address(name);
        auto id = reinterpret_cast<std::uintptr_t>(p);
        if (id <= 3 || id == ~std::uintptr_t(0)) return false;
        std::memcpy(&fn,&p,sizeof(fn));
        return true;
    }
    bool initialize() {
        library = LoadLibraryExW(L"opengl32.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        gdi = LoadLibraryExW(L"gdi32.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        decltype(&ChoosePixelFormat) choose{};
        decltype(&SetPixelFormat) set{};
        if (!library || !gdi || !resolve(choose,"ChoosePixelFormat",gdi) ||
            !resolve(set,"SetPixelFormat",gdi) || !resolve(create,"wglCreateContext",library) ||
            !resolve(destroy,"wglDeleteContext",library) || !resolve(bind,"wglMakeCurrent",library) ||
            !resolve(address,"wglGetProcAddress",library)) return false;
        window = CreateWindowExW(0,L"STATIC",L"",WS_POPUP,0,0,1,1,nullptr,nullptr,nullptr,nullptr);
        if (!window || !(dc=GetDC(window))) return false;
        PIXELFORMATDESCRIPTOR fmt{};
        fmt.nSize=sizeof(fmt); fmt.nVersion=1;
        fmt.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL;
        fmt.iPixelType=PFD_TYPE_RGBA; fmt.cColorBits=32;
        int index=choose(dc,&fmt);
        if (!index || !set(dc,index,&fmt) || !(context=create(dc)) || !bind(dc,context)) return false;
#define ARC_LOAD(R,F,...) if (!resolve(F,"gl" #F,library)) return false;
        ARC_FUNCTIONS(ARC_LOAD)
#undef ARC_LOAD
#undef ARC_FUNCTIONS
        U vao=0, fbo=0, target=0;
        GenVertexArrays(1,&vao); BindVertexArray(vao);
        GenFramebuffers(1,&fbo); BindFramebuffer(0x8D40,fbo);
        GenTextures(1,&target); BindTexture(0x0DE1,target);
        TexImage2D(0x0DE1,0,0x8058,w,h,0,0x1908,0x1401,nullptr);
        FramebufferTexture2D(0x8D40,0x8CE0,0x0DE1,target,0);
        Viewport(0,0,w,h);
        PixelStorei(0x0CF5,1);
        return CheckFramebufferStatus(0x8D40)==0x8CD5 && !GetError();
    }
    bool attach(U id,U type,const char* code) {
        U shader=CreateShader(type);
        ShaderSource(shader,1,&code,nullptr); CompileShader(shader);
        I ok=0;
        GetShaderiv(shader,0x8B81,&ok);
        if (ok) AttachShader(id,shader);
        DeleteShader(shader);
        return ok!=0;
    }
    bool prepare(Program& p,const Scene& scene,const std::filesystem::path& root) {
        p.id=CreateProgram();
        if (!attach(p.id,0x8B31,"#version 330\nout vec2 uv; void main(){uv=vec2((gl_VertexID<<1)&2,gl_VertexID&2);gl_Position=vec4(uv*2.-1.,0.,1.);}") ||
            !attach(p.id,0x8B30,scene.code)) return false;
        LinkProgram(p.id);
        I ok=0;
        GetProgramiv(p.id,0x8B82,&ok);
        if (!ok || scene.count>8) return false;
        UseProgram(p.id); p.time=GetUniformLocation(p.id,"uTime");
        p.count=scene.count;
        if (!p.count) return p.time>=0;
        std::ifstream file(root/scene.name,std::ios::binary);
        if (!file) return false;
        GenTextures(p.count,p.textures);
        for (int i=0;i<p.count;++i) {
            auto layer=scene.layers[i];
            std::vector<unsigned char> data(size_t(layer.w)*layer.h*layer.channels);
            if (!file.read(reinterpret_cast<char*>(data.data()),data.size())) return false;
            ActiveTexture(0x84C0+i); BindTexture(0x0DE1,p.textures[i]);
            TexParameteri(0x0DE1,0x2801,0x2601); TexParameteri(0x0DE1,0x2800,0x2601);
            TexParameteri(0x0DE1,0x2802,0x812F); TexParameteri(0x0DE1,0x2803,0x812F);
            const U formats[]={0,0x1903,0x8227,0x1907,0x1908};
            U fmt=formats[layer.channels];
            TexImage2D(0x0DE1,0,fmt,layer.w,layer.h,0,fmt,0x1401,data.data());
            Uniform1i(GetUniformLocation(p.id,layer.name),i);
        }
        return file.peek()==EOF && !GetError() && p.time>=0;
    }
public:
    Renderer()=default;
    Renderer(const Renderer&)=delete;
    Renderer& operator=(const Renderer&)=delete;
    ~Renderer() {
        if (context) { bind(nullptr,nullptr); destroy(context); }
        if (dc) ReleaseDC(window,dc);
        if (window) DestroyWindow(window);
        if (library) FreeLibrary(library);
        if (gdi) FreeLibrary(gdi);
    }
    bool draw(int frame,void* pixels,bool bgra=false) {
        const int index=frame>=120;
        const Program& p=programs[index];
        if (index!=current) {
            UseProgram(p.id);
            for (int i=0;i<p.count;++i) {
                ActiveTexture(0x84C0+i);
                BindTexture(0x0DE1,p.textures[i]);
            }
            current=index;
        }
        Uniform1f(p.time,float(frame-index*120)/30.f);
        DrawArrays(4,0,3);
        ReadPixels(0,0,w,h,bgra?0x80E1:0x1908,0x1401,pixels);
        return !GetError();
    }
    bool start(const std::filesystem::path& movie,const Scene& first,const Scene* second,
               int width=1280,int height=720) {
        // The launcher supplies a path to the existing movie. Only data textures
        // come from that folder. All executable shaders are built into the host.
        if (GetEnvironmentVariableW(L"ARCADIA_FORCE_VIDEO",nullptr,0)) return false;
        auto root=movie.parent_path()/"renderer";
        w=width; h=height;
        if (!initialize() || !prepare(programs[0],first,root) ||
            (second && !prepare(programs[1],*second,root))) return false;
        // Warm both programs before audio starts. Reject slow readback or a
        // software driver rather than letting presentation drift behind sound.
        std::vector<unsigned char> test(size_t(w)*h*4);
        for (int f : {30,165}) {
            if (f>=120 && !second) break;
            if (!draw(f,test.data())) return false;
            auto begin=Clock::now();
            if (!draw(f+1,test.data()) || Clock::now()-begin>std::chrono::milliseconds(25)) return false;
        }
        OutputDebugStringW(L"Arcadia Power On: real-time renderer active\n");
        return true;
    }
};
} // namespace arcadia_intro

namespace arcadia_intro {
inline constexpr Scene PowerOn{"Power-On.bin",R"GLSL(#version 330
#define POWER_ON
// Logical coordinates in 720p design pixels. Uniform time is independent of refresh rate.
uniform float uTime;
in vec2 uv;
out vec4 pixel;
float sat(float x){return clamp(x,0.,1.);}
float ramp(float a,float b,float x){float u=sat((x-a)/(b-a));return u*u*(3.-2.*u);}
float sq(float a){return a*a;}
float gauss(float x){return exp(-.5*x*x);}
float spot(vec2 p,float scale){return exp(-.5*dot(p,p)/(scale*scale));}
float ink(float d){return sat(.5-d);}
float box(vec2 p,vec2 r){vec2 v=abs(p)-r;return length(max(v,0.))+min(max(v.x,v.y),0.);}
float hash21(vec2 p){
    vec3 p3=fract(p.xyx*vec3(.1031,.1030,.0973));
    p3+=dot(p3,p3.yzx+33.33);
    return fract((p3.x+p3.y)*p3.z);
}
float fadeOut(float f){return 1.-ramp(137.8,149.6,f);}
vec3 drawScene(vec2 p,float frame);
void main(){
    pixel=vec4(clamp(drawScene(uv*vec2(1280.,720.),uTime*30.),vec3(0.),vec3(1.)),1.);
}

// Measured from the 30 fps launch clip. Two dips under the crackles.
float titleLight(float f){
    if(f<55.8)return 0.;
    if(f<57.8)return 1.;
    if(f<59.8)return .25;
    if(f<60.8)return 1.;
    if(f<65.8)return .55;
    return 1.;
}

// Power On / rounded arch, seven custom glyphs, CRT beam and tube collapse.
// All geometry, static and scan lines are evaluated in the shader.
float arch(vec2 p){
    p-=vec2(640.,250.);
    float stem=abs(length(vec2(p.x,min(0.,p.y)))-80.)-20.;
    return ink(min(max(stem,p.y-130.),box(p-vec2(0.,58.),vec2(62.,18.))));
}
float capA(vec2 p){
    float side=abs(p.x)-14.5-p.y*.35;
    float cut=max(side+11.8,max(p.y-5.,-p.y-9.));
    cut=min(cut,max(side+11.8,13.-p.y));
    return max(max(side,abs(p.y)-20.5),-cut);
}
float word(vec2 p){
    if(p.y<451.||p.y>496.||p.x<454.||p.x>826.)return 0.;
    float y=p.y-473.5;
    float a=min(min(abs(p.x-477.7),abs(p.x-650.25)),abs(p.x-802.3));
    float d=capA(vec2(a,y));
    // R
    vec2 q=vec2(p.x-519.,y);
    d=min(d,box(q-vec2(5.8,0.),vec2(5.8,20.5)));
    float bowl=length(vec2(max(q.x-19.2,0.),q.y+6.6));
    d=min(d,max(7.-q.x,abs(bowl-9.5)-4.5));
    d=min(d,max(abs(q.x-20.-.52*(q.y-4.))-6.45,abs(q.y-12.)-8.5));
    // C
    q=vec2(p.x-593.2,y);
    float c=abs(length(q*vec2(1.02,1.))-15.6)-5.5;
    d=min(d,max(c,min(q.x,5.-abs(q.y))));
    // D and I
    q=vec2(p.x-691.6,y);
    float dd=length(vec2(max(q.x-15.8,0.),q.y));
    d=min(d,max(-q.x,min(abs(dd-15.55)-4.95,box(q-vec2(5.7,0.),vec2(5.7,20.5)))));
    return ink(min(d,box(vec2(p.x-754.9,y),vec2(5.75,20.5))));
}
// Values are measured on the 30 Hz reference clock. Interpolate for faster displays.
vec4 lockPose(float i){
    if(i<38.)return vec4(3.,125.,-9.,.016);
    if(i<39.)return vec4(2.69,120.,-8.,.075);
    if(i<40.)return vec4(2.37,106.,-7.,.19);
    if(i<41.)return vec4(1.92,78.,-6.,.40);
    if(i<42.)return vec4(1.35,40.,-3.,.70);
    if(i<43.)return vec4(1.,10.,-1.,1.);
    if(i<44.)return vec4(1.,7.,-1.,1.);
    if(i<45.)return vec4(1.,5.,-1.,1.);
    if(i<46.)return vec4(1.,3.5,-.7,1.);
    if(i<47.)return vec4(1.,2.5,-.5,1.);
    if(i<48.)return vec4(1.,1.6,0.,1.);
    if(i<49.)return vec4(1.,1.,0.,1.);
    return vec4(1.,0.,0.,1.);
}
vec2 kick(float i){
    if(i<42.||i>=51.)return vec2(0.);
    if(i<43.)return vec2(-4.,2.);
    if(i<44.)return vec2(-7.,4.);
    if(i<45.)return vec2(5.,-4.);
    if(i<46.)return vec2(1.,-2.);
    if(i<47.)return vec2(-4.,2.);
    if(i<48.)return vec2(3.,-2.);
    if(i<49.)return vec2(1.,-1.);
    if(i<50.)return vec2(-2.,1.);
    return vec2(-.5,.5);
}
float collapse(float i){
    if(i<=96.)return 1.;
    if(i<98.)return .976;
    if(i<99.)return .87;
    if(i<100.)return .613;
    if(i<101.)return .265;
    if(i<102.)return .084;
    return .012;
}
float iris(float f){
    if(f<18.)return 1.8;
    if(f<19.)return 39.5;
    if(f<20.)return 190.;
    if(f<21.)return 312.;
    if(f<22.)return 353.;
    return 360.;
}
float noiseLevel(float i){
    if(i<25.||i>37.)return 0.;
    if(i<26.)return .56;
    if(i<27.)return .54;
    if(i<28.)return .48;
    if(i<29.)return .45;
    if(i<31.)return .425;
    return .405*(1.-ramp(32.,38.,i));
}
float flash(float i){
    if(i<23.)return 1.;
    if(i<24.)return .974;
    if(i<25.)return .893;
    if(i<26.)return .61;
    if(i<27.)return .449;
    if(i<28.)return .34;
    if(i<29.)return .276;
    if(i<30.)return .23;
    return mix(.21,.0,ramp(28.,39.,i));
}
vec3 drawScene(vec2 p,float f){
    float k=floor(f+.0001),t=sat(f-k);
    if(k>=108.)return vec3(0.);
    vec2 q=p-vec2(640.,360.);
    vec2 a=abs(q);
    float line=mod(floor(p.y),4.)<2.?1.:.722;
    float rad=length(q/vec2(640.,360.));
    float fall=1.-.68*sat((rad-.815)/.614);
    if(f<13.){
        float size=mix(1.9,10.5,ramp(7.45,11.85,f));
        float beam=1.2*spot(q,size)+.18*spot(q,size*1.75);
        return vec3(min(beam,1.)*line);
    }
    if(f<17.5){
        float extent=2.+651.*ramp(12.35,16.28,f);
        return vec3(1.1*gauss(q.y/1.53)*ramp(-2.,2.,extent-a.x)*fall*line);
    }
    vec3 bg=vec3(.034,.045,.139)*fall*line;
    if(f<38.){
        float v=mix(iris(k),iris(k+1.),t);
        float white=mix(flash(k),flash(k+1.),t);
        float noise=mix(noiseLevel(k),noiseLevel(k+1.),t);
        float stat=hash21(floor(p*.71)+vec2(17.3,123.41)*k)-.5;
        float lum=sat(white+noise*stat);
        bg=bg*(1.-white)+lum*fall*line;
        bg*=ramp(-.6,.6,v-a.y);
        if(f<37.)return bg;
    }
    if(f>=102.){
        float tail=1.-ramp(103.7,107.3,f);
        float h=mix(2.9,.8,ramp(102.,103.,f));
        return (vec3(.12,.16,.4)+vec3(.91,.87,.81)*ramp(2.,-2.,a.x-max(4.,tail*170.)))
            *gauss(q.y/h)*ramp(2.,-2.,a.x-max(6.,tail*640.))*ramp(108.,107.,f);
    }
    float sy=mix(collapse(k),collapse(k+1.),t);
    vec2 screen=vec2(p.x,q.y/sy+360.);
    vec4 pose=mix(lockPose(k),lockPose(k+1.),t);
    vec2 j=mix(kick(k),kick(k+1.),t);
    vec2 point=(screen-vec2(640.,265.)-j)/pose.x+vec2(640.,265.);
    vec2 delta=pose.yz/pose.x;
    float r=arch(point+delta), g=arch(point), b=arch(point-delta);
    vec3 logo=clamp(vec3(.83*r+.08*g+.09*b,.10*r+.58*g+.32*b,.07*r+.30*g+.63*b),0.,1.)*pose.w;
    logo=max(logo,vec3(word(screen)*titleLight(f)));
    float light=1.+2.4*pow(1.-sy,2.);
    float cutoff=ramp(-1.,1.,360.-abs(screen.y-360.));
    return mix(bg,vec3(line),logo)*light*cutoff;
}
)GLSL",nullptr,0};
inline constexpr Layer GekkoLayers[] = {
    {"uFace",1280,720,3},
    {"uTextPlate",500,136,3},
    {"uRunner",370,406,3},
    {"uPrint",64,64,3},
};
inline constexpr Scene Gekko{"Gekko.bin",R"GLSL(#version 330
#define GEKKO
// Logical coordinates in 720p design pixels. Uniform time is independent of refresh rate.
uniform float uTime;
in vec2 uv;
out vec4 pixel;
float sat(float x){return clamp(x,0.,1.);}
float ramp(float a,float b,float x){float u=sat((x-a)/(b-a));return u*u*(3.-2.*u);}
float sq(float a){return a*a;}
float gauss(float x){return exp(-.5*x*x);}
float spot(vec2 p,float scale){return exp(-.5*dot(p,p)/(scale*scale));}
float ink(float d){return sat(.5-d);}
float box(vec2 p,vec2 r){vec2 v=abs(p)-r;return length(max(v,0.))+min(max(v.x,v.y),0.);}
float hash21(vec2 p){
    vec3 p3=fract(p.xyx*vec3(.1031,.1030,.0973));
    p3+=dot(p3,p3.yzx+33.33);
    return fract((p3.x+p3.y)*p3.z);
}
float fadeOut(float f){return 1.-ramp(137.8,149.6,f);}
vec3 drawScene(vec2 p,float frame);
void main(){
    pixel=vec4(clamp(drawScene(uv*vec2(1280.,720.),uTime*30.),vec3(0.),vec3(1.)),1.);
}

// Gekko. The runner, track sprite and final artwork are independent static textures.
// Positions are in 1280 x 720 design space. Times use the reference's 30 Hz clock.
uniform sampler2D uFace;
uniform sampler2D uTextPlate;
uniform sampler2D uRunner;
uniform sampler2D uPrint;
const vec2 steps[10]=vec2[10](vec2(41.,569.),vec2(81.,431.),vec2(193.,347.),
 vec2(234.,249.),vec2(347.,210.),vec2(401.,136.),vec2(508.,140.),vec2(581.,94.),
 vec2(684.,133.),vec2(780.,125.));
const float angles[10]=float[10](.63,-.28,.76,0.,.93,.23,.98,.89,.85,1.12);
const vec2 canvas=vec2(1280.,720.);
vec3 track(vec2 p,float f,out float world){
    vec3 lights=vec3(0.);
    world=0.;
    for(int i=0;i<10;i++){
        float age=f-2.85-2.073*float(i);
        if(age<0.)continue;
        vec2 v=p-steps[i];
        float r2=dot(v,v);
        float life=ramp(0.,.95,age);
        world=max(world,life*exp(-r2/23600.));
        if(r2>4900.)continue;
        float flare=exp(-max(0.,age-.9)*.265);
        float a=angles[i];
        vec2 local=mat2(cos(a),-sin(a),sin(a),cos(a))*v/(1.+.10*flare);
        vec3 inkColor=texture(uPrint,local/64.+.5).rgb;
        float stamp=ramp(31.,24.,max(abs(local.x),abs(local.y)));
        lights+=life*(inkColor*(.854+.54*flare)*stamp+
           vec3(.38,.19,.55)*(.14+.18*flare)*spot(v,20.)+vec3(.50,.68,.48)*flare*spot(v,10.));
    }
    return lights;
}
float wrapAngle(vec2 v){
    float a=atan(-v.y,v.x);
    return a<-.1?a+6.283185:a;
}
float sweepAngle(float f){
    if(f<22.)return mix(.50,1.51,sat(f-21.));
    if(f<23.)return mix(1.51,2.29,f-22.);
    if(f<24.)return mix(2.29,3.73,f-23.);
    if(f<25.)return mix(3.73,4.32,f-24.);
    return mix(4.32,6.16,ramp(24.2,30.6,f));
}
vec3 runner(vec2 p,float f,vec3 bg){
    vec2 st=(p-vec2(434.,110.))/vec2(370.,406.);
    if(any(lessThan(st,vec2(0.)))||any(greaterThan(st,vec2(1.))))return bg;
    vec3 body=texture(uRunner,st).rgb;
    // Exclude the footprints just above the head and the upper hand.
    if(p.y<142. && p.x<665.||p.y<130.||p.x>775.)return bg;
    if(p.x>=665.&&p.x<713.&&p.y<149.-.33*(p.x-665.))return bg;
    if(p.x>734. && p.y<132.+.55*(p.x-734.))return bg;
    float cut=ramp(.064,.179,max(body.r,body.b));
    float a=wrapAngle(p-vec2(642.,330.));
    float left=sweepAngle(f)-a;
    float reveal=ramp(-.18,.08,left);
    vec3 lit=body+vec3(.67,.42,.9)*gauss(left/.179)*ramp(31.,28.,f);
    return mix(bg,lit,reveal*cut);
}
float ripple(vec2 p){
    return min(min(length(p-vec2(597.,164.)),length(p-vec2(689.,253.))),
               min(length(p-vec2(482.,338.)),length(p-vec2(603.,374.))));
}
vec3 drawScene(vec2 p,float f){
    if(f<2.75||f>=149.8)return vec3(0.);
    vec2 center=vec2(640.,318.);
    float j=(f-69.)*2.654;
    float shake=ramp(68.9,69.,f)*exp(-max(0.,f-69.)*.88);
    p-=vec2(0.,3.35*cos(j))*shake+vec2(2.,1.)*gauss((f-74.)/.36);
    vec3 art=texture(uFace,p/canvas).rgb;
    if(f>=94.)return art*fadeOut(f);
    vec2 v=p-center;
    float radius=length(v);
    float hexagon=max(abs(v.x),dot(abs(v),vec2(.5,.8660254)))-176.;
    // Title is exposed in two beats. The small type has its own soft entrance.
    if(p.y>536.&&p.y<671.&&p.x>390.&&p.x<890.){
        float edge=ramp(.0,9.,min(min(p.x-390.,890.-p.x),min(p.y-536.,671.-p.y)));
        bool caption=p.y>629.;
        float beat=p.x<688.?70.:74.;
        float age=f-beat;
        vec2 anchor=vec2(beat<72.?547.:781.,585.);
        vec2 local=anchor+(p-anchor)/(1.+.058*exp(-max(0.,age)*1.47));
        vec3 stamp=caption?art:texture(uFace,local/canvas).rgb;
        float show=caption?ramp(76.7,80.7,f):ramp(-.65,.0,age);
        float boost=caption?.35*gauss((f-80.)/1.3):.57*exp(-max(0.,age)*.49);
        vec3 plate=texture(uTextPlate,(p-vec2(390.,536.))/vec2(500.,136.)).rgb;
        float l=sat((stamp.r-.125)*1.5);
        vec3 face=mix(plate,stamp+vec3(.91,.84,1.)*boost*l,show);
        vec3 result=mix(art,face,edge)*ramp(radius-120.,radius+85.,(f-48.9)*42.2);
        float sheen=gauss((p.x+.27*(p.y-600.)-(338.+(f-86.)*158.))/68.);
        return result+vec3(.44,.41,.52)*sheen*(l+.045)*show;
    }
    float wake;
    vec3 paws=track(p,f,wake);
    vec3 bg=min(art,vec3(.19))*.5*wake*ramp(0.,25.,hexagon);
    bg+=paws*ramp(51.,31.,f);
    if(f<21.)return bg;
    vec3 under=runner(p,f,bg);
    if(f<35.)return under;
    float d=ripple(p), reach=5.+max(f-35.38,0.)*47.;
    float block=ramp(19.,-14.,d-reach)*ramp(35.4,36.25,f);
    float pulse=gauss((d-reach)/6.)*ramp(35.,36.,f)*ramp(41.,38.,f);
    float aperture=ramp(19.,-13.,hexagon)*block;
    vec3 col=mix(under,art,aperture);
    col+=vec3(.72,.39,.98)*pulse*ramp(21.,0.,hexagon);
    col+=vec3(.10,.06,.17)*gauss((hexagon-2.)/20.)*gauss((f-40.)/2.);
    // The circuit grid activates outward from the cube, followed by the eye.
    float sweep=(f-48.9)*42.2;
    float base=ramp(-120.,85.,sweep-radius);
    col=mix(col,art,base);
    col+=vec3(.34,.24,.73)*gauss((radius-sweep)/33.)*ramp(175.,260.,radius)*art;
    vec2 eye=p-vec2(727.,170.);
    float glint=gauss((f-65.)/4.0);
    col+=glint*vec3(.77,.60,1.)*(.98*spot(eye,6.)+.41*spot(eye,17.)
        +.53*spot(eye*vec2(.22,1.),1.4)+.34*spot(eye*vec2(1.,.32),1.25));
    return col;
}
)GLSL",GekkoLayers,4};
inline constexpr Layer BroadwayLayers[] = {
    {"uArt",1344,756,3},
    {"uPlate",1344,756,3},
    {"uChip",1344,756,4},
    {"uTube",1344,756,4},
    {"uType",1344,756,2},
};
inline constexpr Scene Broadway{"Broadway.bin",R"GLSL(#version 330
#define BROADWAY
// Logical coordinates in 720p design pixels. Uniform time is independent of refresh rate.
uniform float uTime;
in vec2 uv;
out vec4 pixel;
float sat(float x){return clamp(x,0.,1.);}
float ramp(float a,float b,float x){float u=sat((x-a)/(b-a));return u*u*(3.-2.*u);}
float sq(float a){return a*a;}
float gauss(float x){return exp(-.5*x*x);}
float spot(vec2 p,float scale){return exp(-.5*dot(p,p)/(scale*scale));}
float ink(float d){return sat(.5-d);}
float box(vec2 p,vec2 r){vec2 v=abs(p)-r;return length(max(v,0.))+min(max(v.x,v.y),0.);}
float hash21(vec2 p){
    vec3 p3=fract(p.xyx*vec3(.1031,.1030,.0973));
    p3+=dot(p3,p3.yzx+33.33);
    return fract((p3.x+p3.y)*p3.z);
}
float fadeOut(float f){return 1.-ramp(137.8,149.6,f);}
vec3 drawScene(vec2 p,float frame);
void main(){
    pixel=vec4(clamp(drawScene(uv*vec2(1280.,720.),uTime*30.),vec3(0.),vec3(1.)),1.);
}

vec2 ribbon(float t){
    vec2 u=vec2(0.);
    u=vec2(742.75568,148.94420);
    u=mix(u,vec2(780.98810,151.28160),sat((t-0.0000000)/0.0369293));
    u=mix(u,vec2(813.53607,153.58046),sat((t-0.0369293)/0.0314582));
    u=mix(u,vec2(843.69305,180.57663),sat((t-0.0683875)/0.0390227));
    u=mix(u,vec2(853.68921,205.82579),sat((t-0.1074102)/0.0261814));
    u=mix(u,vec2(854.51740,232.46338),sat((t-0.1335916)/0.0256941));
    u=mix(u,vec2(845.90894,263.23145),sat((t-0.1592857)/0.0308031));
    u=mix(u,vec2(833.86139,290.36661),sat((t-0.1900889)/0.0286240));
    u=mix(u,vec2(813.13501,320.18561),sat((t-0.2187129)/0.0350115));
    u=mix(u,vec2(793.01703,338.20721),sat((t-0.2537244)/0.0260402));
    u=mix(u,vec2(755.12726,359.21628),sat((t-0.2797647)/0.0417698));
    u=mix(u,vec2(733.57501,374.45239),sat((t-0.3215345)/0.0254468));
    u=mix(u,vec2(701.85059,386.12338),sat((t-0.3469813)/0.0325901));
    u=mix(u,vec2(675.25800,417.50043),sat((t-0.3795714)/0.0396542));
    u=mix(u,vec2(684.00000,336.00000),sat((t-0.4192256)/0.0790266));
    u=mix(u,vec2(686.20740,265.63736),sat((t-0.4982521)/0.0678711));
    u=mix(u,vec2(668.06415,269.49802),sat((t-0.5661232)/0.0178838));
    u=mix(u,vec2(631.47388,284.81635),sat((t-0.5840070)/0.0382439));
    u=mix(u,vec2(609.25977,302.71683),sat((t-0.6222510)/0.0275051));
    u=mix(u,vec2(587.52765,319.95007),sat((t-0.6497560)/0.0267404));
    u=mix(u,vec2(553.68567,343.52609),sat((t-0.6764965)/0.0397645));
    u=mix(u,vec2(534.15820,360.50198),sat((t-0.7162609)/0.0249463));
    u=mix(u,vec2(515.68524,378.94659),sat((t-0.7412072)/0.0251679));
    u=mix(u,vec2(500.94025,402.97021),sat((t-0.7663751)/0.0271762));
    u=mix(u,vec2(495.49054,433.39111),sat((t-0.7935513)/0.0297962));
    u=mix(u,vec2(489.45450,462.61929),sat((t-0.8233475)/0.0287739));
    u=mix(u,vec2(490.96640,490.73444),sat((t-0.8521215)/0.0271454));
    u=mix(u,vec2(506.31372,523.29926),sat((t-0.8792669)/0.0347083));
    u=mix(u,vec2(541.32910,547.54163),sat((t-0.9139752)/0.0410601));
    u=mix(u,vec2(565.50793,547.59125),sat((t-0.9550353)/0.0233112));
    u=mix(u,vec2(587.96680,547.74957),sat((t-0.9783465)/0.0216535));
    return u;
}

// Broadway / the chip, trace, pins, face and type use the supplied artwork layers.
// The normalised arc-length table in Ribbon.glsl is generated from path and cum.
uniform sampler2D uArt;
uniform sampler2D uPlate;
uniform sampler2D uChip;
uniform sampler2D uTube;
uniform sampler2D uType;
const vec2 sizeB=vec2(1344.,756.);
const vec3 cyan=vec3(.39,.83,1.);
const vec3 ice=vec3(.76,.95,1.);
float exposure(float f){
    return ramp(2.65,3.87,f)*(1.-.37*gauss((f-6.)/.58));
}
vec3 dust(vec2 p,float f){
    float a=0.;
    for(int i=0;i<17;i++){
        float id=float(i);
        vec2 q=vec2(672.+(hash21(vec2(17.3,id))-.5)*220.,mod(hash21(vec2(id,12.12))*570.+f*1.53,570.));
        q.x+=10.*sin(f*.052+id*2.);
        float light=.18+.72*sq(sin(id*13.6+f*.065));
        a+=light*(spot(p-q,1.27)+.14*spot(p-q,4.9));
    }
    return vec3(.96,.967,.89)*a;
}
vec3 bolt(vec2 p,float f,float u){
    vec2 head=ribbon(u);
    float incoming=1.-ramp(21.2,22.2,f);
    head=mix(head,vec2(744.,150.)+(22.-f)*vec2(99.,-37.),incoming);
    float on=ramp(15.4,17.8,f)*ramp(42.97,42.15,f);
    float hidden=ramp(.419,.465,u)*ramp(.567,.523,u);
    vec2 rel=p-head;

    vec3 total=(ice*(1.8*spot(rel,11.5)+.54*spot(rel,23.))+cyan*.245*spot(rel,55.));
    if(f<23.){
        vec2 along=vec2(.936,-.352);
        float s=dot(rel,along);
        float across=dot(rel,vec2(-along.y,along.x));
        float tail=ramp(-5.,20.,s)*ramp(237.,23.,s);
        total+=ice*tail*(1.65*gauss(across/3.2)+.2*gauss(across/9.7))*ramp(23.,21.,f);
    }
    return total*(1.-.96*hidden)*on;
}
float letter(vec2 p){
    float x=p.x;
    return step(460.,x)+step(527.,x)+step(595.,x)+step(670.,x)+step(735.,x)+step(824.,x)+step(884.,x);
}
vec3 drawScene(vec2 pixelB,float f){
    if(f<2.61||f>=149.8)return vec3(0.);
    vec2 p=pixelB*1.05;
    vec2 uvB=p/sizeB;
    vec3 art=texture(uArt,uvB).bgr;
    if(f>=94.)return art*fadeOut(f);
    vec3 plate=texture(uPlate,uvB).bgr;
    vec4 mask=texture(uChip,uvB); // frame, crystal, pins, combined
    vec4 strip=texture(uTube,uvB); // inside ribbon, outside, position, distance
    vec2 type=texture(uType,uvB).rg;
    vec2 d=p-vec2(672.,348.);
    float r=length(d);
    float luma=dot(art,vec3(.23,.66,.11));
    float u=ramp(22.,42.,f);
    float s=strip.z;
    float dist=strip.w*96.;
    float on=ramp(21.93,22.28,f);
    float windowB=ramp(.57,.58,s)+ramp(.443,.418,s);
    float reveal=ramp(-.012,.012,u-s)*on*windowB;
    float pathArea=mix(strip.g,strip.r,mask.r);
    float charge=reveal*pathArea;
    float blink=exposure(f);
    // Interior starts as smoky glass. The sleeve and pins catch the overhead light.

    vec3 interior=vec3(.044,.055,.062)+.036*vec3(luma)+.018*art;
    vec3 metal=mix(art,vec3(luma),.59)*(.46+.20*ramp(506.,181.,p.y));
    vec3 body=mix(metal,interior,max(mask.g,strip.r));
    vec3 col=body*mask.a;
    float overhead=gauss(d.x/68.)*ramp(550.,114.,p.y);
    col+=plate*(1.-mask.a)*.11*spot(d,256.);
    col+=vec3(.061,.056,.045)*overhead*gauss((p.y-174.)/175.);
    col+=vec3(.04,.044,.048)*spot(d,180.);
    col+=dust(p,f)*ramp(50.,37.,f);
    col*=blink;
    col=mix(col,art*1.047,charge);
    float trail=ramp(.018,-.025,s-u)*ramp(.19,.0,u-s)*on*ramp(42.5,41.7,f);
    col+=cyan*(.22*gauss(dist/15.)+.47*pathArea)*trail*windowB;
    col+=bolt(p,f,u);
    float spark=ramp(42.,43.,f);
    // A moving pulse crosses the faceted crystal before the traces light up.
    float lock=ramp(-24.,42.,(f-45.)*41.-r);
    float lead=gauss((r-(f-46.)*44.)/33.)*ramp(42.,43.,f);
    float traces=ramp(-115.,25.,(f-52.4)*56.-r);
    float circuitry=ramp(-46.,24.,(f-50.7)*67.-r)*ramp(.145,.39,dot(plate,vec3(.24,.65,.11)));
    float lit=max(traces,max(lock*mask.a,circuitry));
    lit=max(lit,ramp(54.,63.,f)*mask.a);
    vec3 darkPlate=mix(art,plate,type.g);
    col=mix(col,darkPlate,lit);
    col+=cyan*lead*.46*mask.g;
    col+=art*(.40*mask.g+.14*mask.a+.09*mask.b)*ramp(45.,49.,f)*ramp(70.,49.,f);
    col+=cyan*.43*darkPlate*gauss((r-240.-(f-53.)*57.)/49.)*ramp(51.,53.,f);
    col+=art*pathArea*.19*ramp(44.,52.,f)*ramp(70.,59.,f);
    float release=exp(-max(f-44.,0.)*.234);
    col+=spark*release*(.256*cyan*spot(d,269.)+1.5*ice*spot(d,36.)+
        .42*ice*gauss(d.y/1.3)*gauss(d.x/205.)+.49*ice*gauss(d.x/1.35)*gauss(d.y/150.));
    if(f>64.)col=mix(col,darkPlate,ramp(64.,72.,f));
    if(f>68.&&p.y>601.&&p.y<719.){
        bool caption=p.y>676.;
        float age=f-69.95-letter(p)*.965;
        float show=caption?ramp(79.,85.9,f):ramp(-.52,.5,age);
        float rim=caption?0.:exp(-.287*max(age,0.));
        vec3 text=mix(plate,art,show);
        text+=ice*rim*show*(.31*type.x+.085*type.y);
        col=mix(col,text,type.g);
        col+=ice*.39*gauss((p.x+(p.y-635.)*.37-(279.+(f-86.)*180.))/94.)*type.x*show;
    }
    return col;
}
)GLSL",BroadwayLayers,5};
} // namespace arcadia_intro
