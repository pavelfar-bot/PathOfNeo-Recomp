#include "app/app.h"
#include "app/panel.h"
#include "game_names.h"
#include "core/input.h"
#include <atomic>
#define NOMINMAX
#include <windows.h>

#include "core/log.h"
#include "pon_controls.h"
#include "launcher.inl"

namespace {
std::mutex inputLock;
pon::Controls controls;
bool focused=false;
bool clipped=false;
POINT previousMouse{};
bool havePosition=false;
uint64_t rawUntil=0;
void releaseMouse() {
    havePosition=false;
    if(clipped) ClipCursor(nullptr);
    clipped=false;
}
void SetupMouse(void* ptr) {
    HWND h=static_cast<HWND>(ptr);
    RAWINPUTDEVICE mouse{1,2,0,h};
    if(!RegisterRawInputDevices(&mouse,1,sizeof(mouse)))
        LOGE("Mouse registration failed: %lu",GetLastError());
    std::lock_guard lock(inputLock);
    focused=GetForegroundWindow()==h;
}
bool Message(void* ptr,uint32_t msg,uintptr_t wp,intptr_t lp,intptr_t* result) {
    auto hwnd=static_cast<HWND>(ptr);
    const bool panel=app::panel::Message(ptr,msg,wp,lp,result);
    std::lock_guard lock(inputLock);
    if(msg==WM_SETFOCUS) focused=true;
    if(msg==WM_KILLFOCUS || msg==WM_DESTROY || (msg==WM_ACTIVATEAPP&&!wp)) focused=false;
    if(panel || !focused || msg==WM_CANCELMODE || msg==WM_ENTERSIZEMOVE) {
        releaseMouse();
        controls.clear();
        return panel;
    }
    if(app::panel::IsOpen()) {
        releaseMouse();
        return false;
    }
    if(msg==WM_SIZE || msg==WM_MOVE) releaseMouse();
    if(msg==WM_SETCURSOR && LOWORD(lp)==HTCLIENT) {
        SetCursor(nullptr);*result=TRUE;return true;
    }
    auto now=GetTickCount64();
    // Absolute pointers may deliver only client coordinates. Prefer raw deltas
    // whenever available, but keep the baseline current for device changes.
    if(msg==WM_MOUSEMOVE) {
        POINT pos{short(LOWORD(lp)),short(HIWORD(lp))};
        if(havePosition && now>=rawUntil && GetForegroundWindow()==hwnd)
            controls.move(pos.x-previousMouse.x,pos.y-previousMouse.y);
        previousMouse=pos;
        havePosition=true;
    }
    if(msg==WM_INPUT && GET_RAWINPUT_CODE_WPARAM(wp)==RIM_INPUT) {
        RAWINPUT raw{};
        UINT bytes=sizeof(raw);
        if(GetRawInputData(reinterpret_cast<HRAWINPUT>(lp),RID_INPUT,&raw,&bytes,sizeof(RAWINPUTHEADER))==UINT(-1)
           || raw.header.dwType!=RIM_TYPEMOUSE) return false;
        auto& m=raw.data.mouse;
        if(!(m.usFlags&MOUSE_MOVE_ABSOLUTE) && (m.lLastX||m.lLastY)) {
            rawUntil=now+100;
            controls.move(m.lLastX,m.lLastY);
            if(!clipped && GetForegroundWindow()==hwnd && !IsIconic(hwnd)) {
                RECT r{};
                GetClientRect(hwnd,&r);
                MapWindowPoints(hwnd,nullptr,reinterpret_cast<POINT*>(&r),2);
                POINT pos{};
                if(GetCursorPos(&pos) && PtInRect(&r,pos)) clipped=ClipCursor(&r)!=0;
            }
        }
        // DefWindowProc frees the foreground raw-input packet.
        return false;
    }
    if(msg==WM_KEYDOWN || msg==WM_KEYUP || msg==WM_SYSKEYUP) {
        if(msg==WM_KEYDOWN && (lp&(1LL<<30)))return false;
        unsigned k=unsigned(wp);
        if(k==VK_RETURN && (lp&(1LL<<24))) k=pon::Controls::padEnter;
        if((k>='0'&&k<='9')||(k>='A'&&k<='Z')||(k>=VK_NUMPAD0&&k<=VK_DIVIDE)||
            k==VK_SPACE||k==VK_SHIFT||k==VK_CONTROL||k==VK_ESCAPE||k==VK_RETURN||
            k==VK_TAB||k==VK_BACK||k==pon::Controls::padEnter||(k>=VK_LEFT&&k<=VK_DOWN))
            if(auto action=pon::translate(k)) controls.key(action,msg==WM_KEYDOWN,now);
    }
    if(msg==WM_LBUTTONDOWN||msg==WM_LBUTTONUP)controls.key(VK_LBUTTON,msg==WM_LBUTTONDOWN,now);
    if(msg==WM_RBUTTONDOWN||msg==WM_RBUTTONUP)controls.key(VK_RBUTTON,msg==WM_RBUTTONDOWN,now);
    if(msg==WM_MBUTTONDOWN||msg==WM_MBUTTONUP)controls.key(VK_MBUTTON,msg==WM_MBUTTONDOWN,now);
    if(msg==WM_MOUSEWHEEL)controls.wheel(GET_WHEEL_DELTA_WPARAM(wp)>0?1:-1);
    return false;
}
void KeyboardPad(int port,input::Pad& p) {
    if(port==0) {
        std::lock_guard lock(inputLock);
        controls.poll(p,GetTickCount64(),focused&&!app::panel::IsOpen());
        static bool lastPad=false;
        if(lastPad!=pon::controller.load()) {
            lastPad=pon::controller.load();
            LOGI("Path of Neo: %s prompts",lastPad?"gamepad":"keyboard and mouse");
        }
    }
    app::panel::Pad(port,p);
}
}

// what the runtime asks of the game; strings must be set, hooks may stay null
// GAME_TITLE, GAME_EXE and GAME_XBE come from config/game.toml, L"" makes them wide
const app::GameInfo app::kGame = {
    .title = L"" GAME_TITLE " - XBE Recomp",        // window and splash
    .short_title = L"" GAME_TITLE " - XBE Recomp",  // message boxes
    .name = L"" GAME_EXE,                 // window classes, crash dumps, handover event
    .log = GAME_EXE,                      // log file prefix
    .settings = "settings.toml",          // settings file beside the exe
    .splash = L"splash",                  // optional splash.png or splash.bmp beside the exe
    .missing = L"Put the game in the assets folder: its disc image (.iso), or " GAME_XBE " with its folders beside it.",
    .images = {{GAME_XBE, GAME_EXE}},     // each recompiled xbe and its exe, for title launches
    .options = launcher::options(),
    .load = nullptr,                      // reads more from the settings file's toml::table
    .save = nullptr,                      // writes more into it
    .init = launcher::apply,
    .loaded = nullptr,                    // image in memory, before its entry point runs
    .window = SetupMouse,
    .message = Message,
    .ui = app::panel::Draw,               // ImGui drawing each frame, the settings panel on F10
    .pad = KeyboardPad,
    .rumble = nullptr,                    // changes a rumble before it is set
    .title_frame_rate = true,             // no faster than the game asks for, drop it once its speed is proven above
    .launcher = launcher::show,
};
