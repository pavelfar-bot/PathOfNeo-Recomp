// Included inside the D3D12 backend. Release features only after Flush().
void D3D12Backend::ResetTemporal() {
    auto& m = motion_;
    if (geometry_.map) ReleasePicture(geometry_.map);
    if (geometry_.composite_depth) ReleasePicture(geometry_.composite_depth);
    geometry_ = GeometryMotion{};
#ifdef PON_NGX
    if (m.bias) ReleasePicture(m.bias);
    if (m.handle) NVSDK_NGX_D3D12_ReleaseFeature(m.handle);
    if (m.params) NVSDK_NGX_D3D12_DestroyParameters(m.params);
    if (m.initialized) NVSDK_NGX_D3D12_Shutdown1(dev_.Get());
#endif
    for (auto* p : {m.now, m.old, m.tiles, m.flow, m.view})
        if (p) ReleasePicture(p);
    m = Temporal{};
}

Pic* D3D12Backend::TemporalFrame(Pic* color) {
    auto& m = motion_;
    const uint32_t mode = app::Get().temporal;
    if (m.mode && (mode != m.mode || bb_w_ != m.out_w || bb_h_ != m.out_h ||
                   (color && m.now && (color->w != m.now->w || color->h != m.now->h)))) {
        Flush();
        ResetTemporal();
    }
    if (!mode || !color || (movie_frame_ && !m.depth && mode==2)) {
        m.valid = false;
        m.jitter_x = m.jitter_y = 0;
        return color;
    }
    const uint32_t w = color->w, h = color->h;
    if (!m.mode) {
        m.mode = mode;
        m.out_w = bb_w_;
        m.out_h = bb_h_;
        auto make = [&](uint32_t x, uint32_t y, DXGI_FORMAT fmt) {
            return static_cast<Pic*>(MakePicture(x,y,fmt,nullptr,0));
        };
        m.now = make(w,h,DXGI_FORMAT_R16G16_FLOAT);
        m.old = make(w,h,DXGI_FORMAT_R16G16_FLOAT);
        m.tiles = make((w+3)/4,(h+3)/4,DXGI_FORMAT_R16G16_FLOAT);
        m.flow = make(w,h,DXGI_FORMAT_R16G16_FLOAT);
        if (mode == 1) m.view = make(w,h,kBgra);
#ifdef PON_NGX
        if (mode == 2) m.bias = make(w,h,DXGI_FORMAT_R8_UNORM);
#endif
        LOGR("Motion: vertex reprojection with optical fallback %ux%u, mode %u",w,h,mode);
    }
    if (!m.now || !m.old || !m.tiles || !m.flow || (mode == 1 && !m.view)) return color;
    Pic* depth = nullptr;
    if (m.depth && m.depth->w == w && m.depth->h == h) {
        auto r = ReadableResource(*m.depth);
        if (r.res) depth = static_cast<Pic*>(Lend(r.res,r.state,*m.depth));
    }
    const bool reset = !m.valid || m.had_depth != bool(depth) || unfinished_;
    uint32_t args[4]{w,h,uint32_t(reset),uint32_t(depth != nullptr)};
    m.valid = false;
    geometry_.jitter_x=m.jitter_x;
    geometry_.jitter_y=m.jitter_y;
    auto pass = [&](const char* ps, Pic* dst, Pic* a, Pic* b = nullptr, Pic* c = nullptr, Pic* d = nullptr) {
        return RunPass({.hlsl=kMotion,.ps=ps,.in={a,b,c,d},.constants=args,.bytes=sizeof(args)},*dst);
    };
    Pic* geometry=depth && geometry_.dirty ? geometry_.map : nullptr;
    if (geometry && geometry_.layered) {
        Pic*& merged=geometry_.composite_depth;
        if (!merged) merged=static_cast<Pic*>(MakePicture(w,h,DXGI_FORMAT_R32_FLOAT,nullptr,0));
        if (merged && pass("mergeDepth",merged,depth,nullptr,nullptr,geometry)) depth=merged;
    }
    if (!pass("packFrame",m.now,color,depth) ||
        !pass("searchFlow",m.tiles,m.now,m.old) ||
        !pass("refine",m.flow,m.now,m.old,m.tiles,geometry)) return color;
    std::swap(m.now,m.old);
    m.had_depth = depth != nullptr;
    m.valid = !unfinished_;
    if (capture_motion_ && geometry && !reset) {
        auto* dbg=static_cast<Pic*>(MakePicture(w,h,kBgra,nullptr,0));
        if (dbg && pass("coverage",dbg,m.old,nullptr,nullptr,geometry)) {
            std::vector<uint8_t> pixels;
            Transition(dbg->res,*dbg->state,D3D12_RESOURCE_STATE_COPY_SOURCE);
            if (ReadBack(dbg->res,w,h,pixels)) {
                uint32_t covered=0;
                for (size_t i=0; i<pixels.size(); i+=4) covered+=pixels[i]!=0;
                WriteBmp(cap_,"geometry_velocity",pixels,w,h);
                LOGR("Geometry coverage: %u/%u pixels (%u/%u draws)",covered,w*h,geometry_.matched,geometry_.draws);
            }
        }
        if (dbg) ReleasePicture(dbg);
    }
    if (mode == 1) return pass("preview",m.view,m.flow) ? m.view : color;
#ifdef PON_NGX
    // Menus and videos may have no scene depth. Use ordinary scaling there.
    if (!depth || m.failed || w >= bb_w_ || h >= bb_h_) {
        m.jitter_x = m.jitter_y = 0;
        return color;
    }
    auto fail = [&](const char* stage, unsigned code) {
        LOGE("NGX %s failed: 0x%08X, returning to native resolution",stage,code);
        m.failed = true;
        m.jitter_x = m.jitter_y = 0;
        Begin();
        app::Get().temporal = 0;
        return color;
    };
    if (!m.bias || !pass("biasMask",m.bias,m.old,m.now,m.flow,geometry)) return fail("history mask",0);
    if (!m.handle) {
        wchar_t path[MAX_PATH]{};
        if (!GetModuleFileNameW(nullptr,path,MAX_PATH) || !wcsrchr(path,L'\\')) return fail("path",0);
        *wcsrchr(path,L'\\') = 0;
        auto status = NVSDK_NGX_D3D12_Init_with_ProjectID("23cb05fa-c470-41a6-a0c7-e40de84a5a17",
            NVSDK_NGX_ENGINE_TYPE_CUSTOM,"1.0",path,dev_.Get());
        if (NVSDK_NGX_FAILED(status)) return fail("init",status);
        m.initialized = true;
        status = NVSDK_NGX_D3D12_GetCapabilityParameters(&m.params);
        if (NVSDK_NGX_FAILED(status)) return fail("parameters",status);
        int available = 0;
        status = NVSDK_NGX_Parameter_GetI(m.params,NVSDK_NGX_Parameter_SuperSampling_Available,&available);
        if (NVSDK_NGX_FAILED(status) || !available) return fail("availability",status);
        auto& dst = m.output;
        dst.w = bb_w_;
        dst.h = bb_h_;
        dst.fmt = DXGI_FORMAT_R16G16B16A16_FLOAT;
        auto td = Texture2DDesc(dst.fmt,dst.w,dst.h);
        td.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
        D3D12_HEAP_PROPERTIES heap{D3D12_HEAP_TYPE_DEFAULT};
        dst.own_state = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
        auto hr = dev_->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&td,dst.own_state,nullptr,IID_PPV_ARGS(&dst.own));
        if (FAILED(hr)) return fail("output",hr);
        dst.res = dst.own.Get();
        dst.state = &dst.own_state;
        NVSDK_NGX_DLSS_Create_Params params{};
        params.Feature = {w,h,bb_w_,bb_h_,NVSDK_NGX_PerfQuality_Value_MaxQuality};
        params.InFeatureCreateFlags = NVSDK_NGX_DLSS_Feature_Flags_MVLowRes |
            NVSDK_NGX_DLSS_Feature_Flags_DepthInverted | NVSDK_NGX_DLSS_Feature_Flags_MVJittered;
        status = NGX_D3D12_CREATE_DLSS_EXT(cl_.Get(),1,1,&m.handle,m.params,&params);
        if (NVSDK_NGX_FAILED(status)) return fail("creation",status);
        LOGR("NGX DLSS Quality created %ux%u -> %ux%u",w,h,bb_w_,bb_h_);
    }
    for (Pic* p : {color,depth,m.flow,m.bias})
        Transition(p->res,*p->state,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    Transition(m.output.res,*m.output.state,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    NVSDK_NGX_D3D12_DLSS_Eval_Params e{};
    e.Feature.pInColor = color->res;
    e.Feature.pInOutput = m.output.res;
    e.pInDepth = depth->res;
    e.pInMotionVectors = m.flow->res;
    e.pInBiasCurrentColorMask = m.bias->res;
    auto now = std::chrono::steady_clock::now();
    float dt = std::chrono::duration<float,std::milli>(now - m.last).count();
    m.last = now;
    e.InFrameTimeDeltaInMsec = dt > 200 ? 16.67f : dt;
    e.InJitterOffsetX = m.jitter_x;
    e.InJitterOffsetY = m.jitter_y;
    e.InRenderSubrectDimensions = {w,h};
    e.InMVScaleX = e.InMVScaleY = 1;
    e.InReset = reset || dt > 200;
    auto status = NGX_D3D12_EVALUATE_DLSS_EXT(cl_.Get(),m.handle,m.params,&e);
    if (NVSDK_NGX_FAILED(status)) return fail("evaluation",status);
    LOGR_FIRST(1,"NGX DLSS evaluation succeeded: %ux%u -> %ux%u",w,h,bb_w_,bb_h_);
    Begin();
    auto halton = [](unsigned i, unsigned base) {
        float x = 0, f = 1;
        for (; i; i /= base) { f /= base; x += (i % base)*f; }
        return x - .5f;
    };
    m.jitter_x = halton(frame_%18+1,2);
    m.jitter_y = halton(frame_%18+1,3);
    return &m.output;
#else
    return color;
#endif
}
