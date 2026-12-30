// Replay the title's vertex program twice in a single draw. The current
// invocation retains all outputs, while the history invocation only needs
// clip position. This also replays indexed bone palette reads and morphs.
static std::string MotionVS(std::string src, uint32_t regs, bool raw) {
    const std::string type = raw ? "VRaw" : "VIn";
    auto cb = src.find("float4 c[192];");
    if (cb == std::string::npos) return {};
    src.insert(cb + 14, " float4 oldC[192]; float4 pixelScale; float4 jitterDelta;");
    auto start = src.find("struct " + type + " {");
    auto end = src.find("};",start);
    auto entry = src.find("VOut main(");
    if (start == std::string::npos || end == std::string::npos || entry == std::string::npos) return {};
    std::string copy = src.substr(start,end+2-start);
    copy.replace(7,type.size(),"PastInput");
    for (size_t pos=0;(pos=copy.find("ATTR",pos))!=std::string::npos;pos+=8)
        copy.replace(pos,4,"PREVATTR");
    std::string body = src.substr(entry);
    src.resize(entry);
    body.replace(5,4,"evalNow");
    src += body;
    body.replace(5,7,"evalOld");
    src += "\n#define c oldC\n"+body+"\n#undef c\n"+copy+"\n";
    src += "VOut main("+type+" cur, PastInput past, out float4 last : TEXCOORD6,"
           "out float3 here : TEXCOORD7) {\n"+type+" prev;\n";
    for (unsigned r=0;r<16;r++) if ((regs>>r)&1) {
        std::string v = ".v"+std::to_string(r);
        src += "prev"+v+"=past"+v+";\n";
    }
    return src + R"(
    VOut o=evalNow(cur);
    float4 p=evalOld(prev).pos;
    last=float4(p.xy*pixelScale.xy+jitterDelta.xy*p.w,p.w,pixelScale.z>.5 ? p.z : -abs(p.w));
    here=float3(o.pos.xy*pixelScale.xy,o.pos.w);
    return o;
}
)";
}

static std::string MotionPS(std::string src) {
    const std::string sig="float4 main(VOut i, bool front : SV_IsFrontFace) : SV_Target {";
    auto at=src.find(sig);
    if (at==std::string::npos) return {};
    src.replace(at,sig.size(),R"(
float4 main(VOut i, float4 last:TEXCOORD6, float3 here:TEXCOORD7,
            bool front:SV_IsFrontFace, out float4 velocity:SV_Target1) : SV_Target0 {
    float2 delta=last.xy/max(last.z,1e-6)-here.xy/max(here.z,1e-6);
    bool ok=last.w>=0 && last.z>1e-6 && here.z>1e-6 && all(abs(delta)<4096);
    float oldZ=last.w/max(last.z,1e-6);
    velocity=ok ? float4(delta,i.pos.z,1+log2(1+65535*saturate(oldZ))/16) : float4(0,0,0,0);
)");
    return src;
}

bool D3D12Backend::VelocityShaders(const State& s,const Assembled& a,const DrawShaders& sh,
                                   const PixelKey& pk,PsoKey& k) {
    auto& g=geometry_;
    if (!motion_.mode || !motion_.now || !bound_rt_ || !bound_ds_ || !k.zen || !k.zwrite ||
        k.samples!=1 || !sh.prog || sh.quad || sh.sprite || a.topology!=Topology::Triangles ||
        !SceneSize(bound_ds_->gw,bound_ds_->gh) || bound_rt_->w!=motion_.now->w ||
        bound_rt_->h!=motion_.now->h || !a.buffer_count || g.current.size()>=4096) return false;
    uint64_t bytes=0;
    for (unsigned j=0;j<a.buffer_count;++j) bytes+=a.buffers[j].bytes;
    if (!bytes || bytes+g.bytes>32u*1024*1024) return false;
    auto& vs=velocity_vs_[sh.vh];
    auto& ps=velocity_ps_[sh.ph];
    if (!vs) {
        std::string src=MotionVS(ReversedDepthHlsl(VertexHlsl(s,a,sh)),a.regs,a.decode!=0);
        if (src.empty()) return false;
        vs=shaders_.Register(std::move(src),"main","vs_5_0");
    }
    if (!ps) {
        auto src=MotionPS(PixelHlsl(pk));
        if (src.empty()) return false;
        ps=shaders_.Register(std::move(src),"main","ps_5_0");
    }
    if (!g.map) g.map=static_cast<Pic*>(MakePicture(bound_rt_->w,bound_rt_->h,
                                                   DXGI_FORMAT_R16G16B16A16_FLOAT,nullptr,0));
    if (!g.map) return false;
    k.velocity=1;
    k.vs=vs;
    k.ps=ps;
    return true;
}

void D3D12Backend::BindVelocity(const State& s,const Assembled& a,const DrawShaders& sh) {
    auto& g=geometry_;
    // Distinguish submeshes sharing a stream and repeated instances. Only
    // reuse the immediately preceding frame with the same topology/layout.
    uint64_t id=Hash(&a.mesh,sizeof(a.mesh),sh.vh);
    id=Hash(&a.base_vertex,sizeof(a.base_vertex),id);
    if (a.index_count) id=Hash(a.index_src,a.index_count*(a.index16?2:4),id);
    uint32_t bytes=0;
    for (unsigned j=0;j<a.buffer_count;++j) {
        const auto& b=a.buffers[j];
        uint32_t layout[]={b.bytes,b.stride};
        id=Hash(layout,sizeof(layout),id);
        bytes+=b.bytes;
    }
    uint32_t instance=g.instances[id]++;
    id=Hash(&instance,sizeof(instance),id);
    Pose& pose=g.current[id];
    pose.constants=s.vsc;
    pose.streams.resize(bytes);
    g.bytes+=bytes;
    auto prev=g.previous.find(id);
    bool known=prev!=g.previous.end() && prev->second.streams.size()==bytes;
    const Pose& old=known?prev->second:pose;
    D3D12_VERTEX_BUFFER_VIEW views[16]{};
    uint32_t offset=0;
    for (unsigned j=0;j<a.buffer_count;++j) {
        const auto& b=a.buffers[j];
        std::memcpy(pose.streams.data()+offset,b.src,b.bytes);
        auto vb=Upload(b.bytes,16);
        std::memcpy(vb.cpu,old.streams.data()+offset,b.bytes);
        views[j]={vb.gpu,b.bytes,b.stride};
        offset+=b.bytes;
    }
    cl_->IASetVertexBuffers(16,a.buffer_count,views);
    constexpr size_t n=sizeof(s.vsc);
    static_assert(n==192*16);
    float params[]={g.map->w*.5f,g.map->h*-.5f,known?1.f:0.f,0.f,
                    g.jitter_x-motion_.jitter_x,g.jitter_y-motion_.jitter_y,0.f,0.f};
    auto cb=Upload(n*2+sizeof(params),256);
    std::memcpy(cb.cpu,pose.constants.data(),n);
    std::memcpy(cb.cpu+n,old.constants.data(),n);
    PonProjection(cb.cpu, screen_aspect_);
    PonProjection(cb.cpu+n, screen_aspect_);
    std::memcpy(cb.cpu+n*2,params,sizeof(params));
    cl_->SetGraphicsRootConstantBufferView(0,cb.gpu);
    auto ds=Cpu(dsv_heap_.Get(),bound_ds_->view,dsv_inc_);
    D3D12_CPU_DESCRIPTOR_HANDLE rt[]={Cpu(rtv_heap_.Get(),bound_rt_->view,rtv_inc_),
                                    Cpu(rtv_heap_.Get(),g.map->view,rtv_inc_)};
    if (!g.dirty) {
        Transition(g.map->res,*g.map->state,D3D12_RESOURCE_STATE_RENDER_TARGET);
        float zero[4]{};
        cl_->ClearRenderTargetView(rt[1],zero,0,nullptr);
        g.dirty=true;
    }
    cl_->OMSetRenderTargets(2,rt,FALSE,&ds);
    ++g.draws;
    if (known) ++g.matched;
}

void D3D12Backend::AdvanceGeometry(bool valid) {
    auto& g=geometry_;
    if (g.draws && frame_%120==0)
        LOGR("Geometry motion: %u/%u matched draws, %u bytes",g.matched,g.draws,g.bytes);
    g.previous.clear();
    if (valid) g.previous.swap(g.current);
    g.current.clear();
    g.instances.clear();
    g.matched=g.draws=g.bytes=0;
    g.dirty=false;
    g.layered=false;
}
