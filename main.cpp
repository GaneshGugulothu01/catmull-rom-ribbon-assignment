#define NOMINMAX
#include <windows.h>
#include <gl/GL.h>
#include <gdiplus.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")

using namespace Gdiplus;
struct Vec2 { double x, y; };
struct Sample { Vec2 p, n; double distance; };

static std::vector<Vec2> controlPoints;
static std::vector<Sample> curve;
static GLuint textureId = 0;
static int viewWidth = 1100, viewHeight = 720;
static double ribbonWidth = 0.35;
static ULONG_PTR gdiplusToken = 0;
static bool wireframe = true;
static bool captureOnly = false;
static std::wstring screenshotPath = L"output_screenshot.png";

static Vec2 add(Vec2 a, Vec2 b) { return {a.x+b.x, a.y+b.y}; }
static Vec2 sub(Vec2 a, Vec2 b) { return {a.x-b.x, a.y-b.y}; }
static Vec2 mul(Vec2 a, double s) { return {a.x*s, a.y*s}; }
static double length(Vec2 a) { return std::sqrt(a.x*a.x+a.y*a.y); }

static bool loadPoints(const std::string& path) {
    std::ifstream in(path);
    if (!in) return false;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::replace(line.begin(), line.end(), ',', ' ');
        std::istringstream row(line);
        Vec2 p{};
        if (row >> p.x >> p.y) controlPoints.push_back(p);
    }
    return controlPoints.size() >= 2;
}

static Vec2 catmullRom(Vec2 p0, Vec2 p1, Vec2 p2, Vec2 p3, double t) {
    const double t2=t*t, t3=t2*t;
    return {
        0.5*((2*p1.x)+(-p0.x+p2.x)*t+(2*p0.x-5*p1.x+4*p2.x-p3.x)*t2+(-p0.x+3*p1.x-3*p2.x+p3.x)*t3),
        0.5*((2*p1.y)+(-p0.y+p2.y)*t+(2*p0.y-5*p1.y+4*p2.y-p3.y)*t2+(-p0.y+3*p1.y-3*p2.y+p3.y)*t3)
    };
}

static void buildCurve() {
    constexpr int subdivisions = 28;
    double distance = 0;
    Vec2 previous{};
    for (size_t segment=0; segment+1<controlPoints.size(); ++segment) {
        const Vec2 p1=controlPoints[segment], p2=controlPoints[segment+1];
        const Vec2 p0=segment ? controlPoints[segment-1] : p1;
        const Vec2 p3=(segment+2<controlPoints.size()) ? controlPoints[segment+2] : p2;
        for (int i=0; i<subdivisions; ++i) {
            const double t=static_cast<double>(i)/subdivisions;
            const Vec2 p=catmullRom(p0,p1,p2,p3,t);
            Vec2 tangent=sub(catmullRom(p0,p1,p2,p3,std::min(1.0,t+0.001)),
                             catmullRom(p0,p1,p2,p3,std::max(0.0,t-0.001)));
            const double mag=std::max(length(tangent),1e-9);
            tangent=mul(tangent,1.0/mag);
            if (!curve.empty()) distance += length(sub(p,previous));
            curve.push_back({p,{-tangent.y,tangent.x},distance});
            previous=p;
        }
    }
    Vec2 end=controlPoints.back(), before=controlPoints[controlPoints.size()-2];
    Vec2 tangent=sub(end,before); double mag=std::max(length(tangent),1e-9); tangent=mul(tangent,1.0/mag);
    distance += length(sub(end,previous));
    curve.push_back({end,{-tangent.y,tangent.x},distance});
}

static std::wstring widen(const std::string& s) {
    if (s.empty()) return {};
    int n=MultiByteToWideChar(CP_UTF8,0,s.c_str(),-1,nullptr,0);
    std::wstring out(n, L'\0'); MultiByteToWideChar(CP_UTF8,0,s.c_str(),-1,out.data(),n);
    if (!out.empty()) out.pop_back(); return out;
}

static bool loadTexture(const std::wstring& path) {
    std::unique_ptr<Bitmap> bitmap(Bitmap::FromFile(path.c_str(), FALSE));
    if (!bitmap || bitmap->GetLastStatus()!=Ok) return false;
    const UINT w=bitmap->GetWidth(), h=bitmap->GetHeight();
    if (!w || !h) return false;
    BitmapData data{}; Rect rect(0,0,w,h);
    if (bitmap->LockBits(&rect,ImageLockModeRead,PixelFormat32bppARGB,&data)!=Ok) return false;
    std::vector<unsigned char> rgba(static_cast<size_t>(w)*h*4);
    for (UINT y=0;y<h;++y) {
        const auto* src=reinterpret_cast<const unsigned char*>(static_cast<const unsigned char*>(data.Scan0)+y*data.Stride);
        for (UINT x=0;x<w;++x) {
            const size_t k=(static_cast<size_t>(y)*w+x)*4;
            rgba[k]=src[x*4+2]; rgba[k+1]=src[x*4+1]; rgba[k+2]=src[x*4]; rgba[k+3]=src[x*4+3];
        }
    }
    bitmap->UnlockBits(&data);
    glGenTextures(1,&textureId); glBindTexture(GL_TEXTURE_2D,textureId);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,rgba.data());
    return glGetError()==GL_NO_ERROR;
}

static bool saveScreenshot() {
    std::vector<unsigned char> rgba(static_cast<size_t>(viewWidth)*viewHeight*4);
    glPixelStorei(GL_PACK_ALIGNMENT,1);
    glReadPixels(0,0,viewWidth,viewHeight,GL_RGBA,GL_UNSIGNED_BYTE,rgba.data());
    Bitmap bitmap(viewWidth,viewHeight,PixelFormat32bppARGB);
    for (int y=0;y<viewHeight;++y) {
        BitmapData row{}; Rect r(0,y,viewWidth,1);
        if (bitmap.LockBits(&r,ImageLockModeWrite,PixelFormat32bppARGB,&row)!=Ok) return false;
        auto* dst=static_cast<unsigned char*>(row.Scan0);
        const int sourceY=viewHeight-1-y;
        for (int x=0;x<viewWidth;++x) {
            const size_t k=(static_cast<size_t>(sourceY)*viewWidth+x)*4;
            dst[x*4]=rgba[k+2]; dst[x*4+1]=rgba[k+1]; dst[x*4+2]=rgba[k]; dst[x*4+3]=255;
        }
        bitmap.UnlockBits(&row);
    }
    CLSID encoder{};
    UINT count=0, bytes=0; GetImageEncodersSize(&count,&bytes);
    std::vector<unsigned char> buffer(bytes);
    auto* encoders=reinterpret_cast<ImageCodecInfo*>(buffer.data()); GetImageEncoders(count,bytes,encoders);
    for (UINT i=0;i<count;++i) if (wcscmp(encoders[i].MimeType,L"image/png")==0) { encoder=encoders[i].Clsid; break; }
    return bitmap.Save(screenshotPath.c_str(),&encoder,nullptr)==Ok;
}

static void setProjection() {
    glViewport(0,0,viewWidth,viewHeight);
    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    double minX=controlPoints[0].x,maxX=minX,minY=controlPoints[0].y,maxY=minY;
    for (auto p:controlPoints) { minX=std::min(minX,p.x); maxX=std::max(maxX,p.x); minY=std::min(minY,p.y); maxY=std::max(maxY,p.y); }
    const double pad=std::max(ribbonWidth*1.7,0.35);
    minX-=pad; maxX+=pad; minY-=pad; maxY+=pad;
    const double aspect=static_cast<double>(viewWidth)/std::max(viewHeight,1);
    double spanX=maxX-minX, spanY=maxY-minY;
    if (spanX/spanY<aspect) { const double target=spanY*aspect, extra=(target-spanX)*0.5; minX-=extra; maxX+=extra; }
    else { const double target=spanX/aspect, extra=(target-spanY)*0.5; minY-=extra; maxY+=extra; }
    glOrtho(minX,maxX,minY,maxY,-1,1);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
}

static void render() {
    glClearColor(0.105f,0.12f,0.15f,1.0f); glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    setProjection();
    glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D,textureId); glColor3f(1,1,1);
    glBegin(GL_TRIANGLES);
    for (size_t i=0;i+1<curve.size();++i) {
        auto vertex=[&](const Sample& s, double side, double v) {
            const Vec2 p=add(s.p,mul(s.n,side*ribbonWidth*0.5));
            glTexCoord2d(s.distance*0.16,v); glVertex2d(p.x,p.y);
        };
        const Sample& a=curve[i]; const Sample& b=curve[i+1];
        vertex(a,-1,0); vertex(a,1,1); vertex(b,1,1);
        vertex(a,-1,0); vertex(b,1,1); vertex(b,-1,0);
    }
    glEnd(); glDisable(GL_TEXTURE_2D);
    if (wireframe) {
        glColor3f(0.55f,0.72f,0.96f); glLineWidth(1.0f); glBegin(GL_LINES);
        for (size_t i=0;i+1<curve.size();++i) {
            const Sample& a=curve[i]; const Sample& b=curve[i+1];
            Vec2 al=add(a.p,mul(a.n,-ribbonWidth*0.5)), ar=add(a.p,mul(a.n,ribbonWidth*0.5));
            Vec2 bl=add(b.p,mul(b.n,-ribbonWidth*0.5)), br=add(b.p,mul(b.n,ribbonWidth*0.5));
            glVertex2d(al.x,al.y); glVertex2d(bl.x,bl.y); glVertex2d(ar.x,ar.y); glVertex2d(br.x,br.y);
            glVertex2d(al.x,al.y); glVertex2d(ar.x,ar.y);
        }
        glEnd();
    }
    glPointSize(8); glColor3f(1.0f,0.82f,0.27f); glBegin(GL_POINTS);
    for (auto p:controlPoints) glVertex2d(p.x,p.y);
    glEnd();
    glFlush();
}

static LRESULT CALLBACK windowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch(msg) {
        case WM_SIZE: viewWidth=std::max(1,(int)LOWORD(lp)); viewHeight=std::max(1,(int)HIWORD(lp)); return 0;
        case WM_KEYDOWN:
            if (wp=='W') wireframe=!wireframe;
            if (wp==VK_ESCAPE || wp=='Q') PostQuitMessage(0);
            return 0;
        case WM_CLOSE: PostQuitMessage(0); return 0;
        default: return DefWindowProcW(hwnd,msg,wp,lp);
    }
}

int main(int argc, char** argv) {
    const std::string pointsPath=argc>1?argv[1]:"points.txt";
    const std::string texturePath=argc>2?argv[2]:"sample_texture.png";
    ribbonWidth=argc>3?std::atof(argv[3]):0.35;
    captureOnly=argc>4 && std::string(argv[4])=="--capture-only";
    if (!(ribbonWidth>0)) { std::cerr<<"Width must be a positive number.\n"; return 1; }
    if (!loadPoints(pointsPath)) { std::cerr<<"Could not read at least two points from: "<<pointsPath<<"\n"; return 1; }
    buildCurve();
    GdiplusStartupInput gdiplusInput;
    if (GdiplusStartup(&gdiplusToken,&gdiplusInput,nullptr)!=Ok) return 1;
    HINSTANCE instance=GetModuleHandleW(nullptr);
    WNDCLASSW wc{}; wc.style=CS_OWNDC; wc.lpfnWndProc=windowProc; wc.hInstance=instance;
    wc.hCursor=LoadCursor(nullptr,IDC_ARROW); wc.lpszClassName=L"CatmullRomExtrusionWindow";
    RegisterClassW(&wc);
    HWND hwnd=CreateWindowW(wc.lpszClassName,L"Catmull–Rom Textured Ribbon | W: wireframe, Esc: quit",
        WS_OVERLAPPEDWINDOW|WS_VISIBLE,CW_USEDEFAULT,CW_USEDEFAULT,viewWidth,viewHeight,nullptr,nullptr,instance,nullptr);
    HDC dc=GetDC(hwnd); PIXELFORMATDESCRIPTOR pfd{}; pfd.nSize=sizeof(pfd); pfd.nVersion=1;
    pfd.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER; pfd.iPixelType=PFD_TYPE_RGBA;
    pfd.cColorBits=32; pfd.cDepthBits=24; pfd.iLayerType=PFD_MAIN_PLANE;
    int pf=ChoosePixelFormat(dc,&pfd); SetPixelFormat(dc,pf,&pfd);
    HGLRC context=wglCreateContext(dc); wglMakeCurrent(dc,context);
    if (!loadTexture(widen(texturePath))) { std::cerr<<"Could not load PNG/JPEG texture: "<<texturePath<<"\n"; return 1; }
    ShowWindow(hwnd,SW_SHOW); UpdateWindow(hwnd);
    MSG msg{}; bool captured=false;
    while (msg.message!=WM_QUIT) {
        if (PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
        else {
            render();
            if (!captured) { saveScreenshot(); captured=true; if (captureOnly) PostQuitMessage(0); }
            SwapBuffers(dc);
            Sleep(12);
        }
    }
    if (textureId) glDeleteTextures(1,&textureId);
    wglMakeCurrent(nullptr,nullptr); wglDeleteContext(context); ReleaseDC(hwnd,dc);
    GdiplusShutdown(gdiplusToken);
    std::cout<<"Screenshot saved to "<<"output_screenshot.png"<<"\n";
    return 0;
}
