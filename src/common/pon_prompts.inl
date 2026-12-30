// FNV-1a of the first BC3 mip from the Xbox Louie button atlas.
// Only replace known glyphs; other 32x32 images include ability icons.
static const char* PromptLabel(const uint8_t* src) {
    uint32_t hash=2166136261u;
    for(unsigned i=0;i<1024;++i) hash=(hash^src[i])*16777619u;
    switch(hash) {
    case 0x722b57e9: return "C";
    case 0x07c25e6e: return "SPACE";
    case 0x83f4f985: return "LMB";
    case 0xe0d3a2ee: return "ESC";
    case 0xfaf5efb3: return "V";
    case 0x8b611659: return "MOUSE";
    case 0x6a6723a1: return "WASD";
    case 0x7be5d3b6: return "E";
    case 0x3d86f4e8: return "RMB";
    case 0x7a504a95: return "TAB";
    case 0xcb48f269: return "SHIFT";
    case 0xce3425ee: return "ARROWS";
    case 0x08f339a9: return "T";
    case 0xee91362e: return "CTRL";
    case 0x63a84923: return "3 4";
    case 0x7422b4db: return "2";
    case 0x581f6407: return "MOUSE";
    default: return nullptr;
    }
}

// Render once at high resolution, then reuse the descriptor on every draw.
static bool MakePrompt(const char* label,texturedumper::Image& image) {
    std::string mapped;
    if(!strcmp(label,"WASD")) mapped=pon::bound('W')+pon::bound('A')+pon::bound('S')+pon::bound('D');
    else if(!strcmp(label,"3 4")) mapped=pon::bound('3')+" "+pon::bound('4');
    else for(auto& b:pon::bindings)
        if(pon::keyName(b.original)==label){mapped=pon::keyName(b.key);break;}
    if(!mapped.empty())label=mapped.c_str();
    constexpr int n=128;
    BITMAPINFO info{};
    info.bmiHeader={sizeof(BITMAPINFOHEADER),n,-n,1,32,BI_RGB};
    HDC dc=CreateCompatibleDC(nullptr);
    if(!dc) return false;
    void* bits=nullptr;
    auto bmp=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
    if(!bmp){DeleteDC(dc);return false;}
    auto old=SelectObject(dc,bmp);
    memset(bits,0,n*n*4);
    SelectObject(dc,GetStockObject(NULL_PEN));
    SelectObject(dc,GetStockObject(DC_BRUSH));
    auto fill=[&](int x,int y,int r,int b,COLORREF colour,int radius) {
        SetDCBrushColor(dc,colour);
        RoundRect(dc,x,y,r,b,radius,radius);
    };
    constexpr auto edge=RGB(126,255,164),dark=RGB(5,22,17);
    bool left=!strcmp(label,"LMB"),right=!strcmp(label,"RMB");
    if(left||right||!strcmp(label,"MOUSE")) {
        fill(21,3,107,125,edge,64);
        fill(26,8,102,120,dark,56);
        fill(29,12,62,57,left?edge:RGB(48,85,66),20);
        fill(66,12,99,57,right?edge:RGB(48,85,66),20);
        fill(59,29,69,55,RGB(242,255,248),8);
        if(!left&&!right)label="XY";
    } else {
        fill(1,21,127,111,RGB(25,94,58),19);
        fill(1,16,127,104,edge,19);
        fill(6,21,122,99,dark,14);
    }
    const int len=int(strlen(label));
    auto font=CreateFontA(-42,len>5?std::max(4,70/len):len==5?14:len==4?18:23,0,0,FW_BOLD,FALSE,FALSE,FALSE,
        ANSI_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,"Arial Narrow");
    auto saved=SelectObject(dc,font);
    SetBkMode(dc,TRANSPARENT);
    SetTextColor(dc,RGB(249,255,250));
    RECT r{0,14,n,105};
    if(left||right||!strcmp(label,"XY")) {
        r.top=55;r.bottom=110;
        label=left?"L":right?"R":"XY";
    }
    DrawTextA(dc,label,-1,&r,DT_SINGLELINE|DT_CENTER|DT_VCENTER|DT_NOPREFIX);
    GdiFlush();
    image.width=image.height=n;
    image.format=DXGI_FORMAT_B8G8R8A8_UNORM;
    auto& mip=image.levels.emplace_back();
    mip.pitch=n*4;
    auto* p=static_cast<uint8_t*>(bits);
    mip.px.assign(p,p+n*n*4);
    for(size_t i=0;i<mip.px.size();i+=4)
        mip.px[i+3]=(mip.px[i]|mip.px[i+1]|mip.px[i+2])?255:0;
    SelectObject(dc,saved);
    DeleteObject(font);
    SelectObject(dc,old);
    DeleteObject(bmp);
    DeleteDC(dc);
    return true;
}
