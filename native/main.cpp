#include "app.h"
#include "commands.h"
#ifdef MEDITATIONS_CHECK
#include "markup.h"
#include "meaning.h"
#endif
#include "imgui_impl_win32.h"
#include "imgui_impl_opengl2.h"
#include "imgui_internal.h"
#include <gl/GL.h>
#include <objbase.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <stdexcept>
#include <fstream>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND,UINT,WPARAM,LPARAM);
namespace wiki {
namespace ui=ImGui;
using Microsoft::WRL::ComPtr;

static bool closeRequested=false, losingFocus=false;
static bool appearanceChanged=false;
#ifdef MEDITATIONS_CHECK
static std::optional<bool> testWindowsDark;
#endif
static bool windowsAppDark() {
#ifdef MEDITATIONS_CHECK
    if(testWindowsDark) return *testWindowsDark;
#endif
    // Windows can have separate light/dark choices for apps and the taskbar.
    DWORD light=1, size=sizeof(light);
    const auto result=RegGetValueW(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&light,&size);
    return result==ERROR_SUCCESS && light==0;
}
static App* active=nullptr;
// CF_UNICODETEXT uses CRLF, including when the selection came from a file
// that already had Windows line breaks. Use our HWND as the clipboard owner.
static wstring clipboardLines(string_view text) {
    string normalized;
    normalized.reserve(text.size());
    for(size_t i=0;i<text.size();++i) {
        if(text[i]=='\r') {
            normalized+="\r\n";
            if(i+1<text.size() && text[i+1]=='\n')++i;
        } else {
            if(text[i]=='\n')normalized+='\r';
            normalized+=text[i];
        }
    }
    return wide(normalized);
}
static void copyWindowsText(ImGuiContext*,const char* text) {
    auto value=clipboardLines(text);
    const size_t bytes=(value.size()+1)*sizeof(wchar_t);
    HGLOBAL memory=GlobalAlloc(GMEM_MOVEABLE,bytes);
    active->copyFailed=true;
    if(memory) {
        if(auto data=GlobalLock(memory)) {
            memcpy(data,value.c_str(),bytes);
            GlobalUnlock(memory);
            for(int attempt=0;attempt<4;++attempt) {
                if(OpenClipboard(active->window)) {
                    if(EmptyClipboard() && SetClipboardData(CF_UNICODETEXT,memory))active->copyFailed=false;
                    CloseClipboard();
                    break;
                }
                Sleep(4);
            }
        }
        if(active->copyFailed)GlobalFree(memory);
    }
    if(active->copyFailed)active->message("Couldn’t copy to the clipboard. Try again.");
}
static void require(bool ok,const char* reason) {if(!ok) throw std::runtime_error(reason);}
static string_view resource(int id) {
    auto res=FindResourceW(nullptr,MAKEINTRESOURCEW(id),RT_RCDATA);
    auto handle=LoadResource(nullptr,res);
    auto ptr=LockResource(handle);
    require(ptr!=nullptr,"Missing an embedded resource.");
    return {(const char*)ptr,SizeofResource(nullptr,res)};
}
// WIC only decodes the embedded artwork. All controls, text and imagery
// are drawn into the window's double-buffered OpenGL context.
static GLuint texture(int id) {
    auto image=resource(id);
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> rgba;
    require(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)))
        && SUCCEEDED(factory->CreateStream(&stream))
        && SUCCEEDED(stream->InitializeFromMemory((BYTE*)image.data(),(DWORD)image.size()))
        && SUCCEEDED(factory->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnLoad,&decoder))
        && SUCCEEDED(decoder->GetFrame(0,&frame))
        && SUCCEEDED(factory->CreateFormatConverter(&rgba))
        && SUCCEEDED(rgba->Initialize(frame.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,
            nullptr,0,WICBitmapPaletteTypeCustom)),"Could not decode the artwork.");
    UINT w,h;rgba->GetSize(&w,&h);
    vector<BYTE> pixels(w*h*4);
    require(SUCCEEDED(rgba->CopyPixels(nullptr,w*4,(UINT)pixels.size(),pixels.data())),"Cannot read texture.");
    if(id==103)for(size_t i=0;i<pixels.size();i+=4)pixels[i]=pixels[i+1]=pixels[i+2]=255;
    GLuint tex; glGenTextures(1,&tex);glBindTexture(GL_TEXTURE_2D,tex);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
    require(glGetError()==GL_NO_ERROR,"OpenGL could not upload a texture.");
    return tex;
}

static Fonts loadFonts() {
    wchar_t windows[MAX_PATH];GetWindowsDirectoryW(windows,MAX_PATH);
    auto folder=fs::path(windows)/L"Fonts";
    auto atlas=ui::GetIO().Fonts;
    auto load=[&](const char* name,bool merge=false){
        auto path=folder/name;ImFont* result=nullptr;
        ImFontConfig conf;conf.MergeMode=merge;conf.OversampleH=2;conf.OversampleV=2;conf.RasterizerMultiply=1.10f;
        if(fs::exists(path))result=atlas->AddFontFromFileTTF(utf8(path.wstring()).c_str(),18,&conf);
        if(!result && !merge) result=atlas->AddFontDefault();
        return result;
    };
    Fonts fonts;
    auto face=[&](const char* name) {
        auto font=load(name);
        load("seguiemj.ttf",true);
        return font;
    };
    fonts.sans=face("segoeui.ttf");
    load("seguisym.ttf",true);
    load("msyh.ttc",true);
    fonts.bold=face("seguisb.ttf");fonts.serif=face("georgia.ttf");
    fonts.italic=face("georgiai.ttf");fonts.mono=face("consola.ttf");
    fonts.boldItalic=face("georgiaz.ttf");
    return fonts;
}

static LRESULT CALLBACK events(HWND window,UINT msg,WPARAM w,LPARAM l) {
    if(msg==WM_SETTINGCHANGE || msg==WM_THEMECHANGED || msg==WM_SYSCOLORCHANGE ||
        (msg==WM_ACTIVATEAPP && w)) appearanceChanged=true;
    if(msg==WM_CLOSE) {closeRequested=true;return 0;}
    if(msg==WM_QUERYENDSESSION && active) {
        try {active->flush();active->saveTabs();}catch(...){if(active->pending || active->padDirty || active->cal.dirty)return FALSE;}
        return TRUE;
    }
    if(msg==WM_DPICHANGED) {
        auto r=(RECT*)l;
        SetWindowPos(window,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOACTIVATE|SWP_NOZORDER);
        return 0;
    }
    if(msg==WM_GETMINMAXINFO) {
        auto p=(MINMAXINFO*)l;UINT dpi=GetDpiForWindow(window);
        p->ptMinTrackSize={MulDiv(720,dpi,96),MulDiv(510,dpi,96)};return 0;
    }
    if(msg==WM_KILLFOCUS) {
        losingFocus=true;
        if(active && !active->drag.page.empty())active->drag.cancelled=true;
    }
    // Escape should never roll a whole autosaved note back to its opening text.
    if(msg==WM_KEYDOWN && w==VK_ESCAPE && active && !active->pad.open && !active->cal.open && active->view==View::Edit &&
       !active->menu && active->query.empty() && active->drag.page.empty() &&
       !active->selection.pressed && active->selection.anchor==active->selection.head && !active->articleFind.open)return 0;
    if(ImGui_ImplWin32_WndProcHandler(window,msg,w,l))return 1;
    switch(msg) {
        // The backend already queued these inputs. Suppress the duplicate
        // WM_APPCOMMAND that DefWindowProc would generate for the same press.
        case WM_XBUTTONDOWN: case WM_XBUTTONDBLCLK: case WM_XBUTTONUP: return TRUE;
        case WM_KEYDOWN: case WM_SYSKEYDOWN:
            if(w==VK_BROWSER_BACK || w==VK_BROWSER_FORWARD) return 0;
            break;
        case WM_APPCOMMAND: {
            auto command=GET_APPCOMMAND_LPARAM(l);
            if(active && (command==APPCOMMAND_BROWSER_BACKWARD || command==APPCOMMAND_BROWSER_FORWARD)) {
                auto key=command==APPCOMMAND_BROWSER_BACKWARD?ImGuiKey_AppBack:ImGuiKey_AppForward;
                ui::GetIO().AddKeyEvent(key,true);
                ui::GetIO().AddKeyEvent(key,false);
                return TRUE;
            }
            break;
        }
        case WM_ERASEBKGND: return 1;
        case WM_DESTROY: PostQuitMessage(0);return 0;
        case WM_SYSCOMMAND: if((w&0xfff0)==SC_KEYMENU)return 0;break;
    }
    return DefWindowProcW(window,msg,w,l);
}

struct Window {
    HWND hwnd=nullptr;
    HDC dc=nullptr;
    HGLRC gl=nullptr;
    Window() {
        HINSTANCE exe=GetModuleHandleW(nullptr);
        WNDCLASSEXW c{sizeof(c)};
        c.style=CS_OWNDC|CS_HREDRAW|CS_VREDRAW;c.lpfnWndProc=events;
        c.hInstance=exe;c.hCursor=LoadCursorW(nullptr,IDC_ARROW);c.hIcon=LoadIconW(exe,MAKEINTRESOURCEW(1));
        c.lpszClassName=L"MeditationsNative";
        require(RegisterClassExW(&c)!=0,"Could not register the window.");
        RECT r;SystemParametersInfoW(SPI_GETWORKAREA,0,&r,0);
        int width=std::min<int>(r.right-r.left,MulDiv(1380,GetDpiForSystem(),96));
        int height=std::min<int>(r.bottom-r.top,MulDiv(910,GetDpiForSystem(),96));
#ifdef MEDITATIONS_CHECK
        width=1440;height=942;
#endif
        hwnd=CreateWindowExW(0,c.lpszClassName,L"Meditations",WS_OVERLAPPEDWINDOW,
            (r.left+r.right-width)/2,(r.top+r.bottom-height)/2,width,height,nullptr,nullptr,exe,nullptr);
        require(hwnd!=nullptr,"Could not create the window.");
        dc=GetDC(hwnd);
        PIXELFORMATDESCRIPTOR p={};p.nSize=sizeof(p);p.nVersion=1;
        p.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER;
        p.iPixelType=PFD_TYPE_RGBA;p.cColorBits=32;p.cAlphaBits=8;p.iLayerType=PFD_MAIN_PLANE;
        int format=ChoosePixelFormat(dc,&p);
        require(format && SetPixelFormat(dc,format,&p),"OpenGL pixel format unavailable.");
        gl=wglCreateContext(dc);
        require(gl && wglMakeCurrent(dc,gl),"Unable to start OpenGL.");
        auto swap=(BOOL(WINAPI*)(int))wglGetProcAddress("wglSwapIntervalEXT");
        if(swap)swap(1);
    }
    ~Window(){
        wglMakeCurrent(nullptr,nullptr);if(gl)wglDeleteContext(gl);
        if(dc)ReleaseDC(hwnd,dc);if(hwnd)DestroyWindow(hwnd);
    }
};

#ifdef MEDITATIONS_CHECK
#include "../tests/native_check.inl"
#endif

static void run(int show,const wstring& name) {
    WikiAccess access(name,INFINITE);
    auto folder=home()/L"Data";
    Database db(folder,resource(101));
    Window win;
    IMGUI_CHECKVERSION();ui::CreateContext();
    ui::GetCurrentContext()->ConfigNavWindowingKeyNext=0;
    ui::GetCurrentContext()->ConfigNavWindowingKeyPrev=0;
    auto& io=ui::GetIO();
    io.IniFilename=nullptr;io.LogFilename=nullptr;io.ConfigWindowsMoveFromTitleBarOnly=true;
    // Meditations draws the insertion point and schedules its next blink.
    io.ConfigInputTextCursorBlink=false;
    require(ImGui_ImplWin32_InitForOpenGL(win.hwnd) && ImGui_ImplOpenGL2_Init(),"Could not start the interface.");
    GLuint atlas=texture(103),banner=texture(102);
    App app(win.hwnd,db,folder,loadFonts(),atlas,banner,windowsAppDark());
    active=&app;
    ui::GetPlatformIO().Platform_SetClipboardTextFn=copyWindowsText;
#ifdef MEDITATIONS_CHECK
    NativeCheck check;
#else
    ShowWindow(win.hwnd,show);UpdateWindow(win.hwnd);
#endif
    bool running=true;
    int warm=5;
    double lastActivity=0;
    while(running) {
        MSG m;
        while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)) {
            if(m.message==WM_QUIT){running=false;break;}
            if(m.message!=WM_PAINT && m.message!=WM_SETCURSOR){warm=3;lastActivity=ui::GetTime();}
            TranslateMessage(&m);DispatchMessageW(&m);
        }
        if(!running)break;
        if(appearanceChanged) {
            appearanceChanged=false;
            app.systemChanged(windowsAppDark());
        }
        ImGui_ImplOpenGL2_NewFrame();ImGui_ImplWin32_NewFrame();
        app.scale=GetDpiForWindow(win.hwnd)/96.f;
#ifdef MEDITATIONS_CHECK
        check.input(app);
#endif
        ui::NewFrame();
        ui::PushFont(app.f.sans,17*app.scale);
        const bool hadEdits=app.dirty;
        app.frame();
        ui::PopFont();ui::Render();
        glViewport(0,0,(int)io.DisplaySize.x,(int)io.DisplaySize.y);
        const auto clear=ui::ColorConvertU32ToFloat4(app.c.paper);
        glClearColor(clear.x,clear.y,clear.z,1);glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL2_RenderDrawData(ui::GetDrawData());
#ifdef MEDITATIONS_CHECK
        check.inspect(app);
#endif
        SwapBuffers(win.dc);
        if((losingFocus||closeRequested) && ui::GetCurrentContext()->InputEventsQueue.empty()) {
            losingFocus=false;
            try {app.flush(); if(closeRequested){app.saveTabs();break;}}
            catch(const std::exception& ex) {
                if(closeRequested) {
                    auto msg=wide(string(app.cal.dirty?"Cannot save the calendar. ":app.padDirty?"Cannot save the notepad. ":"Cannot finish writing the page. ")+ex.what()+
                        (app.pending || app.padDirty || app.cal.dirty?"\nYour latest input has not reached disk.":"\nA recovery draft is still on disk.")+
                        "\n\nClose anyway?");
                    if(MessageBoxW(win.hwnd,msg.c_str(),L"Meditations",MB_YESNO|MB_DEFBUTTON2|MB_ICONWARNING)==IDYES)break;
                }
                closeRequested=false;
            }
        }
#ifdef MEDITATIONS_CHECK
        DWORD delay=check.commandsLive?15:0;
#else
        // Sleep between edits. A Windows input message wakes the app immediately.
        // Autosave rebuilds the sidebar after drawing. Repaint even with a steady caret.
        SYSTEMTIME local;
        GetLocalTime(&local);
        auto backupDelay=app.checkDailyBackup(local,GetTickCount64());
        DWORD delay=warm>0 || closeRequested || app.drag.scrolling || (hadEdits && !app.dirty)?1:app.dirty?65:
            ui::GetTime()<std::max(app.toastEnd,lastActivity+.7)?150:INFINITE;
        delay=std::min(delay,backupDelay);
        delay=std::min(delay,app.caretDelay);
        // A stationary pointer may be the last input before the preview is due.
        if(app.linkPreview.item && !app.linkPreview.bounds.w)
            delay=std::min(delay,(DWORD)std::max(1.,std::ceil((app.linkPreview.showAt-ui::GetTime())*1000)));
        if(warm>0)--warm;
#endif
        if(access.waitForInput(delay,app.view!=View::Edit && !app.dirty && !app.pendingRestore)) {
            app.refreshAfterCommand();
            warm=3;
        }
    }
    active=nullptr;
    glDeleteTextures(1,&atlas);glDeleteTextures(1,&banner);
    ImGui_ImplOpenGL2_Shutdown();ImGui_ImplWin32_Shutdown();ui::DestroyContext();
}
} // namespace wiki

int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int show) {
    using namespace wiki;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    auto name=instanceName();
    HANDLE lock=CreateMutexW(nullptr,TRUE,name.c_str());
    if(lock && GetLastError()==ERROR_ALREADY_EXISTS) {
        if(HWND old=FindWindowW(L"MeditationsNative",nullptr)){
            if(IsIconic(old))ShowWindow(old,SW_RESTORE);SetForegroundWindow(old);
        }
        CloseHandle(lock);return 0;
    }
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    int result=0;
    try {run(show,name);}
    catch(const std::exception& ex) {
#ifdef MEDITATIONS_CHECK
        std::ofstream(home()/L"check.log",std::ios::app)<<"FAIL "<<ex.what()<<'\n';
#else
        MessageBoxW(nullptr,wide(ex.what()).c_str(),L"Meditations",MB_OK|MB_ICONERROR);
#endif
        result=1;
    }
    CoUninitialize();if(lock)CloseHandle(lock);
    return result;
}
