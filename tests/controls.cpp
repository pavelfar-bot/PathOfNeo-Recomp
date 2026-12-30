#define NOMINMAX
#include <windows.h>
#include "pon_controls.h"
#include <cassert>
int main() {
    pon::Controls c;
    auto read=[&](uint64_t time,bool pad=false) {
        input::Pad p{.connected=pad};
        c.poll(p,time,true);
        assert(p.connected);
        return p;
    };
    assert(!read(0).buttons && !pon::controller);
    c.key('W',true,1);c.key(VK_LBUTTON,true,1);
    auto p=read(33);
    assert(p.ly>0 && p.analog[3] && !p.analog[7]);
    c.key('F',true,34);
    p=read(66);
    assert(p.buttons&128 && p.analog[7] && !p.analog[3]);
    c.clear();
    c.move(12,-5);p=read(100);assert(p.rx>0 && p.ry>0);
    assert(!read(150).rx);
    c.wheel(1);assert(pon::zoom==1);
    read(200,true);assert(pon::controller && !pon::zoom);
    c.move(1,0);read(210,true);assert(pon::controller);
    c.key(VK_SPACE,true,220);p=read(221,true);
    assert(!pon::controller && p.analog[0]);
    input::Pad gamepad{.connected=true,.buttons=16};
    c.poll(gamepad,251,true);
    assert(pon::controller && gamepad.buttons==16 && !gamepad.analog[0]);
    gamepad.rx=12500;
    c.poll(gamepad,255,true);
    c.key('W',true,260);
    c.poll(gamepad,270,true);
    assert(!pon::controller && gamepad.ly>0 && !gamepad.buttons);
    gamepad={.connected=true,.buttons=16,.rx=24000};
    c.poll(gamepad,280,true);
    assert(pon::controller && gamepad.rx==24000);
    read(300);assert(!pon::controller);
    c.key('Q',true,320);assert(read(321).analog[1]);
    assert(read(470).analog[7]);assert(!read(600).analog[7]);
    c.key(VK_SHIFT,true,601);c.key(VK_CONTROL,true,601);c.key(VK_TAB,true,601);
    p=read(622);assert(p.analog[6] && p.analog[2] && p.analog[4]);
    c.clear();p=read(630);assert(!p.analog[6] && !p.analog[2] && !p.analog[4]);
}
