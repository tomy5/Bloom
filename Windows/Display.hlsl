cbuffer Frame : register(b0) {
    float4 bounds; // inverse dimensions, formula, clock
    float4 options; // seed, fade, exposure, simulation
    float4 lowColor,midColor,highColor;
};
cbuffer Path : register(b1) { float4 orbit[385]; };
float journey(float2 p,float seconds,float phase){
    float2 dc=p*float2(1,-1)*1.65*exp2(-min(27.0,seconds/11));
    float2 delta=0;
    int m=0;
    [loop] for(int i=0;i<384;i++){
        delta=product(2*orbit[m].xy+delta,delta)+dc;
        m++;
        float2 z=orbit[m].xy+delta;
        float r=dot(z,z);
        if(r>256){
            float t=i+2-log2(0.5*log(r));
            float v=1.62*t/(1+0.012*t)+1.8*log(t)+phase*6.28;
            return (0.48+0.30*cos(v)+0.19*cos(0.459*v+1.1))*smoothstep(0,18,384-t);
        }
        if(r<dot(delta,delta)){delta=z;m=0;}
    }
    return 0;
}
Texture2D gridImage : register(t0);
Texture2D snapshot : register(t1);
SamplerState linearSampler : register(s0);
float4 vs(uint i:SV_VertexID):SV_Position {
    return float4(i==1?3:-1,i==2?3:-1,0,1);
}
float4 ps(float4 position:SV_Position):SV_Target {
    float2 uv=position.xy*bounds.xy;
    float2 p=uv-0.5;
    float ratio=bounds.y/bounds.x;
    float v=0;
    if(options.w>0){
        float2 q=p*max(float2(ratio,1/ratio),1);
        if(options.w>1)q=frac(q+0.5)-0.5;
        v=gridImage.SampleLevel(linearSampler,0.5+q,0).r;
        if(options.w==1)v*=1-smoothstep(0.45,0.5,max(abs(q.x),abs(q.y)));
    }else{
        if(bounds.z==0)v=journey(p*float2(ratio,1),bounds.w,options.x);
        else v=art(p*float2(ratio,1),int(bounds.z),bounds.w,options.x);
    }
    float3 rgb=lerp(lowColor.xyz,midColor.xyz,smoothstep(0,0.66,v));
    rgb=lerp(rgb,highColor.xyz,smoothstep(0.54,1,v));
    rgb*=options.z*(1-0.36*dot(p,p));
    rgb+=(frac(52.982*frac(dot(position.xy,float2(.06711056,.00583715))))-.5)/255;
    if(options.y<1)rgb=lerp(snapshot.SampleLevel(linearSampler,uv,0).rgb,rgb,smoothstep(0,1,options.y));
    return float4(rgb,1);
}
