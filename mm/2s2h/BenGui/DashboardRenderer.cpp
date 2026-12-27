// Android lower display. This translation unit owns the dashboard's GL state;
// game graphics headers and GLES headers intentionally stay separate.
#ifdef __ANDROID__
#include "DashboardRenderer.h"
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <android/native_window_jni.h>
#include <sys/system_properties.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <memory>
#include <mutex>
#include <thread>

namespace DashboardRenderer {
namespace {
constexpr int OutHeight=288*Scale;
using Window=std::shared_ptr<ANativeWindow>;
std::mutex displayMutex;
Window output;
std::array<float,16> layout{};
std::array<uint8_t,96*48> labelPixels{};
int generation=0, latest=0, shownPage=-1, session=-1;
bool forceReadback=false;

struct Capture {
    Frame frame{};
    GLsync produced=nullptr, consumed=nullptr;
    std::array<GLuint,Frame::Count> snapshots{};
    std::array<uint16_t,240*Scale*160*Scale> paper{};
    bool occupied=false;
};

// First pass finds the alpha range in each row. The vertex shader below
// reduces those rows to a fitted rectangle with no CPU bounds readback.
constexpr char quad[]=R"(#version 300 es
out highp vec2 uv;
void main(){
    uv=vec2(gl_VertexID&1,gl_VertexID>>1);
    gl_Position=vec4(uv*2.-1.,0.,1.);
})";
constexpr char scan[]=R"(#version 300 es
precision highp float;
uniform highp sampler2D layer;
out vec4 result;
void main(){
    int row=int(gl_FragCoord.x);
    int lo=640,hi=0;
    for(int x=0;x<640;x++){
        if(texelFetch(layer,ivec2(x,row),0).a>8./255.) {
            lo=min(lo,x); hi=x+1;
        }
    }
    result=vec4(lo&255,lo>>8,hi&255,hi>>8)/255.;
})";
constexpr char vertex[]=R"(#version 300 es
precision highp float;
uniform highp sampler2D bounds;
uniform vec4 src,dst;
uniform int fit;
uniform float flip;
out highp vec2 uv;
void main(){
    vec2 p=vec2(gl_VertexID&1,gl_VertexID>>1);
    vec4 a=src, b=dst;
    if(fit!=0){
        vec2 low=vec2(640.,480.), high=vec2(0.);
        for(int y=0;y<480;y++){
            ivec4 v=ivec4(texelFetch(bounds,ivec2(y,0),0)*255.+.5);
            if(v.z+256*v.w==0) continue;
            low=min(low,vec2(v.x+256*v.y,y));
            high=max(high,vec2(v.z+256*v.w,y+1));
        }
        if(high.x<=low.x){gl_Position=vec4(2.,2.,0.,1.);uv=vec2(0.);return;}
        vec2 span=high-low;
        vec2 room=b.zw-b.xy;
        // Portrait zoom comes from the form's camera, never from the silhouette.
        const float portraitScale=.34;
        vec2 size=span*(fit==3 ? portraitScale : min(room.x/span.x,room.y/span.y));
        vec2 origin=b.xy+(room-size)*.5;
        if(fit==2 || fit==3)origin.y=b.w-size.y;
        if(fit==3)origin.x=(b.x+b.z)*.5+(low.x-320.)*portraitScale;
        if(fit==4){
            // Match the map's bottom-aligned fit, and sit just above its top edge.
            float mapTop=b.w-size.y, mid=(b.x+b.z)*.5;
            b=vec4(mid-12.,mapTop-14.,mid+12.,mapTop-2.);
            a=vec4(0.,0.,320.,240.);
        } else {
        b=vec4(origin,origin+size);
        a=vec4(low,high)*.5;
        }
    }
    uv=mix(a.xy,a.zw,p)/vec2(320.,240.);
    vec2 pos=mix(b.xy,b.zw,p)/vec2(160.,144.)-1.;
    gl_Position=vec4(pos.x,pos.y*flip,0.,1.);
})";
constexpr char fragment[]=R"(#version 300 es
precision highp float;
in highp vec2 uv;
uniform highp sampler2D layer;
uniform highp sampler2D paper;
uniform highp sampler2D label;
uniform int mode;
out vec4 result;
void main(){
    if(mode==5){float a=texture(label,uv).r;result=vec4(vec3(1.,.898,.659)*a,a);return;}
    vec4 c=texture(layer,uv);
    vec3 clear=texelFetch(layer,ivec2(0),0).rgb;
    bool empty=all(equal(floor(c.rgb*31.+.5),floor(clear*31.+.5)));
    if(mode==1 && empty) c=texture(paper,(uv*vec2(320.,240.)-vec2(70.,80.))/vec2(240.,160.));
    if(mode==2 && empty) discard;
    if(mode==3) c.rgb=clear;
    result=vec4(c.rgb,mode==4?c.a:1.);
})";

GLuint Program(const char* vs,const char* fs) {
    GLuint program=glCreateProgram();
    for (auto type:{GL_VERTEX_SHADER,GL_FRAGMENT_SHADER}) {
        GLuint shader=glCreateShader(type);
        const char* code=type==GL_VERTEX_SHADER?vs:fs;
        glShaderSource(shader,1,&code,nullptr);
        glCompileShader(shader);
        GLint ok=0;
        glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
        if (!ok) {
            char log[512]={};
            glGetShaderInfoLog(shader,sizeof(log),nullptr,log);
            __android_log_print(ANDROID_LOG_ERROR,"2ShipDisplay","Shader: %s",log);
            glDeleteShader(shader);
            glDeleteProgram(program);
            return 0;
        }
        glAttachShader(program,shader);
        glDeleteShader(shader);
    }
    glLinkProgram(program);
    GLint linked=0;
    glGetProgramiv(program,GL_LINK_STATUS,&linked);
    if (!linked) { glDeleteProgram(program); return 0; }
    return program;
}
GLuint Texture(int width,int height) {
    GLuint id;
    glGenTextures(1,&id);
    glBindTexture(GL_TEXTURE_2D,id);
    glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,width,height);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    return id;
}

struct Compositor {
    GLuint scanProgram=0, program=0, rows=0, rowFbo=0;
    bool measuredPortrait=false;

    bool init() {
        program=Program(vertex,fragment);
        scanProgram=Program(quad,scan);
        if (!program || !scanProgram) return false;
        rows=Texture(LayerHeight,1);
        glGenFramebuffers(1,&rowFbo);
        glBindFramebuffer(GL_FRAMEBUFFER,rowFbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,rows,0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE) return false;

        glUseProgram(program);
        glUniform1i(glGetUniformLocation(program,"layer"),0);
        glUniform1i(glGetUniformLocation(program,"bounds"),1);
        glUniform1i(glGetUniformLocation(program,"paper"),2);
        glUniform1i(glGetUniformLocation(program,"label"),3);
        GLuint labelTex=0;
        glGenTextures(1,&labelTex);
        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D,labelTex);
        {
            std::lock_guard guard(displayMutex);
            glTexImage2D(GL_TEXTURE_2D,0,GL_R8,96,48,0,GL_RED,GL_UNSIGNED_BYTE,labelPixels.data());
        }
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glActiveTexture(GL_TEXTURE0);
        glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
        glDisable(GL_DITHER);
        return true;
    }
    void draw(const Frame& f, const std::array<float,16>& rects,bool direct) {
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D,f.paperTexture);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D,rows);
        glActiveTexture(GL_TEXTURE0);
        glBindFramebuffer(GL_FRAMEBUFFER,0);
        glClearColor(.04f,.05f,.07f,1);
        glClear(GL_COLOR_BUFFER_BIT);
        using Rect=std::array<float,4>;
        auto drawRect=[&](int slot, Rect src,Rect dst,int mode=0,int fit=0) {
            if (!f.textures[slot]) return;
            glBindTexture(GL_TEXTURE_2D,f.textures[slot]);
            if (fit && fit!=4) {
                glBindFramebuffer(GL_FRAMEBUFFER,rowFbo);
                glViewport(0,0,LayerHeight,1);
                glUseProgram(scanProgram);
                glDrawArrays(GL_TRIANGLE_STRIP,0,4);
                // Explicit on-device diagnostic only; normal gameplay never reads back bounds.
                char trace[PROP_VALUE_MAX]{};
                if(slot==Frame::Doll && __system_property_get("log.tag.2ShipSoles",trace) && trace[0]=='D') {
                    if(!measuredPortrait) {
                        std::array<uint8_t,LayerHeight*4> limits{};
                        glReadPixels(0,0,LayerHeight,1,GL_RGBA,GL_UNSIGNED_BYTE,limits.data());
                        int first=LayerHeight,last=-1;
                        for(int y=0;y<LayerHeight;++y) if(limits[y*4+2] || limits[y*4+3]) {
                            first=std::min(first,y); last=y;
                        }
                        __android_log_print(ANDROID_LOG_DEBUG,"2ShipSoles","Portrait occupies rows %d..%d of %d",first,last,LayerHeight);
                        measuredPortrait=true;
                    }
                } else if(slot==Frame::Doll) measuredPortrait=false;
                glBindFramebuffer(GL_FRAMEBUFFER,0);
                glEnable(GL_BLEND);
            }
            if(fit==4) glEnable(GL_BLEND); // reuse the preceding map draw's bounds
            glViewport(0,0,Width,OutHeight);
            glUseProgram(program);
            glUniform4fv(glGetUniformLocation(program,"src"),1,src.data());
            glUniform4fv(glGetUniformLocation(program,"dst"),1,dst.data());
            glUniform1i(glGetUniformLocation(program,"mode"),mode);
            glUniform1i(glGetUniformLocation(program,"fit"),fit);
            glUniform1f(glGetUniformLocation(program,"flip"),direct?-1.f:1.f);
            glDrawArrays(GL_TRIANGLE_STRIP,0,4);
            glDisable(GL_BLEND);
        };
        if (f.page==4) {
            drawRect(Frame::Book,{19,11,301,169.5f},{6,9,294,171});
            return;
        }
        auto rect=[&](int i){return Rect{rects[i],rects[i+1],rects[i+2],rects[i+3]};};
        drawRect(Frame::Hud,{0,0,1,1},{0,0,320,288},3);
        drawRect(Frame::Hud,{0,16,150,37},{12,0,162,21});
        drawRect(Frame::Hud,{0,37,150,54},{12,21,162,33});
        drawRect(Frame::Hud,rect(0),rect(4));
        if (rects[11]>rects[9]) drawRect(Frame::Hud,rect(8),rect(12));
        drawRect(Frame::Hud,{70,80,310,240},{32,91.33333f,288,262},1);
        drawRect(Frame::Hud,{25,205,43,223},{253,75.33333f,267.4f,89.73333f});
        // Align the visible map edge with the mannequin, even for a short, wide map.
        // Keep the narrower dungeon map clear of the floor selector.
        constexpr float mapBaseline=234.f;
        Rect mapRect=f.dungeon?Rect{144,140,268,246}:Rect{178,123,268,mapBaseline};
        drawRect(Frame::Map,{},mapRect,4,f.dungeon?1:2);
        if (!f.dungeon) {
            drawRect(Frame::Map,{},mapRect,5,4);
            drawRect(Frame::Doll,{},{109,126,169,mapBaseline},4,3);
        }
        drawRect(Frame::Clock,{},{91.5f,53.33333f,228.5f,91.33333f},4,2);
    }
};


// The secondary context owns all composition and presentation work. A snapshot
// slot is recycled only after the consumer fence signals; the game never waits.
struct Pipeline {
    EGLDisplay display;
    EGLContext parent;
    Window window;
    int version;
    bool readback;
    std::thread worker;
    std::mutex mutex;
    std::condition_variable wake;
    Capture slots[2];
    Capture* queued=nullptr;
    bool stopping=false;
    std::atomic<bool> active{false}, failed{false};
    GLuint sourceFbo=0, destFbo=0, paperTex=0;
    int uploaded=-1;
    Pipeline(EGLDisplay d,EGLContext p,Window w,int v,bool cpu) :
        display(d),parent(p),window(std::move(w)),version(v),readback(cpu) {
        worker=std::thread([this]{ run(); });
    }
    ~Pipeline() {
        {
            std::lock_guard guard(mutex);
            stopping=true;
        }
        wake.notify_one();
        worker.join();
        if (!parent || eglGetCurrentContext()!=parent) return;
        for (auto& s:slots) {
            if (s.consumed) glDeleteSync(s.consumed);
            if (s.produced) glDeleteSync(s.produced);
            glDeleteTextures(Frame::Count,s.snapshots.data());
        }
        glDeleteTextures(1,&paperTex);
        glDeleteFramebuffers(1,&sourceFbo);
        glDeleteFramebuffers(1,&destFbo);
    }
    bool submit(const Frame& f) {
        if (!active) return false;
        Capture* next=nullptr;
        {
            std::unique_lock guard(mutex,std::try_to_lock);
            if (!guard || queued) return false;
            for (auto& slot:slots) {
                if (slot.occupied) continue;
                if (!parent) { next=&slot; break; }
                if (slot.consumed) {
                    auto status=glClientWaitSync(slot.consumed,0,0);
                    if (status!=GL_ALREADY_SIGNALED && status!=GL_CONDITION_SATISFIED) continue;
                    glDeleteSync(slot.consumed);
                    slot.consumed=nullptr;
                }
                next=&slot;
                break;
            }
        }
        if (!next) return false;
        next->frame=f;
        if (f.staging) {
            if (f.paper && uploaded!=f.paperKey) {
                std::copy_n(f.paper,next->paper.size(),next->paper.data());
                uploaded=f.paperKey;
                next->frame.paper=next->paper.data();
            } else next->frame.paper=nullptr;
            return enqueue(next);
        }
        GLint oldRead,oldDraw,oldTexture;
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&oldRead);
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&oldDraw);
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&oldTexture);
        bool scissor=glIsEnabled(GL_SCISSOR_TEST);
        if (scissor) glDisable(GL_SCISSOR_TEST);
        if (!sourceFbo) {
            glGenFramebuffers(1,&sourceFbo);
            glGenFramebuffers(1,&destFbo);
        }
        glBindFramebuffer(GL_READ_FRAMEBUFFER,sourceFbo);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,destFbo);
        for (int i=0;i<Frame::Count;i++) {
            if (!f.textures[i]) continue;
            const bool detail=i==Frame::Hud || i==Frame::Book;
            const int w=detail?Width:LayerWidth, h=detail?Height:LayerHeight;
            if (!next->snapshots[i]) next->snapshots[i]=Texture(w,h);
            glFramebufferTexture2D(GL_READ_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,f.textures[i],0);
            glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,next->snapshots[i],0);
            glBlitFramebuffer(0,0,w,h,0,0,w,h,GL_COLOR_BUFFER_BIT,GL_NEAREST);
            next->frame.textures[i]=next->snapshots[i];
        }
        glBindFramebuffer(GL_READ_FRAMEBUFFER,oldRead);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,oldDraw);
        glBindTexture(GL_TEXTURE_2D,oldTexture);
        if (scissor) glEnable(GL_SCISSOR_TEST);
        // Copy the cached paper only on a page or texture-pack change.
        if (f.paper && uploaded!=f.paperKey) {
            if (!paperTex) glGenTextures(1,&paperTex);
            glBindTexture(GL_TEXTURE_2D,paperTex);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGB5_A1,240*Scale,160*Scale,0,GL_RGBA,GL_UNSIGNED_SHORT_5_5_5_1,f.paper);
            glBindTexture(GL_TEXTURE_2D,oldTexture);
            uploaded=f.paperKey;
        }
        next->frame.paper=nullptr;
        next->frame.paperTexture=paperTex;
        next->produced=glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE,0);
        glFlush();
        if (!next->produced) return false;
        return enqueue(next);
    }
    bool enqueue(Capture* next) {
        {
            std::lock_guard guard(mutex);
            next->occupied=true;
            queued=next;
        }
        wake.notify_one();
        return true;
    }

    void publish(const Frame& f) {
        std::lock_guard guard(displayMutex);
        if (generation!=version) return;
        session=f.session;
        shownPage=f.page;
        latest=latest==INT32_MAX?1:latest+1;
    }

    // EGL window creation can be rejected on some external displays. In that
    // case keep the same shader pipeline, but present the previous completed PBO.
    struct Pack { GLuint id=0; GLsync fence=nullptr; int page=-1, session=-1; };
    Pack packs[2]{};
    int writeSlot=0;
    void transfer(const Frame& f) {
        constexpr int bytes=Width*OutHeight*4;
        Pack& out=packs[writeSlot];
        Pack& prev=packs[1-writeSlot];
        if (prev.fence) {
            GLenum status=glClientWaitSync(prev.fence,0,0);
            if (status==GL_TIMEOUT_EXPIRED) return;
            glDeleteSync(prev.fence);
            prev.fence=nullptr;
            if (status!=GL_WAIT_FAILED && prev.session==f.session && prev.page==f.page) {
                glBindBuffer(GL_PIXEL_PACK_BUFFER,prev.id);
                auto data=static_cast<const uint8_t*>(glMapBufferRange(GL_PIXEL_PACK_BUFFER,0,bytes,GL_MAP_READ_BIT));
                if (data) {
                    ANativeWindow_Buffer dst{};
                    if (ANativeWindow_lock(window.get(),&dst,nullptr)==0) {
                        bool fits=dst.width==Width && dst.height==OutHeight && dst.format==WINDOW_FORMAT_RGBA_8888;
                        if (fits) for (int y=0;y<OutHeight;++y)
                            memcpy(static_cast<uint8_t*>(dst.bits)+y*dst.stride*4,data+y*Width*4,Width*4);
                        int result=ANativeWindow_unlockAndPost(window.get());
                        if (fits && !result) publish(f);
                    }
                    glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
                }
            }
        }
        if (!out.id) {
            glGenBuffers(1,&out.id);
            glBindBuffer(GL_PIXEL_PACK_BUFFER,out.id);
            glBufferData(GL_PIXEL_PACK_BUFFER,bytes,nullptr,GL_STREAM_READ);
        } else glBindBuffer(GL_PIXEL_PACK_BUFFER,out.id);
        glReadPixels(0,0,Width,OutHeight,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
        glBindBuffer(GL_PIXEL_PACK_BUFFER,0);
        out.fence=glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE,0);
        out.page=f.page;
        out.session=f.session;
        glFlush();
        writeSlot=1-writeSlot;
    }
    void run() {
        EGLConfig cfg=nullptr;
        EGLint count=0;
        const EGLint attr[]={EGL_SURFACE_TYPE,EGL_WINDOW_BIT|EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES3_BIT,
                             EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_NONE};
        if (!parent && !eglInitialize(display,nullptr,nullptr)) { failed=true; return; }
        if (!eglChooseConfig(display,attr,&cfg,1,&count) || !count) { failed=true; return; }
        const EGLint contextAttrs[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
        EGLContext context=eglCreateContext(display,cfg,parent,contextAttrs);
        if (!context) { failed=true; return; }
        EGLSurface target=readback?EGL_NO_SURFACE:eglCreateWindowSurface(display,cfg,window.get(),nullptr);
        if (!target) {
            readback=true;
            const EGLint dims[]={EGL_WIDTH,Width,EGL_HEIGHT,OutHeight,EGL_NONE};
            target=eglCreatePbufferSurface(display,cfg,dims);
            ANativeWindow_setBuffersGeometry(window.get(),Width,OutHeight,WINDOW_FORMAT_RGBA_8888);
        }
        Compositor compositor;
        if (target && eglMakeCurrent(display,target,target,context) && compositor.init()) {
            eglSwapInterval(display,0);
            __android_log_print(ANDROID_LOG_INFO,"2ShipDisplay","4x HUD, 2x layers, %s",readback?"async PBO":"GPU presentation");
            active=true;
            while (true) {
                Capture* job;
                {
                    std::unique_lock guard(mutex);
                    wake.wait(guard,[&]{return stopping || queued;});
                    if (stopping) break;
                    job=queued;
                    queued=nullptr;
                }
                if (parent) {
                    glWaitSync(job->produced,0,GL_TIMEOUT_IGNORED);
                    glDeleteSync(job->produced);
                    job->produced=nullptr;
                } else {
                    auto& f=job->frame;
                    if (!f.staging->wait()) break;
                    glActiveTexture(GL_TEXTURE0);
                    auto pixels=f.staging->pixels;
                    for (int i=0;i<Frame::Count;++i) {
                        if (!f.textures[i]) continue;
                        bool detail=i==Frame::Hud || i==Frame::Book;
                        int w=detail?Width:LayerWidth, h=detail?Height:LayerHeight;
                        if (!job->snapshots[i]) job->snapshots[i]=Texture(w,h);
                        glBindTexture(GL_TEXTURE_2D,job->snapshots[i]);
                        if (f.staging->bgra) {
                            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_SWIZZLE_R,GL_BLUE);
                            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_SWIZZLE_B,GL_RED);
                        }
                        glTexSubImage2D(GL_TEXTURE_2D,0,0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
                        pixels+=w*h*4;
                        f.textures[i]=job->snapshots[i];
                    }
                    if (f.paper) {
                        if (!paperTex) glGenTextures(1,&paperTex);
                        glBindTexture(GL_TEXTURE_2D,paperTex);
                        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
                        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
                        glTexImage2D(GL_TEXTURE_2D,0,GL_RGB5_A1,240*Scale,160*Scale,0,GL_RGBA,GL_UNSIGNED_SHORT_5_5_5_1,f.paper);
                    }
                    f.paperTexture=paperTex;
                    f.staging.reset();
                }
                std::array<float,16> positions;
                {
                    std::lock_guard guard(displayMutex);
                    positions=layout;
                }
                compositor.draw(job->frame,positions,!readback);
                auto done=parent?glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE,0):nullptr;
                glFlush();
                if (parent && !done) break;
                {
                    std::lock_guard guard(mutex);
                    job->consumed=done;
                    job->occupied=false;
                }
                if (readback) transfer(job->frame);
                else if (eglSwapBuffers(display,target)) publish(job->frame);
                else break;
            }
        }
        active=false;
        failed=true;
        for (auto& pack:packs) {
            if (pack.fence) glDeleteSync(pack.fence);
            glDeleteBuffers(1,&pack.id);
        }
        eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
        if (target) eglDestroySurface(display,target);
        eglDestroyContext(display,context);
        eglReleaseThread();
    }
};
std::unique_ptr<Pipeline> pipeline;
} // namespace

void Reset() {
    pipeline.reset();
}
bool Submit(const Frame& f) {
    EGLContext current=eglGetCurrentContext();
    if (!current && !f.staging) return false;
    int serial;
    Window window;
    bool fallback;
    {
        std::lock_guard guard(displayMutex);
        window=output;
        serial=generation;
        fallback=forceReadback;
    }
    if (!window) return false;
    if (pipeline && (pipeline->version!=serial || pipeline->parent!=current)) Reset();
    if (pipeline && pipeline->failed) {
        if (pipeline->readback) return false;
        Reset();
        fallback=true;
    }
    if (!pipeline) pipeline=std::make_unique<Pipeline>(current?eglGetCurrentDisplay():eglGetDisplay(EGL_DEFAULT_DISPLAY),current,window,serial,fallback);
    return pipeline->submit(f);
}
int Latest(int& page,int& activeSession) {
    std::lock_guard guard(displayMutex);
    page=shownPage;
    activeSession=session;
    return latest;
}

extern "C" JNIEXPORT void JNICALL Java_com_twoshipfork_mm_DualScreen_output(JNIEnv* env,jclass,jobject target,
                                                                         jboolean fallback) {
    Window window;
    if (target) window=Window(ANativeWindow_fromSurface(env,target),ANativeWindow_release);
    std::lock_guard guard(displayMutex);
    output=std::move(window);
    forceReadback=fallback;
    ++generation;
    latest=0;
}
extern "C" JNIEXPORT void JNICALL Java_com_twoshipfork_mm_DualScreen_geometry(JNIEnv* env,jclass,jfloatArray data) {
    if (env->GetArrayLength(data)!=layout.size()) return;
    std::lock_guard guard(displayMutex);
    env->GetFloatArrayRegion(data,0,layout.size(),layout.data());
}
extern "C" JNIEXPORT void JNICALL Java_com_twoshipfork_mm_DualScreen_mapLabel(JNIEnv* env,jclass,jbyteArray data) {
    if (env->GetArrayLength(data)!=labelPixels.size()) return;
    std::lock_guard guard(displayMutex);
    env->GetByteArrayRegion(data,0,labelPixels.size(),reinterpret_cast<jbyte*>(labelPixels.data()));
}
} // namespace DashboardRenderer
#endif
