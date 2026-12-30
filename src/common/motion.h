#pragma once
// Prefer the engine's backward vectors. Estimate motion from images only
// where the current depth doesn't have a matching vertex history.
inline constexpr char kMotion[] = R"FLOW(
Texture2D<float4> frameTex : register(t0);
Texture2D<float4> oldTex : register(t1);
Texture2D<float4> field : register(t2);
Texture2D<float4> geometry : register(t3);
cbuffer Motion : register(b1) { int2 size; int reset; int hasDepth; };
float4 vs(uint id : SV_VertexID) : SV_Position {
    return float4(float2((id<<1)&2,id&2)*float2(2,-2)+float2(-1,1),0,1);
}
int2 limit(int2 p) { return clamp(p,0,size-1); }
float mergeDepth(float4 pos:SV_Position):SV_Target {
    int3 p=int3(pos.xy,0);
    float z=frameTex.Load(p).r;
    float4 mv=geometry.Load(p);
    return z==0 && mv.w>=1 ? mv.z : z;
}
float2 packFrame(float4 pos:SV_Position):SV_Target {
    int2 p=int2(pos.xy);
    float z=hasDepth ? oldTex.Load(int3(p,0)).r : 0;
    return float2(dot(frameTex.Load(int3(p,0)).rgb,float3(.299,.587,.114)),log2(1+65535*z)/16);
}
float dist(float2 a,float2 b) { return abs(a.x-b.x)+0.4*abs(a.y-b.y); }
bool covered(float4 mv,float z) {
    return mv.w>=1 && abs(log2(1+65535*mv.z)/16-z)<.002;
}
float score(int2 p,int2 v) {
    float cost=0;
    [unroll] for(int y=-2;y<=2;y+=2) [unroll] for(int x=-2;x<=2;x+=2) {
        int2 q=limit(p+int2(x,y));
        cost+=dist(frameTex.Load(int3(q,0)).xy,oldTex.Load(int3(limit(q+v),0)).xy);
    }
    return cost + .001*dot(float2(v),sign(float2(v)));
}
float2 searchFlow(float4 pos:SV_Position):SV_Target {
    if(reset) return 0;
    int2 p=limit(int2(pos.xy)*4+2), best=0;
    float start=score(p,0), low=start;
    if(start<.018) return 0;
    [loop] for(int stride=16;stride>=1;stride>>=1) {
        int2 base=best;
        [loop] for(int j=-1;j<=1;j++) [loop] for(int i=-1;i<=1;i++) {
            if(i==0 && j==0) continue;
            int2 v=base+int2(i,j)*stride;
            float s=score(p,v);
            if(s<low) { low=s; best=v; }
        }
    }
    if(low >= min(.85,start*.94)) return 0;
    float2 left=float2(score(p,best-int2(1,0)),score(p,best-int2(0,1)));
    float2 right=float2(score(p,best+int2(1,0)),score(p,best+int2(0,1)));
    float2 delta=.5*(left-right)/max(.003,left+right-2*low);
    return float2(best)+clamp(delta,-.5,.5);
}
float2 refine(float4 pos:SV_Position):SV_Target {
    if(reset) return 0;
    int2 p=int2(pos.xy);
    float2 here=frameTex.Load(int3(p,0)).xy;
    float4 mv=geometry.Load(int3(p,0));
    if(covered(mv,here.y)) return mv.xy;
    float low=dist(here,oldTex.Load(int3(p,0)).xy)+.008;
    float2 best=0;
    int2 dir=(p&3)*2-3;
    [unroll] for(int j=0;j<2;j++) [unroll] for(int i=0;i<2;i++) {
        int2 tile=clamp((p>>2)+int2(i,j)*int2(sign(float2(dir))),0,(size-1)>>2);
        float2 v=field.Load(int3(tile,0)).xy;
        float s=dist(here,oldTex.Load(int3(limit(p+int2(round(v))),0)).xy)
            +.25*dist(here,frameTex.Load(int3(limit(tile*4+2),0)).xy);
        if(s<low) {low=s;best=v;}
    }
    return float2(best);
}
// Prefer fresh pixels where history disagrees, e.g. cuts, HUD and disocclusion.
float biasMask(float4 pos:SV_Position):SV_Target {
    int2 p=int2(pos.xy);
    int2 q=p+int2(round(field.Load(int3(p,0)).xy));
    if(reset || any(q!=limit(q))) return 1;
    float2 here=frameTex.Load(int3(p,0)).xy;
    float2 past=oldTex.Load(int3(q,0)).xy;
    float4 mv=geometry.Load(int3(p,0));
    if(covered(mv,here.y)) {
        float dz=abs((mv.w-1)-past.y);
        return max(smoothstep(.004,.024,dz),smoothstep(.035,.18,abs(here.x-past.x)));
    }
    float residual=dist(here,past);
    return smoothstep(.025,.16,residual);
}
float4 coverage(float4 pos:SV_Position):SV_Target {
    int2 p=int2(pos.xy);
    float4 mv=geometry.Load(int3(p,0));
    if(!covered(mv,frameTex.Load(int3(p,0)).y)) return 0;
    return float4(saturate(.5+mv.xy/32),1,1);
}
float4 preview(float4 pos:SV_Position):SV_Target {
    float2 v=frameTex.Load(int3(int2(pos.xy),0)).xy;
    return float4(saturate(.5+v/32),saturate(length(v)/16),1);
}
)FLOW";
