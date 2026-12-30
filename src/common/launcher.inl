// Native pre-boot UI. No renderer, SDL or game window is required.
#include <xinput.h>
#include <array>
namespace launcher {
bool english=false, gameEnglish=false;
std::vector<app::Option> options() {
    std::vector<app::Option> result{{"launcher_english",&english,nullptr},{"game_english",&gameEnglish,nullptr}};
    for(auto& b:pon::bindings)result.push_back({b.name,nullptr,&b.key});
    return result;
}
void defaults(){for(auto& b:pon::bindings)b.key=b.original;}
void validate(){
    bool seen[256]{};
    for(auto& b:pon::bindings){
        if(!pon::allowed(b.key)||seen[b.key]){defaults();break;}
        seen[b.key]=true;
    }
}
void apply(){
    validate();
    if(gameEnglish)_putenv_s("PON_ENGLISH","1");
}
using Str=std::wstring;
constexpr wchar_t version[] = L"v0.9.1";
const wchar_t* tr(const wchar_t* ru,const wchar_t* en){return english?en:ru;}
constexpr int W=860,H=600,play=20,save=21,resetKeys=22,lang=23,tab=24;
bool keys=false,capture=false,start=false;
int focus=play;
Str status;
HWND window;
struct Item {RECT area; int id;};
std::vector<Item> items;
constexpr COLORREF green=RGB(109,248,163),white=RGB(235,247,241),muted=RGB(163,193,181),
    bg=RGB(9,18,17),panel=RGB(21,39,35),active=RGB(35,79,59);
HFONT fonts[3];
void box(HDC dc,RECT r,COLORREF c){
    SetDCBrushColor(dc,c);FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
}
void text(HDC dc,RECT r,const Str& str,COLORREF color,int font=0,UINT align=DT_LEFT){
    SetTextColor(dc,color);SelectObject(dc,fonts[font]);
    DrawTextW(dc,str.c_str(),-1,&r,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX|align);
}
void button(HDC dc,int id,RECT r,const Str& title,bool selected=false){
    items.push_back({r,id});
    box(dc,r,id==play?green:focus==id||selected?active:panel);
    if(focus==id)box(dc,{r.left,r.bottom-3,r.right,r.bottom},id==play?white:green);
    text(dc,r,title,id==play?bg:selected?green:white,1,DT_CENTER);
}
template<class T> void cycle(T& x,int dir,std::initializer_list<unsigned> list){
    int n=int(list.size()),i=0;
    for(auto v:list){if(unsigned(x)==v)break;++i;}
    if(dir)x=T(list.begin()[(i+dir+n)%n]);
}
Str field(int i,int dir=0){
    auto& s=app::Get();
    auto toggle=[&](bool& v){if(dir)v=!v;return v?tr(L"Вкл.",L"On"):tr(L"Выкл.",L"Off");};
    bool dx=s.renderer==app::Renderer::D3D12;
    bool fsr=dx||s.renderer==app::Renderer::Vulkan;
    auto off=tr(L"Выкл.",L"Off");
    switch(i){
    case 0:if(dir)gameEnglish=!gameEnglish;return gameEnglish?L"English":L"Русский";
    case 1:
        cycle(s.renderer,dir,{1,2,0});
        if(dir){s.fsr_quality=0;s.temporal=0;}
        return s.renderer==app::Renderer::Vulkan?L"Vulkan":s.renderer==app::Renderer::D3D12?L"Direct3D 12":L"Direct3D 11";
    case 2:
        cycle(s.display_mode,dir,{0,1,2});
        return s.display_mode==app::DisplayMode::Fullscreen?tr(L"Полный экран",L"Fullscreen"):
            s.display_mode==app::DisplayMode::Borderless?tr(L"Без рамки",L"Borderless"):tr(L"Окно",L"Windowed");
    case 3:{
        unsigned h=s.height;
        if(dir){cycle(h,dir,{0,720,800,900,1080,1440,2160});s.height=h;s.width=h==800?1280:h*16/9;}
        return s.height?std::to_wstring(s.width)+L" × "+std::to_wstring(s.height):tr(L"Авто",L"Desktop");}
    case 4:{
        if(!fsr)return L"Vulkan / DX12";
        unsigned q=dx && s.temporal==2?5:s.fsr_quality;
        if(dir){
            if(dx && app::DlssBuilt())cycle(q,dir,{0,1,2,3,4,5});else cycle(q,dir,{0,1,2,3,4});
            s.temporal=q==5?2:0;s.fsr_quality=q==5?0:q;
        }
        const wchar_t* names[]={off,tr(L"FSR · Ультра",L"FSR · Ultra quality"),tr(L"FSR · Качество",L"FSR · Quality"),
            tr(L"FSR · Баланс",L"FSR · Balanced"),tr(L"FSR · Скорость",L"FSR · Performance"),tr(L"DLSS · Качество",L"DLSS · Quality")};
        return names[q];}
    case 5:
        if((dx&&s.temporal)||(fsr&&s.fsr_quality))return tr(L"Авто",L"Auto");
        if(dir){cycle(s.render_height,dir,{0,720,1080,1440,2160});s.render_percent=100;}
        return s.render_height?std::to_wstring(s.render_height)+L"p":std::to_wstring(s.render_percent)+L"%";
    case 6:cycle(s.msaa,dir,{0,2,4,8});return s.msaa?std::to_wstring(s.msaa)+L"×":off;
    case 7:cycle(s.aniso,dir,{0,2,4,8,16});return s.aniso?std::to_wstring(s.aniso)+L"×":off;
    case 8:cycle(s.fps_cap,dir,{1,30,40,45,60,90,120,144,0});return s.fps_cap==1?tr(L"Авто",L"Auto"):s.fps_cap?std::to_wstring(s.fps_cap):off;
    case 9:return toggle(s.vsync);
    case 10:if(!fsr)return L"Vulkan / DX12";cycle(s.sharpness,dir,{0,10,20,30,40,50,60,70,80,90,100});return std::to_wstring(s.sharpness)+L"%";
    case 11:return fsr?toggle(s.native_ui):L"Vulkan / DX12";
    case 12:return toggle(s.hdr_output);
    case 13:return toggle(s.async_shaders);
    case 14:return toggle(s.pause_on_focus_loss);
    default:return toggle(s.custom_textures);
    }
}
int count(){return keys?int(std::size(pon::bindings)):16;}
void draw(HDC dc){
    items.clear();SetBkMode(dc,TRANSPARENT);
    box(dc,{0,0,W,H},bg);box(dc,{26,19,30,51},green);
    text(dc,{40,10,303,61},L"THE MATRIX / PATH OF NEO",white,1);
    text(dc,{303,10,362,61},version,green,1,DT_RIGHT);
    button(dc,tab,{376,15,534,55},tr(L"Графика",L"Graphics"),!keys);
    button(dc,tab+1,{538,15,692,55},tr(L"Управление",L"Controls"),keys);
    button(dc,lang,{719,15,834,55},english?L"EN  /  RU":L"RU  /  EN");
    const wchar_t* ru[]={L"Язык игры",L"Рендерер",L"Режим экрана",L"Разрешение",L"Масштабирование",L"Рендеринг",
        L"Сглаживание MSAA",L"Анизотропия",L"Лимит FPS",L"Вертикальная синхр.",L"Резкость",L"Чёткий интерфейс",
        L"HDR",L"Асинхр. шейдеры",L"Пауза вне окна",L"Свои текстуры"};
    const wchar_t* en[]={L"Game language",L"Renderer",L"Display mode",L"Resolution",L"Upscaling",L"Render height",
        L"MSAA",L"Anisotropic filtering",L"FPS limit",L"VSync",L"Sharpness",L"Native UI",L"HDR",L"Async shaders",L"Pause in background",L"Custom textures"};
    int rows=count()/2,step=keys?41:51;
    for(int i=0;i<count();i++){
        int x=26+410*(i/rows),y=76+step*(i%rows);
        RECT r{x,y,x+398,y+step-4};
        items.push_back({r,i});box(dc,r,focus==i?active:panel);
        if(focus==i)box(dc,{x,y,x+3,r.bottom},green);
        Str label,value;
        if(keys){
            auto& b=pon::bindings[i];label=tr(b.ru,b.en);
            auto v=pon::keyName(b.key);value=Str(v.begin(),v.end());
            if(capture&&focus==i)value=tr(L"Нажмите…",L"Press key…");
        }else{label=tr(ru[i],en[i]);value=field(i);}
        text(dc,{x+13,y,x+197,r.bottom},label,white);
        text(dc,{x+211,y,x+379,r.bottom},value,green,1,DT_CENTER);
        if(!keys){
            text(dc,{x+193,y,x+214,r.bottom},L"‹",muted,2,DT_CENTER);
            text(dc,{x+377,y,x+396,r.bottom},L"›",muted,2,DT_CENTER);
        }
    }
    Str hint=keys?tr(L"Выберите действие и нажмите клавишу. Занятые клавиши меняются местами. Esc — отмена.",
        L"Select an action and press a key. Used keys swap places. Esc cancels."):
        tr(L"Стрелки — выбор    •    Tab / LB / RB — вкладка    •    Enter / A — выбрать    •    Start — играть",
           L"Arrows — navigate    •    Tab / LB / RB — tab    •    Enter / A — select    •    Start — play");
    text(dc,{26,490,834,530},status.empty()?hint:status,status.empty()?muted:green);
    if(keys)button(dc,resetKeys,{26,536,291,582},tr(L"Сбросить клавиши",L"Reset bindings"));
    button(dc,save,{426,536,610,582},tr(L"Сохранить",L"Save"));
    button(dc,play,{622,536,834,582},tr(L"ИГРАТЬ   ›",L"PLAY   ›"));
}
void select(int id,int dir=1){
    status.clear();capture=false;focus=id;
    if(id==play||id==save){
        if(!app::Save()){status=tr(L"Ошибка записи settings.toml",L"Cannot write settings.toml");return;}
        if(id==play){start=true;DestroyWindow(window);}
        else status=tr(L"Настройки сохранены",L"Settings saved");
    }else if(id==lang)english=!english;
    else if(id>=tab){keys=id==tab+1;focus=0;}
    else if(id==resetKeys && keys){
        defaults();
        status=tr(L"Клавиши сброшены",L"Bindings reset");
    }else if(keys)capture=true;
    else field(id,dir);
}
void key(unsigned k){
    int n=count();
    if(capture){
        if(k==VK_ESCAPE){capture=false;status.clear();}
        else if(pon::allowed(k)){
            auto& target=pon::bindings[focus];
            for(auto& b:pon::bindings)if(b.key==k){b.key=target.key;break;}
            target.key=k;capture=false;status.clear();
        }else status=tr(L"Доступны A–Z, 0–9, Ctrl, Shift, Tab, Space, Backspace, Num4 и Num5.",
                        L"Use A–Z, 0–9, Ctrl, Shift, Tab, Space, Backspace, Num4 or Num5.");
        return;
    }
    switch(k){
    case VK_ESCAPE: DestroyWindow(window);break;
    case VK_TAB:select(keys?tab:tab+1);break;
    case VK_RETURN:case VK_SPACE:select(focus);break;
    case VK_DOWN:focus=focus<n?(focus+1==n?play:focus+1):focus==lang?0:lang;break;
    case VK_UP:focus=focus<n?(focus?focus-1:lang):focus==lang?play:n-1;break;
    case VK_LEFT:case VK_RIGHT:{
        int d=k==VK_LEFT?-1:1;
        if(focus<n){if(keys)focus=(focus+n/2)%n;else select(focus,d);}
        else if(focus!=lang){
            int buttons=keys?3:2;
            focus=play+(focus-play+buttons-d)%buttons;
        }
        break;}
    }
}
using ReadPad=DWORD(WINAPI*)(DWORD,XINPUT_STATE*);
ReadPad readPad;
void poll(){
    if(!readPad||GetForegroundWindow()!=window)return;
    XINPUT_STATE p{};
    static WORD last=0;
    if(readPad(0,&p)!=ERROR_SUCCESS){last=0;return;}
    WORD now=p.Gamepad.wButtons,edge=now&~last;last=now;
    if(!edge)return;
    if(edge&XINPUT_GAMEPAD_B){if(capture)key(VK_ESCAPE);else focus=play;}
    else if(!capture){
        if(edge&XINPUT_GAMEPAD_START)select(play);
        else if(edge&XINPUT_GAMEPAD_A)key(VK_RETURN);
        else if(edge&(XINPUT_GAMEPAD_LEFT_SHOULDER|XINPUT_GAMEPAD_RIGHT_SHOULDER))key(VK_TAB);
        else if(edge&XINPUT_GAMEPAD_DPAD_LEFT)key(VK_LEFT);
        else if(edge&XINPUT_GAMEPAD_DPAD_RIGHT)key(VK_RIGHT);
        else if(edge&XINPUT_GAMEPAD_DPAD_UP)key(VK_UP);
        else if(edge&XINPUT_GAMEPAD_DPAD_DOWN)key(VK_DOWN);
    }
    if(window)InvalidateRect(window,nullptr,FALSE);
}
LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
    switch(msg){
    case WM_TIMER:poll();return 0;
    case WM_KEYDOWN:
        if(!(lp&(1LL<<30))||(!capture&&wp>=VK_LEFT&&wp<=VK_DOWN))key(unsigned(wp));
        if(window)InvalidateRect(h,nullptr,FALSE);
        return 0;
    case WM_LBUTTONDOWN:case WM_RBUTTONDOWN:{
        POINT pt{short(LOWORD(lp)),short(HIWORD(lp))};
        for(auto item:items)if(PtInRect(&item.area,pt)){
            select(item.id,msg==WM_RBUTTONDOWN||pt.x<item.area.left+212?-1:1);
            if(window)InvalidateRect(h,nullptr,FALSE);
            break;
        }
        return 0;}
    case WM_PAINT:{
        PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);
        HDC back=CreateCompatibleDC(dc);auto bmp=CreateCompatibleBitmap(dc,W,H);
        auto old=SelectObject(back,bmp);draw(back);BitBlt(dc,0,0,W,H,back,0,0,SRCCOPY);
        SelectObject(back,old);DeleteObject(bmp);DeleteDC(back);EndPaint(h,&ps);return 0;}
    case WM_DESTROY:window=nullptr;return 0;
    }
    return DefWindowProcW(h,msg,wp,lp);
}
bool show(){
    validate();
    if(wcsstr(GetCommandLineW(),L"--no-launcher"))return true;
    WNDCLASSW wc{};
    wc.hInstance=GetModuleHandleW(nullptr);wc.lpfnWndProc=proc;wc.lpszClassName=L"PONLauncher";
    wc.hIcon=LoadIconW(wc.hInstance,MAKEINTRESOURCEW(1));wc.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));
    RegisterClassW(&wc);
    DWORD style=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;
    RECT rect{0,0,W,H};AdjustWindowRect(&rect,style,FALSE);
    int w=rect.right-rect.left,h=rect.bottom-rect.top;
    for(int i=0;i<3;i++)fonts[i]=CreateFontW(i==2?-21:-17,0,0,0,i?FW_SEMIBOLD:FW_NORMAL,0,0,0,
        DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
    const Str title = Str(L"The Matrix: Path of Neo  |  Recomp ") + version;
    window=CreateWindowW(wc.lpszClassName,title.c_str(),style,
        std::max(0,(GetSystemMetrics(SM_CXSCREEN)-w)/2),std::max(0,(GetSystemMetrics(SM_CYSCREEN)-h)/2),
        w,h,nullptr,nullptr,wc.hInstance,nullptr);
    if(!window){LOGE("Launcher creation failed: %lu",GetLastError());return true;}
    HMODULE x=LoadLibraryExW(L"xinput1_4.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(x)readPad=reinterpret_cast<ReadPad>(GetProcAddress(x,"XInputGetState"));
    if(readPad)SetTimer(window,1,33,nullptr);
    ShowWindow(window,SW_SHOW);UpdateWindow(window);
    MSG msg;
    while(window&&GetMessageW(&msg,nullptr,0,0)>0)DispatchMessageW(&msg);
    if(x)FreeLibrary(x);
    for(auto font:fonts)DeleteObject(font);
    return start;
}
} // namespace launcher
