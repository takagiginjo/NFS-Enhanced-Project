#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d3d11.h>
#include <reshade.hpp>
#include <cstdio>
#include <cstdint>
#include <mutex>
#include <unordered_map>
#include <atomic>
using namespace reshade::api;
extern "C" __declspec(dllexport) const char *NAME = "The Run Probe";
extern "C" __declspec(dllexport) const char *DESCRIPTION = "One-frame D3D11 draw and resource trace";
static std::mutex lock;
static std::unordered_map<uint64_t,uint32_t> hashes;
static std::atomic<bool> active{false};
static FILE *out=nullptr;
static unsigned seq=0;
static bool was=false;
static uint64_t chosen_device=0;
static uint32_t crc(const void *data,size_t n) {
 uint32_t c=~0u; auto p=static_cast<const unsigned char*>(data);
 for(size_t i=0;i<n;i++){c^=p[i];for(int j=0;j<8;j++)c=(c>>1)^(0xedb88320u & (0u-(c&1u)));}
 return ~c;
}
static void init(device *d,pipeline_layout,uint32_t n,const pipeline_subobject *s,pipeline p){
 if(d->get_api()!=device_api::d3d11)return;
 for(uint32_t i=0;i<n;i++)if(s[i].type==pipeline_subobject_type::pixel_shader && s[i].data){
 auto &v=*static_cast<const shader_desc*>(s[i].data);
 if(!v.code||!v.code_size)continue;
 auto h=crc(v.code,v.code_size);
 std::lock_guard<std::mutex> g(lock); hashes[p.handle]=h;
 }
}
static void destroy(device*,pipeline p){std::lock_guard<std::mutex> g(lock);hashes.erase(p.handle);}
static void resource_info(ID3D11View *v,const char *kind,unsigned slot){
 if(!v)return;
 ID3D11Resource *r=nullptr;v->GetResource(&r);if(!r)return;
 ID3D11Texture2D *t=nullptr;
 if(SUCCEEDED(r->QueryInterface(__uuidof(ID3D11Texture2D),reinterpret_cast<void**>(&t)))){
 D3D11_TEXTURE2D_DESC d{};t->GetDesc(&d);
 fprintf(out," %s%u=%p:%ux%u:f%u:m%u:a%u",kind,slot,(void*)r,d.Width,d.Height,(unsigned)d.Format,d.MipLevels,d.ArraySize);t->Release();
 }else fprintf(out," %s%u=%p",kind,slot,(void*)r);
 r->Release();
}
static void trace(command_list *cl,const char *kind,uint32_t count,uint32_t instances){
 if(!active.load(std::memory_order_relaxed))return;
 if(cl->get_device()->get_api()!=device_api::d3d11)return;
 std::lock_guard<std::mutex> g(lock);
 if(!out||cl->get_device()->get_native()!=chosen_device||seq>=20000)return;
 auto ctx=reinterpret_cast<ID3D11DeviceContext*>(static_cast<uintptr_t>(cl->get_native()));
 if(!ctx)return;
 ID3D11PixelShader *ps=nullptr;ctx->PSGetShader(&ps,nullptr,nullptr);
 uint64_t handle=reinterpret_cast<uintptr_t>(ps);
 auto it=hashes.find(handle);
 fprintf(out,"%05u %s n=%u inst=%u ps=%08X handle=%p ctx=%p",++seq,kind,count,instances,it==hashes.end()?0:it->second,(void*)ps,(void*)ctx);
 if(ps)ps->Release();
 ID3D11RenderTargetView *rt[8]{};ID3D11DepthStencilView *ds=nullptr;
 ctx->OMGetRenderTargets(8,rt,&ds);
 for(unsigned i=0;i<8;i++)if(rt[i]){resource_info(rt[i],"RT",i);rt[i]->Release();}
 if(ds){resource_info(ds,"DS",0);ds->Release();}
 ID3D11ShaderResourceView *srv[16]{};ctx->PSGetShaderResources(0,16,srv);
 for(unsigned i=0;i<16;i++)if(srv[i]){resource_info(srv[i],"T",i);srv[i]->Release();}
 ID3D11Buffer *cb[14]{};ctx->PSGetConstantBuffers(0,14,cb);
 for(unsigned i=0;i<14;i++)if(cb[i]){D3D11_BUFFER_DESC d{};cb[i]->GetDesc(&d);fprintf(out," B%u=%p:%u",i,(void*)cb[i],d.ByteWidth);cb[i]->Release();}
 fprintf(out,"\n");
}
static bool draw(command_list *c,uint32_t n,uint32_t i,uint32_t,uint32_t){trace(c,"DRAW",n,i);return false;}
static bool indexed(command_list *c,uint32_t n,uint32_t i,uint32_t,int32_t,uint32_t){trace(c,"INDEX",n,i);return false;}
static void present(command_queue *q,swapchain *s,const rect*,const rect*,uint32_t,const rect*){
 if(q->get_device()->get_api()!=device_api::d3d11)return;
 auto d=s->get_device()->get_resource_desc(s->get_current_back_buffer());
 if(d.texture.width<640||d.texture.height<360)return;
 std::lock_guard<std::mutex> g(lock);
 if(out && chosen_device==q->get_device()->get_native()){
 active=false;fprintf(out,"END draws=%u%s\n",seq,seq>=20000?" TRUNCATED":"");fclose(out);out=nullptr;
 reshade::log::message(reshade::log::level::info,"The Run Probe: frame trace complete");
 }
 bool pressed=(GetAsyncKeyState(VK_F9)&0x8000)!=0;
 if(pressed&&!was&&!out){
 SYSTEMTIME time{};GetLocalTime(&time);char path[128]{};
 sprintf_s(path,"TheRunProbe-%04u%02u%02u-%02u%02u%02u-%03u.log",time.wYear,time.wMonth,time.wDay,time.wHour,time.wMinute,time.wSecond,time.wMilliseconds);
 if(fopen_s(&out,path,"w")==0){chosen_device=q->get_device()->get_native();seq=0;fprintf(out,"The Run Probe v0.1 | CRC32 observed pixel shader | %ux%u | backbuffer=%llX\n",d.texture.width,d.texture.height,(unsigned long long)s->get_current_back_buffer().handle);active=true;}
 }
 was=pressed;
}
BOOL APIENTRY DllMain(HMODULE m,DWORD reason,LPVOID){
 if(reason==DLL_PROCESS_ATTACH){
 if(!reshade::register_addon(m))return FALSE;
 reshade::register_event<reshade::addon_event::init_pipeline>(init);
 reshade::register_event<reshade::addon_event::destroy_pipeline>(destroy);
 reshade::register_event<reshade::addon_event::draw>(draw);
 reshade::register_event<reshade::addon_event::draw_indexed>(indexed);
 reshade::register_event<reshade::addon_event::present>(present);
 }else if(reason==DLL_PROCESS_DETACH){
 reshade::unregister_addon(m);
 }
 return TRUE;
}
