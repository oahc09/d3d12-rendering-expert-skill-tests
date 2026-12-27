// Normal rendering fixture: resizeable flip-model HWND, per-buffer allocator/fence, no readback.
#include <windows.h>
#include <dxgi1_6.h>
#include <d3d12.h>
#include <wrl/client.h>
#include <array>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
using Microsoft::WRL::ComPtr;
namespace {
constexpr UINT count=2;
void check(HRESULT hr,const char* why) {
    if(FAILED(hr)) { std::cerr<<why<<": 0x"<<std::hex<<static_cast<unsigned long>(hr)<<"\n"; throw std::runtime_error(why); }
}
struct Event { HANDLE h=CreateEventW(nullptr,FALSE,FALSE,nullptr);~Event(){if(h)CloseHandle(h);} };
struct Slot {ComPtr<ID3D12Resource> texture; ComPtr<ID3D12CommandAllocator> allocator; UINT64 completion=0;};
class WindowRenderer {
  public:
    WindowRenderer(HWND window,bool warp):wnd(window) {
        if(!event.h)throw std::runtime_error("CreateEvent");
        check(CreateDXGIFactory1(IID_PPV_ARGS(&factory)),"DXGI factory");
        ComPtr<IDXGIAdapter1> a;
        if(warp){
            check(factory->EnumWarpAdapter(IID_PPV_ARGS(&a)),"WARP adapter");
            check(D3D12CreateDevice(a.Get(),D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&dev)),"WARP device");
        }else{
            for(UINT i=0;;++i){
                HRESULT hr=factory->EnumAdapters1(i,a.ReleaseAndGetAddressOf());if(hr==DXGI_ERROR_NOT_FOUND)break;
                check(hr,"EnumAdapters1");DXGI_ADAPTER_DESC1 d{};check(a->GetDesc1(&d),"GetDesc1");
                if(!(d.Flags&DXGI_ADAPTER_FLAG_SOFTWARE)&&SUCCEEDED(D3D12CreateDevice(a.Get(),D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&dev)))) break;
            }
            if(!dev)throw std::runtime_error("BLOCKED: no hardware adapter");
        }
        D3D12_COMMAND_QUEUE_DESC q{};q.Type=D3D12_COMMAND_LIST_TYPE_DIRECT;
        check(dev->CreateCommandQueue(&q,IID_PPV_ARGS(&queue)),"CreateCommandQueue");
        RECT rc{};if(!GetClientRect(wnd,&rc))throw std::runtime_error("GetClientRect");
        width=rc.right-rc.left;height=rc.bottom-rc.top;
        DXGI_SWAP_CHAIN_DESC1 sc{};sc.Width=width;sc.Height=height;sc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
        sc.SampleDesc.Count=1;sc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;sc.BufferCount=count;sc.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
        ComPtr<IDXGISwapChain1> first;
        check(factory->CreateSwapChainForHwnd(queue.Get(),wnd,&sc,nullptr,nullptr,&first),"CreateSwapChainForHwnd");
        check(first.As(&chain),"SwapChain3");check(factory->MakeWindowAssociation(wnd,DXGI_MWA_NO_ALT_ENTER),"MakeWindowAssociation");
        D3D12_DESCRIPTOR_HEAP_DESC hd{};hd.Type=D3D12_DESCRIPTOR_HEAP_TYPE_RTV;hd.NumDescriptors=count;
        check(dev->CreateDescriptorHeap(&hd,IID_PPV_ARGS(&heap)),"CreateDescriptorHeap");
        stride=dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
        for(auto& s:slots)check(dev->CreateCommandAllocator(q.Type,IID_PPV_ARGS(&s.allocator)),"CreateCommandAllocator");
        check(dev->CreateCommandList(0,q.Type,slots[0].allocator.Get(),nullptr,IID_PPV_ARGS(&list)),"CreateCommandList");
        check(list->Close(),"Close initial");check(dev->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence)),"CreateFence");
        surfaces();
    }
    void finish(){wait(signal());}
    bool draw() {
        RECT rc{};if(!GetClientRect(wnd,&rc))throw std::runtime_error("GetClientRect");
        UINT w=UINT(rc.right-rc.left),h=UINT(rc.bottom-rc.top);
        if(!w||!h||IsIconic(wnd)){Sleep(20);return false;}
        if(w!=width||h!=height){
            finish();
            for(auto& s:slots){s.texture.Reset();s.completion=0;}
            check(chain->ResizeBuffers(count,w,h,DXGI_FORMAT_R8G8B8A8_UNORM,0),"ResizeBuffers");
            width=w;height=h;surfaces();
        }
        if(occluded){
            HRESULT hr=chain->Present(0,DXGI_PRESENT_TEST);if(hr==DXGI_STATUS_OCCLUDED){Sleep(20);return false;}
            check(hr,"Present(TEST)");occluded=false;
        }
        UINT idx=chain->GetCurrentBackBufferIndex();
        auto& s=slots.at(idx);wait(s.completion);
        check(s.allocator->Reset(),"Reset allocator");check(list->Reset(s.allocator.Get(),nullptr),"Reset list");
        D3D12_RESOURCE_BARRIER b{};b.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;b.Transition.pResource=s.texture.Get();
        b.Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;b.Transition.StateBefore=D3D12_RESOURCE_STATE_PRESENT;b.Transition.StateAfter=D3D12_RESOURCE_STATE_RENDER_TARGET;
        list->ResourceBarrier(1,&b);const float color[4]={0.055f,0.23f,0.525f,1.f};
        list->ClearRenderTargetView(rtv(idx),color,0,nullptr);
        b.Transition.StateBefore=D3D12_RESOURCE_STATE_RENDER_TARGET;b.Transition.StateAfter=D3D12_RESOURCE_STATE_PRESENT;
        list->ResourceBarrier(1,&b);check(list->Close(),"Close");
        ID3D12CommandList* lists[]{list.Get()};queue->ExecuteCommandLists(1,lists);HRESULT presented=chain->Present(1,0);
        check(presented,"Present");s.completion=signal();occluded=(presented==DXGI_STATUS_OCCLUDED);
        return !occluded;
    }
  private:
    HWND wnd;Event event;UINT width=0,height=0,stride=0;UINT64 next=0;bool occluded=false;
    ComPtr<IDXGIFactory4>factory;ComPtr<ID3D12Device>dev;ComPtr<ID3D12CommandQueue>queue;ComPtr<IDXGISwapChain3>chain;
    ComPtr<ID3D12DescriptorHeap>heap;std::array<Slot,count>slots;ComPtr<ID3D12GraphicsCommandList>list;ComPtr<ID3D12Fence>fence;
    D3D12_CPU_DESCRIPTOR_HANDLE rtv(UINT i){auto p=heap->GetCPUDescriptorHandleForHeapStart();p.ptr+=SIZE_T(i)*stride;return p;}
    void surfaces(){for(UINT i=0;i<count;++i){check(chain->GetBuffer(i,IID_PPV_ARGS(&slots[i].texture)),"GetBuffer");dev->CreateRenderTargetView(slots[i].texture.Get(),nullptr,rtv(i));}}
    UINT64 signal(){UINT64 v=++next;check(queue->Signal(fence.Get(),v),"Signal");return v;}
    void wait(UINT64 v){
        if(!v)return;
        UINT64 done=fence->GetCompletedValue();
        if(done==UINT64_MAX)throw std::runtime_error("device removed");
        if(done>=v)return;
        check(fence->SetEventOnCompletion(v,event.h),"SetEventOnCompletion");
        if(WaitForSingleObject(event.h,10000)!=WAIT_OBJECT_0)throw std::runtime_error("fence timeout");
        done=fence->GetCompletedValue();if(done==UINT64_MAX||done<v)throw std::runtime_error("incomplete fence");
    }
};
LRESULT CALLBACK proc(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
    if(msg==WM_CLOSE){PostQuitMessage(0);return 0;}return DefWindowProcW(w,msg,wp,lp);
}
}
int wmain(int argc,wchar_t** argv) {
    bool warp=argc==2&&std::wstring(argv[1])==L"--warp";if(argc!=1&&!warp)return 2;
    HINSTANCE app=GetModuleHandleW(nullptr);WNDCLASSW cls{};cls.hInstance=app;cls.lpfnWndProc=proc;cls.lpszClassName=L"D3D12ClearFixture";
    if(!RegisterClassW(&cls))return 1;
    HWND wnd=CreateWindowExW(0,cls.lpszClassName,L"D3D12 clear fixture",WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,CW_USEDEFAULT,640,360,nullptr,nullptr,app,nullptr);
    if(!wnd)return 1;
    int result=0;
    try{
        WindowRenderer r(wnd,warp);ShowWindow(wnd,SW_SHOW);
        unsigned displayed=0;bool quit=false;const auto start=GetTickCount64();
        while(!quit&&displayed<120&&GetTickCount64()-start<60000){
            MSG m{};while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){if(m.message==WM_QUIT){quit=true;break;}TranslateMessage(&m);DispatchMessageW(&m);}
            if(!quit&&r.draw())++displayed;
        }
        r.finish();std::cout<<"presented="<<displayed<<" backend="<<(warp?"WARP":"HARDWARE")<<" pixelValidation=NOT_RUN\n";
        if(displayed<120)result=3;
    }catch(const std::exception& err){std::cerr<<err.what()<<"\n";result=1;}
    DestroyWindow(wnd);UnregisterClassW(cls.lpszClassName,app);return result;
}
