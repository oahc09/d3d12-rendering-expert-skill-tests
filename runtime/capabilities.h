#pragma once
#include <d3d12.h>
#include <iostream>
// Emit only public feature booleans; no adapter IDs, driver strings or per-device identifiers.
inline void printCapabilities(ID3D12Device* device,bool warp) {
    std::cout<<"{\"backend\":\""<<(warp?"warp":"hardware")<<"\",\"features\":{";
    bool first=true;
    auto emit=[&](const char* name,const char* query,const char* field,HRESULT result,bool available) {
        if(!first)std::cout<<",";first=false;
        std::cout<<"\""<<name<<"\":{\"query\":\""<<query<<"\",\"field\":\""<<field
                 <<"\",\"hresult\":\""<<(result==S_OK?"S_OK":(result==E_INVALIDARG?"E_INVALIDARG":"OTHER"))
                 <<"\",\"hresultCode\":"<<static_cast<long long>(result)<<",\"available\":"<<(available?"true":"false")<<"}";
    };
    D3D12_FEATURE_DATA_D3D12_OPTIONS1 wave{};
    HRESULT hr=device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS1,&wave,sizeof(wave));
    emit("WaveOps","D3D12_FEATURE_D3D12_OPTIONS1","WaveOps",hr,wave.WaveOps==TRUE);
    D3D12_FEATURE_DATA_D3D12_OPTIONS5 ray{};
    hr=device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS5,&ray,sizeof(ray));
    emit("Raytracing","D3D12_FEATURE_D3D12_OPTIONS5","RaytracingTier",hr,ray.RaytracingTier!=D3D12_RAYTRACING_TIER_NOT_SUPPORTED);
    D3D12_FEATURE_DATA_D3D12_OPTIONS7 mesh{};
    hr=device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS7,&mesh,sizeof(mesh));
    emit("MeshShader","D3D12_FEATURE_D3D12_OPTIONS7","MeshShaderTier",hr,mesh.MeshShaderTier!=D3D12_MESH_SHADER_TIER_NOT_SUPPORTED);
    D3D12_FEATURE_DATA_D3D12_OPTIONS12 barriers{};
    hr=device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS12,&barriers,sizeof(barriers));
    emit("EnhancedBarriers","D3D12_FEATURE_D3D12_OPTIONS12","EnhancedBarriersSupported",hr,barriers.EnhancedBarriersSupported==TRUE);
    std::cout<<"}}\n";
}
