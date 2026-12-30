#pragma once
#include "core/input.h"
#include <atomic>
#include <algorithm>
#include <cmath>
#include <mutex>
#include <string>
#include <iterator>

namespace pon {
struct Binding {
    const char* name;
    unsigned original;
    const wchar_t *ru,*en;
    uint32_t key=original;
};
inline Binding bindings[]{
    {"key_forward",'W',L"Вперёд",L"Forward"},{"key_back",'S',L"Назад",L"Back"},
    {"key_left",'A',L"Влево",L"Left"},{"key_right",'D',L"Вправо",L"Right"},
    {"key_jump",VK_SPACE,L"Прыжок / принять",L"Jump / accept"},
    {"key_focus",VK_SHIFT,L"Фокус",L"Focus"},{"key_evade",VK_CONTROL,L"Уклонение",L"Evade"},
    {"key_action",VK_TAB,L"Действие",L"Action"},{"key_alt",'E',L"Доп. действие",L"Alt. action"},
    {"key_weapon",'F',L"Оружие",L"Weapon"},
    {"key_strip",'Q',L"Обезоружить",L"Disarm"},{"key_throw",'T',L"Бросок",L"Throw"},
    {"key_status",'V',L"Статус",L"Status"},{"key_up",'C',L"Крестовина вверх",L"D-pad up"},
    {"key_down",'2',L"Крестовина вниз",L"D-pad down"},{"key_prev",'3',L"Предыдущий",L"Previous"},
    {"key_next",'4',L"Следующий",L"Next"},{"key_hit",VK_NUMPAD4,L"Удар / огонь + ЛКМ",L"Attack / fire + LMB"},
    {"key_special",VK_NUMPAD5,L"Спецприём + ПКМ",L"Special + RMB"},
    {"key_cancel",VK_BACK,L"Отмена",L"Cancel"}
};
inline bool allowed(unsigned k) {
    return (k>='0'&&k<='9')||(k>='A'&&k<='Z')||k==VK_SHIFT||k==VK_CONTROL||
        k==VK_SPACE||k==VK_TAB||k==VK_BACK||k==VK_NUMPAD4||k==VK_NUMPAD5;
}
inline unsigned translate(unsigned k) {
    if(!allowed(k))return k;
    for(auto& b:bindings)if(b.key==k)return b.original;
    return 0;
}
inline std::string keyName(unsigned k) {
    switch(k) {
    case VK_SPACE:return "SPACE";case VK_SHIFT:return "SHIFT";case VK_CONTROL:return "CTRL";
    case VK_BACK:return "BACK";case VK_TAB:return "TAB";case VK_NUMPAD4:return "NUM4";
    case VK_NUMPAD5:return "NUM5";default:return std::string(1,char(k));
    }
}
inline std::string bound(unsigned original) {
    for(auto& b:bindings)if(b.original==original)return keyName(b.key);
    return "?";
}
inline std::atomic<bool> controller{false};
inline std::atomic<int> zoom{0};

struct Controls {
    bool held[256]{};
    uint64_t until[256]{};
    bool connected=false, armed=false, strip=false;
    input::Pad previous{};
    uint64_t stripStart=0, mouseTime=0, mouseUntil=0;
    int dx=0,dy=0,rx=0,ry=0;
    static constexpr unsigned padEnter=0xE8;
    void clear() {
        std::fill_n(held,256,false);
        std::fill_n(until,256,0);
        dx=dy=rx=ry=0;
        armed=strip=false;
        mouseUntil=mouseTime=0;
    }
    void key(unsigned k,bool pressed,uint64_t now) {
        if (k>=256) return;
        if (pressed && !held[k]) {
            controller=false;
            // Device enumeration polls too. It must not consume short taps.
            until[k]=now+44;
            if(k=='F') armed=!armed;
            if(k=='Q') {strip=true;stripStart=now;}
            if(k==VK_MULTIPLY) zoom=0;
            if(k==VK_ADD || k==VK_SUBTRACT) wheel(k==VK_ADD?1:-1);
        }
        held[k]=pressed;
    }
    void wheel(int steps) {
        controller=false;
        zoom=std::clamp(zoom.load()+steps,-3,6);
    }
    void move(int x,int y) {
        dx=std::clamp(dx+x,-2000,2000);
        dy=std::clamp(dy+y,-2000,2000);
        if(std::abs(dx)+std::abs(dy)>=4) controller=false;
    }
    static int axis(int d) {
        if(!d)return 0;
        return (d<0?-1:1)*std::min(32767,8000+std::abs(d)*540);
    }
    void poll(input::Pad& p,uint64_t now,bool active) {
        // A held button or stationary off-centre stick must not eat new keystrokes.
        auto moved=[](int v,int old) {
            return std::abs(v)>9500 && (std::abs(old)<=9500 || std::abs(v-old)>2500);
        };
        bool usingPad=(p.buttons & ~previous.buttons) ||
            moved(p.lx,previous.lx)||moved(p.ly,previous.ly)||
            moved(p.rx,previous.rx)||moved(p.ry,previous.ry);
        for(int i=0;i<8;i++) usingPad|=p.analog[i]>32 && previous.analog[i]<=32;
        previous=p;
        if(p.connected!=connected || (p.connected && usingPad && !controller)) {
            connected=p.connected;
            controller=connected;
            clear();
            zoom=0;
        }
        p.connected=true;
        if(!active || controller) return;
        p=input::Pad{.connected=true};
        auto down=[&](unsigned k){return held[k]||now<until[k];};
        auto button=[&](int bit,bool on){if(on)p.buttons|=uint16_t(1u<<bit);};
        auto analog=[&](int i,bool on){if(on)p.analog[i]=255;};
        button(0,down(VK_UP)||down('C'));
        button(1,down(VK_DOWN)||down('2'));
        button(2,down(VK_LEFT)||down('3'));
        button(3,down(VK_RIGHT)||down('4'));
        button(4,down(VK_ESCAPE));
        button(5,down('V'));
        button(6,down(VK_MULTIPLY));
        button(7,armed||down(VK_MBUTTON));
        auto elapsed=now-stripStart;
        if(elapsed>=240) strip=false;
        bool attack=down(VK_LBUTTON)||down(VK_NUMPAD4);
        analog(0,down(VK_SPACE)||down(VK_RETURN));
        analog(1,down(VK_RBUTTON)||down(VK_NUMPAD5)||down(VK_BACK)||(strip&&elapsed<110));
        analog(2,down(VK_CONTROL)||down(VK_NUMPAD6));
        analog(3,attack&&!armed&&!down(VK_MBUTTON));
        analog(4,down(VK_TAB));
        analog(5,down('E'));
        analog(6,down(VK_SHIFT)||down(padEnter));
        analog(7,down('T')||(attack&&(armed||down(VK_MBUTTON)))||(strip&&elapsed>=110));
        p.lx=int16_t(32767*(down('D')-down('A')));
        p.ly=int16_t(32767*(down('W')-down('S')));
        if(now-mouseTime>=12 && (dx||dy)) {
            rx=axis(dx);ry=axis(-dy);
            dx=dy=0;
            mouseTime=now; mouseUntil=now+35;
        }
        if(now>=mouseUntil)rx=ry=0;
        int x=down(VK_NUMPAD9)-down(VK_NUMPAD7),y=down(VK_NUMPAD8)-down(VK_NUMPAD2);
        p.rx=int16_t(x?32767*x:rx);
        p.ry=int16_t(y?32767*y:ry);
    }
};
}
