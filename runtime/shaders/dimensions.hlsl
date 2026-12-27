// Small compilation fixture only; the tests do not submit this shader.
RWTexture2D<float4> chart : register(u0);
[numthreads(8,8,1)] void csMain(uint3 id:SV_DispatchThreadID) {
    uint w,h; chart.GetDimensions(w,h);
    if(id.x<w && id.y<h) chart[id.xy]=float4((id.xy+0.5)/float2(w,h),0,1);
}
