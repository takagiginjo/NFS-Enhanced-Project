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
#include <vector>
#include <cstring>
using namespace reshade::api;
extern "C" __declspec(dllexport) const char *NAME = "The Run Probe";
extern "C" __declspec(dllexport) const char *DESCRIPTION = "One-frame D3D11 draw and resource trace";
static std::mutex lock;
static std::unordered_map<uint64_t,uint32_t> hashes;
static std::atomic<bool> active{false};
static FILE *out=nullptr;
static unsigned seq=0;
static bool was=false;
static bool was10=false, detailed=false;
static char prefix[128]{};
static std::unordered_map<uint32_t,std::vector<unsigned char>> bytecodes;
static bool dumpedFinal=false, dumpedGbuffer=false;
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
 if(h==0xAA4E5E89u || h==0x9DAC429Bu || h==0x18B3096Du || h==0xB4215F8Bu){ auto q=static_cast<const unsigned char*>(v.code); bytecodes[h]=std::vector<unsigned char>(q,q+v.code_size); }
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
static void save_data(const char *tag,const void *data,size_t size){
 char path[256]{};sprintf_s(path,"%s-%s.bin",prefix,tag);FILE *f=nullptr;
 if(fopen_s(&f,path,"wb")==0){fwrite(data,1,size,f);fclose(f);}
}
static void dump_buffer(ID3D11DeviceContext *ctx,ID3D11Buffer *buf,const char *tag){
 if(!buf || ctx->GetType()!=D3D11_DEVICE_CONTEXT_IMMEDIATE)return;
 D3D11_BUFFER_DESC d{};buf->GetDesc(&d);if(d.ByteWidth>65536)return;
 ID3D11Device *dev=nullptr;ctx->GetDevice(&dev);
 D3D11_BUFFER_DESC sd{};sd.ByteWidth=d.ByteWidth;sd.Usage=D3D11_USAGE_STAGING;sd.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
 ID3D11Buffer *st=nullptr;
 if(SUCCEEDED(dev->CreateBuffer(&sd,nullptr,&st))){
 ctx->CopyResource(st,buf);D3D11_MAPPED_SUBRESOURCE m{};
 if(SUCCEEDED(ctx->Map(st,0,D3D11_MAP_READ,0,&m))){save_data(tag,m.pData,d.ByteWidth);ctx->Unmap(st,0);}st->Release();
 }dev->Release();
}
static void dump_texture(ID3D11DeviceContext *ctx,ID3D11View *view,const char *tag){
 if(!view||ctx->GetType()!=D3D11_DEVICE_CONTEXT_IMMEDIATE)return;
 ID3D11Resource *r=nullptr;view->GetResource(&r);if(!r)return;
 ID3D11Texture2D *tex=nullptr;if(FAILED(r->QueryInterface(__uuidof(ID3D11Texture2D),reinterpret_cast<void**>(&tex)))){r->Release();return;}
 D3D11_TEXTURE2D_DESC d{};tex->GetDesc(&d);
 if(d.Width<=4096&&d.Height<=4096&&d.ArraySize==1&&d.MipLevels==1&&d.SampleDesc.Count==1){
 unsigned bpp=(d.Format==DXGI_FORMAT_R16G16B16A16_FLOAT)?8:4;
 if(d.Format==DXGI_FORMAT_R8G8B8A8_UNORM||d.Format==DXGI_FORMAT_R8G8B8A8_TYPELESS||d.Format==DXGI_FORMAT_R24G8_TYPELESS||d.Format==DXGI_FORMAT_R16G16B16A16_FLOAT){
 ID3D11Device *dev=nullptr;ctx->GetDevice(&dev);
 auto sd=d;sd.Usage=D3D11_USAGE_STAGING;sd.BindFlags=0;sd.CPUAccessFlags=D3D11_CPU_ACCESS_READ;sd.MiscFlags=0;
 ID3D11Texture2D *st=nullptr;
 if(SUCCEEDED(dev->CreateTexture2D(&sd,nullptr,&st))){
 ctx->CopyResource(st,tex);D3D11_MAPPED_SUBRESOURCE m{};
 if(SUCCEEDED(ctx->Map(st,0,D3D11_MAP_READ,0,&m))){
 char path[256]{};sprintf_s(path,"%s-%s-%ux%u-f%u.raw",prefix,tag,d.Width,d.Height,(unsigned)d.Format);FILE *f=nullptr;
 if(fopen_s(&f,path,"wb")==0){for(unsigned y=0;y<d.Height;y++)fwrite(static_cast<const unsigned char*>(m.pData)+y*m.RowPitch,1,d.Width*bpp,f);fclose(f);}
 ctx->Unmap(st,0);}st->Release();}dev->Release();
 }}
 tex->Release();r->Release();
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
 uint32_t hash=it==hashes.end()?0:it->second;
 if(ps)ps->Release();
 ID3D11RenderTargetView *rt[8]{};ID3D11DepthStencilView *ds=nullptr;
 ctx->OMGetRenderTargets(8,rt,&ds);
 for(unsigned i=0;i<8;i++)if(rt[i]){resource_info(rt[i],"RT",i);rt[i]->Release();}
 if(ds){resource_info(ds,"DS",0);ds->Release();}
 ID3D11ShaderResourceView *srv[16]{};ctx->PSGetShaderResources(0,16,srv);
 for(unsigned i=0;i<16;i++)if(srv[i]){resource_info(srv[i],"T",i);}
 if(detailed && hash==0xAA4E5E89u && !dumpedFinal){dumpedFinal=true;dump_texture(ctx,srv[0],"final-scene");}
 // Identify a full-resolution deferred input set by four known RGBA8 resources plus depth, not process addresses.
 if(detailed && !dumpedGbuffer && count==6){
 unsigned full=0;bool depth=false;
 for(unsigned i=0;i<16;i++)if(srv[i]){ID3D11Resource *r=nullptr;srv[i]->GetResource(&r);ID3D11Texture2D *t=nullptr;if(r&&SUCCEEDED(r->QueryInterface(__uuidof(ID3D11Texture2D),reinterpret_cast<void**>(&t)))){D3D11_TEXTURE2D_DESC d{};t->GetDesc(&d);if(d.Width>=1280&&d.Height>=720){if(d.Format==DXGI_FORMAT_R8G8B8A8_UNORM)full++;if(d.Format==DXGI_FORMAT_R24G8_TYPELESS)depth=true;}t->Release();}if(r)r->Release();}
 if(full>=3&&depth){dumpedGbuffer=true;for(unsigned i=0;i<16;i++)if(srv[i]){char tag[32];sprintf_s(tag,"gbuffer-T%u",i);dump_texture(ctx,srv[i],tag);}}
 }
 for(auto v:srv)if(v)v->Release();
 ID3D11Buffer *cb[14]{};ctx->PSGetConstantBuffers(0,14,cb);
 for(unsigned i=0;i<14;i++)if(cb[i]){D3D11_BUFFER_DESC d{};cb[i]->GetDesc(&d);fprintf(out," B%u=%p:%u",i,(void*)cb[i],d.ByteWidth);if(detailed && hash==0xAA4E5E89u && i<3){char tag[32];sprintf_s(tag,"final-B%u",i);dump_buffer(ctx,cb[i],tag);}cb[i]->Release();}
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
 bool p10=(GetAsyncKeyState(VK_F10)&0x8000)!=0;
 if(((pressed&&!was)||(p10&&!was10))&&!out){
 detailed=p10;dumpedFinal=false;dumpedGbuffer=false;
 SYSTEMTIME time{};GetLocalTime(&time);char path[128]{};
 sprintf_s(path,"TheRunProbe-%04u%02u%02u-%02u%02u%02u-%03u.log",time.wYear,time.wMonth,time.wDay,time.wHour,time.wMinute,time.wSecond,time.wMilliseconds);
 strcpy_s(prefix,path);prefix[strlen(prefix)-4]=0;
 if(fopen_s(&out,path,"w")==0){if(detailed){for(auto &v:bytecodes){char tag[32];sprintf_s(tag,"PS-%08X",v.first);save_data(tag,v.second.data(),v.second.size());}}chosen_device=q->get_device()->get_native();seq=0;fprintf(out,"The Run Probe v0.2 | CRC32 observed pixel shader | %ux%u | backbuffer=%llX\n",d.texture.width,d.texture.height,(unsigned long long)s->get_current_back_buffer().handle);active=true;}
 }
 was=pressed;was10=p10;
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
