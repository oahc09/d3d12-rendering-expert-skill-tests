#include "common.hlsli"
struct Varying { float4 pos:SV_Position; float2 uv:TEXCOORD0; };
Varying vsMain(uint i:SV_VertexID) {
    const float2 points[3]={float2(-0.7,-0.7),float2(0,0.7),float2(0.7,-0.7)};
    Varying o; o.pos=float4(points[i],0,1); o.uv=o.pos.xy*0.5+0.5; return o;
}
float4 psMain(Varying i):SV_Target { return float4(Tone(i.uv),1); }
