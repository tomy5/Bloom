#include <metal_stdlib>
using namespace metal;
// FIELDS
float2 mul(float2 a,float2 b) {
    return float2(a.x*b.x-a.y*b.y,a.x*b.y+a.y*b.x);
}
kernel void field(texture2d<float,access::write> out [[texture(0)]],
                  device const float2 *ref [[buffer(0)]],
                  constant float4 &cfg [[buffer(1)]], uint2 id [[thread_position_in_grid]]) {
    float2 size=float2(out.get_width(),out.get_height());
    id.y+=uint(cfg.w);
    float2 dc=(float2(id)+0.5-size*0.5)*float2(cfg.x,-cfg.x)/size.y;
    float2 delta=0;
    int m=0;
    float shade=0;
    for (int i=0;i<int(cfg.y);++i) {
        delta=mul(2*ref[m]+delta,delta)+dc;
        float2 z=ref[++m]+delta;
        float r=dot(z,z);
        if (r>256) {
            float t=float(i)+2-log2(0.5*log(r));
            float v=1.62*t/(1+0.012*t)+1.8*log(t)+cfg.z;
            shade=(0.48+0.30*cos(v)+0.19*cos(0.459*v+1.1))*smoothstep(0.f,18.f,cfg.y-t);
            break;
        }
        if (r<dot(delta,delta)) { delta=z; m=0; }
    }
    out.write(float4(shade),id);
}

vertex float4 triangle(uint i [[vertex_id]]) {
    return float4(i==1?3.f:-1.f,i==2?3.f:-1.f,0,1);
}
struct Frame { float4 view, motion, low, mid, high, extra, style; };
fragment float4 color(float4 pos [[position]], texture2d<float> a [[texture(0)]],
                      texture2d<float> b [[texture(1)]],texture2d<float> previous [[texture(2)]],constant Frame &f [[buffer(0)]]) {
    constexpr sampler s(coord::normalized,filter::linear,address::clamp_to_edge);
    float2 uv=pos.xy*f.view.xy-0.5+f.motion.xy;
    float2 q=uv;
    float x=a.sample(s,0.5+q*f.view.z).r, y=b.sample(s,0.5+q*f.view.w).r;
    float v=mix(x,y,f.motion.z);
    float3 rgb=0;
    if(f.style.x==0)
        rgb=mandelColor(v,f.style.y,f.style.w,f.low.xyz,f.mid.xyz,f.high.xyz);
    if(f.style.x==1)
        rgb=juliaColor(x,f.style.y,f.style.z,f.style.w,f.low.xyz,f.mid.xyz,f.high.xyz);
    if(f.style.x==4)
        rgb=newtonColor(a.sample(s,uv+0.5).rgb,f.style.w,f.low.xyz,f.mid.xyz,f.high.xyz);
    float noise=fract(52.982*fract(dot(pos.xy,float2(.06711056,.00583715))))-.5;
    rgb*=f.extra.x;
    float3 result=rgb*(1-0.36*dot(uv,uv))+noise/255;
    if(f.extra.y<1)result=mix(previous.sample(s,pos.xy*f.view.xy).rgb,result,smoothstep(0.f,1.f,f.extra.y));
    return float4(result,1);
}

kernel void sceneField(texture2d<float,access::write> image [[texture(0)]],
                       constant float4 &cfg [[buffer(0)]],uint2 id [[thread_position_in_grid]]) {
    float2 size=float2(image.get_width(),image.get_height());
    float2 p=(float2(id)+0.5-size*0.5)/size.y;
    if(cfg.x==1){
        image.write(float4(juliaFiltered(p,size.x/size.y,1.f/size.y,cfg.y,cfg.z)),id);
        return;
    }
    image.write(float4(newtonFiltered(p,cfg.y,cfg.z,1.f/size.y),1.f),id);
}
