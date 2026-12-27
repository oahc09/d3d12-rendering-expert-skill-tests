// Smoke scope: one empty direct list, one real signal, bounded CPU fence wait.
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>
#include "capabilities.h"
#include <iostream>
#include <string>
using Microsoft::WRL::ComPtr;
static bool checked(HRESULT hr, const char* step) {
    if (SUCCEEDED(hr)) return true;
    std::cerr << step << ": HRESULT 0x" << std::hex << (unsigned long)hr << "\n";
    return false;
}
class UniqueEvent {
public:
    HANDLE h = CreateEventW(nullptr,FALSE,FALSE,nullptr);
    ~UniqueEvent() { if(h) CloseHandle(h); }
    UniqueEvent() = default;
    UniqueEvent(const UniqueEvent&) = delete;
    UniqueEvent& operator=(const UniqueEvent&) = delete;
};
int wmain(int argc,wchar_t** argv) {
    bool warp=false,profile=false;
    for(int i=1;i<argc;++i) {std::wstring arg(argv[i]);if(arg==L"--warp")warp=true;else if(arg==L"--profile")profile=true;else return 2;}
    ComPtr<IDXGIFactory4> factory;
    if(!checked(CreateDXGIFactory1(IID_PPV_ARGS(&factory)),"CreateDXGIFactory1")) return 1;
    ComPtr<IDXGIAdapter1> adapter;
    ComPtr<ID3D12Device> device;
    if(warp) {
        if(!checked(factory->EnumWarpAdapter(IID_PPV_ARGS(&adapter)),"EnumWarpAdapter"))return 1;
        if(!checked(D3D12CreateDevice(adapter.Get(),D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&device)),"D3D12CreateDevice(WARP)"))return 1;
    } else {
        for(UINT i=0;;++i) {
            HRESULT hr=factory->EnumAdapters1(i,adapter.ReleaseAndGetAddressOf());
            if(hr==DXGI_ERROR_NOT_FOUND) break;
            if(!checked(hr,"EnumAdapters1")) return 1;
            DXGI_ADAPTER_DESC1 desc{};
            if(!checked(adapter->GetDesc1(&desc),"GetDesc1"))return 1;
            if(desc.Flags&DXGI_ADAPTER_FLAG_SOFTWARE) continue;
            if(SUCCEEDED(D3D12CreateDevice(adapter.Get(),D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&device))))break;
        }
        if(!device) {std::cerr<<"BLOCKED: no compatible non-software adapter; no automatic WARP fallback\n";return 3;}
    }
    if(profile){printCapabilities(device.Get(),warp);return 0;}
    D3D12_COMMAND_QUEUE_DESC qd{};qd.Type=D3D12_COMMAND_LIST_TYPE_DIRECT;
    ComPtr<ID3D12CommandQueue> queue;ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<ID3D12GraphicsCommandList> list;ComPtr<ID3D12Fence> fence;
    if(!checked(device->CreateCommandQueue(&qd,IID_PPV_ARGS(&queue)),"CreateCommandQueue") ||
       !checked(device->CreateCommandAllocator(qd.Type,IID_PPV_ARGS(&allocator)),"CreateCommandAllocator") ||
       !checked(device->CreateCommandList(0,qd.Type,allocator.Get(),nullptr,IID_PPV_ARGS(&list)),"CreateCommandList") ||
       !checked(list->Close(),"Close") ||
       !checked(device->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence)),"CreateFence"))return 1;
    UniqueEvent event;
    if(!event.h) {std::cerr<<"CreateEventW failed "<<GetLastError()<<"\n"; return 1;}
    ID3D12CommandList* lists[]{list.Get()};queue->ExecuteCommandLists(1,lists);
    if(!checked(queue->Signal(fence.Get(),1),"Signal") ||
       !checked(fence->SetEventOnCompletion(1,event.h),"SetEventOnCompletion"))return 1;
    DWORD wait=WaitForSingleObject(event.h,10000);
    if(wait!=WAIT_OBJECT_0) {std::cerr<<"Fence wait incomplete: "<<wait<<"\n";return 1;}
    UINT64 completed=fence->GetCompletedValue();
    if(completed==UINT64_MAX || completed<1 || !checked(device->GetDeviceRemovedReason(),"GetDeviceRemovedReason"))return 1;
    std::cout<<"QUEUE_SMOKE_COMPLETED backend="<<(warp?"WARP":"HARDWARE")<<" submissions=1 fence=1 (no pixels tested)\n";
    return 0;
}
