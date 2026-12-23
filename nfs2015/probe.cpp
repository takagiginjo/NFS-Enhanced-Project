#include <windows.h>
#include <d3d11.h>
#include <reshade.hpp>
#include <cstdio>
#include <atomic>
#include <wrl/client.h>
using namespace reshade::api;
using Microsoft::WRL::ComPtr;
static std::atomic<bool> active{false};
static bool key=false;
static char file[MAX_PATH];
static thread_local unsigned countDraw;
static void sample(command_list* l,unsigned n){
 if(!active||countDraw>=6000||l->get_device()->get_api()!=device_api::d3d11)return;
 auto c=reinterpret_cast<ID3D11DeviceContext*>(l->get_native());
 if(c->GetType()!=D3D11_DEVICE_CONTEXT_IMMEDIATE)return;
 FILE* f=fopen(file,"a");if(!f)return;
 ComPtr<ID3D11PixelShader> ps;c->PSGetShader(ps.GetAddressOf(),nullptr,nullptr);
 fprintf(f,"%u n=%u PS=%p ",++countDraw,n,ps.Get());
 auto dump=[&](ID3D11View* v,const char* name,int i){
 if(!v)return;ComPtr<ID3D11Resource> r;v->GetResource(r.GetAddressOf());
 ComPtr<ID3D11Texture2D> t;if(SUCCEEDED(r.As(&t))){D3D11_TEXTURE2D_DESC d;t->GetDesc(&d);
 fprintf(f,"%s%d=%p:%ux%u:F%u ",name,i,t.Get(),d.Width,d.Height,unsigned(d.Format));}v->Release();};
 ID3D11RenderTargetView* rt[8]={};ID3D11DepthStencilView* ds=nullptr;
 c->OMGetRenderTargets(8,rt,&ds);for(int i=0;i<8;i++)dump(rt[i],"RT",i);dump(ds,"D",0);
 ID3D11ShaderResourceView* sr[24]={};c->PSGetShaderResources(0,24,sr);for(int i=0;i<24;i++)dump(sr[i],"S",i);
 fputc(10,f);fclose(f);
}
static bool draw(command_list*l,unsigned n,unsigned,unsigned,unsigned){sample(l,n);return false;}
static bool indexed(command_list*l,unsigned n,unsigned,unsigned,int,unsigned){sample(l,n);return false;}
static void present(command_queue*,swapchain*,const rect*,const rect*,uint32_t,const rect*){
 active=false;bool down=(GetAsyncKeyState(VK_F8)&0x8000)!=0;
 if(down&&!key){countDraw=0;FILE*f=fopen(file,"a");if(f){fprintf(f,"--- F8 frame ---\n");fclose(f);active=true;}}key=down;
}
BOOL WINAPI DllMain(HMODULE h,DWORD why,LPVOID){
 if(why==DLL_PROCESS_ATTACH){if(!reshade::register_addon(h))return FALSE;
 GetModuleFileNameA(h,file,MAX_PATH);auto p=strrchr(file,92);if(p)strcpy_s(p+1,MAX_PATH-(p+1-file),"NFS2015-Probe.log");
 reshade::register_event<reshade::addon_event::draw>(draw);
 reshade::register_event<reshade::addon_event::draw_indexed>(indexed);
 reshade::register_event<reshade::addon_event::present>(present);}
 if(why==DLL_PROCESS_DETACH)reshade::unregister_addon(h);return TRUE;}
