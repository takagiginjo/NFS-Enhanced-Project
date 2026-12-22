#include <atomic>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d3d11.h>
#include <d3d11_1.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <imgui.h>
#include <reshade.hpp>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <mutex>
#include <unordered_map>
#include "deps/ngx/include/nvsdk_ngx.h"
#include "deps/ngx/include/nvsdk_ngx_helpers.h"
#pragma comment(lib,"../rivals-enhanced/deps/ngx/lib/Windows_x86_64/x64/nvsdk_ngx_s.lib")
#include "blur_shader.hpp"
#include "tone_shader.hpp"
#include "dlaa_motion.hpp"

using namespace reshade::api;
using Microsoft::WRL::ComPtr;
using Event=reshade::addon_event;
namespace {
constexpr char section[]="NFSRivalsEnhanced";
enum Kind {none,generator,consumer,tonemap,fxaa};
enum Mode {original,off,vector_blur,velocity_view,mask_view};
struct Controls {
    float strength,maxPixels,sampleCount,mode,nativeMask,autoFlow,depthReject,haveDepth;
    float shutterSoftness,lengthScale,unused0,unused1,fogDensity,fogStart,fogTint,padding; float profile[4]; float temporal[4];
};
static_assert(sizeof(Controls)==96);
struct ToneControls { float exposureEV,contrast,shadows,highlights,saturation,gamma,warmth,chromaticPixels;
    float shoulder,displayEncoded,pad0,pad1,vignette,radiusV,reserved0,reserved1; };
static_assert(sizeof(ToneControls)==64);
struct Resources {
 ComPtr<ID3D11Texture2D> aoTex;
 ComPtr<ID3D11RenderTargetView> aoRT;
 ComPtr<ID3D11ShaderResourceView> aoView;
 UINT aw=0,ah=0;
    ComPtr<ID3D11Texture2D> depthCopy;
    ComPtr<ID3D11ShaderResourceView> depthCopyView;
    UINT depthW=0,depthH=0;
    DXGI_FORMAT depthFormat=DXGI_FORMAT_UNKNOWN;
    ComPtr<ID3D11PixelShader> shader;
    ComPtr<ID3D11Buffer> cb;
    bool attempted=false;
    bool toneAttempted=false;
    bool gradedThisFrame=false;
    ComPtr<ID3D11PixelShader> toneShader;
    ComPtr<ID3D11Buffer> toneCB;
    ComPtr<ID3D11Texture2D> toneTexture;
    ComPtr<ID3D11RenderTargetView> toneRTV;
    ComPtr<ID3D11ShaderResourceView> toneSRV;
    UINT toneWidth=0,toneHeight=0;
};
struct Capture {
    ComPtr<ID3D11ShaderResourceView> depth;
    ComPtr<ID3D11Resource> velocity;
};
std::recursive_mutex mutex;
std::unordered_map<uint64_t,Kind> known;
std::unordered_map<command_list*,Kind> bound;
std::unordered_map<command_list*,Capture> captured;
std::unordered_map<device*,Resources> resources;
const ULONGLONG hybridStart=GetTickCount64();
int hybridDelay=20, inquiryLeft=0; bool hybridAuto=true, hybridManual=false;
bool ngxRequest=true; bool inverted=false;
char ngxStatus[160]="Not tested";
ID3D11Device* ngxDevice=nullptr;

bool tryAA=true,resetAA=true;
float aaScale=-1;
unsigned long long aaFrames=0;
char aaMsg[128]="Idle";
struct HybridDlaaFrame {
 UINT width,height,frame,cameraCut,reversedZ;
 float jitterX,jitterY,reproj[16];
};
static_assert(sizeof(HybridDlaaFrame)==92);
bool nativeMV=true, jitterEnabled=true;
bool smaaCoexist=true,taaProofTint=false,taaVelocityFallback=true;
unsigned long long taaFallbackFrames=0;
unsigned long long taaAttempts=0,taaPresentTicks=0;
char lastTaaBlock[128]="";
unsigned jitterTrace=24;
int ngxMode=1;
bool zeroMotion027=false, adjustMV027=true;
float jitterStrength=.50f;
float vehicleHistoryStrength=1.f;
int velocitySource031=1;
float nativeScale031=-1.f;
float taaCarJitter=1.f,taaCarClamp=0.f;
int dlaaOutputMode=0;
int temporalMethod=1; // 0 DLAA, 1 custom TAA
float taaFeedback=.88f;
int taaResolveMode=2;
float taaEdgeAA=.35f,taaReject=.65f,taaCompensation=.15f,taaSpecular=.50f;
bool taaInvertJitter=false;
bool bridgeRequested=false;
unsigned long long nativeEvaluations=0;
float lastJitterX=0,lastJitterY=0;
char motionStatus[120]="Waiting for native camera bridge";
using FrameFn=int(*)(HybridDlaaFrame*);
using RequestFn=void(*)(float);
template<class T> T proxyFn(const char* name){
 for(auto module:{L"dinput8.dll",L"RivalsUnleashed.asi"}){auto handle=GetModuleHandleW(module);if(handle){auto fn=GetProcAddress(handle,name);if(fn)return reinterpret_cast<T>(fn);}}
 return nullptr;
}
void updateBridge(bool enabled){
 auto request=proxyFn<RequestFn>("RivalsHybridDlaaRequest");
 bridgeRequested=request&&enabled&&nativeMV;
 if(request)request(bridgeRequested?(smaaCoexist?2.f:(jitterEnabled&&nativeEvaluations>0?jitterStrength:0.f)):-1.f);
}
struct AaLab {
 NVSDK_NGX_Handle* h=nullptr;
 NVSDK_NGX_Parameter* p=nullptr;
 ComPtr<ID3D11DeviceContext1> c;
 ComPtr<ID3DDeviceContextState> state;
 ComPtr<ID3D11Texture2D> out,mv,history;
 ComPtr<ID3D11Device> owner;
 ComPtr<ID3D11ShaderResourceView> mvView,historyView;
 ComPtr<ID3D11UnorderedAccessView> outUav;
 ComPtr<ID3D11ComputeShader> taaCS;
 ComPtr<ID3D11SamplerState> taaSampler;
 ComPtr<ID3D11Buffer> taaCB;
 bool lastTaa=false;
 ComPtr<ID3D11ShaderResourceView> view;
 ComPtr<ID3D11UnorderedAccessView> u;
 ComPtr<ID3D11ComputeShader> cs,fpCS;
 ComPtr<ID3D11Buffer> fpCB;
 bool lastNative=false,depthReversed=false; UINT lastFrame=0;
 unsigned long long lastTaaPresent=0;
 UINT w=0,y=0;
 void clear(){if(h)NVSDK_NGX_D3D11_ReleaseFeature(h);if(p)NVSDK_NGX_D3D11_DestroyParameters(p);*this=AaLab{};resetAA=true;}
 bool fail(const char* stage,unsigned rc=0){sprintf_s(aaMsg,"%s failed %08X",stage,rc);reshade::log::message(reshade::log::level::warning,aaMsg);tryAA=false;return false;}
 bool run(ID3D11DeviceContext* ctx,ID3D11Resource* rgb,ID3D11Resource* z,ID3D11ShaderResourceView* depthView,ID3D11ShaderResourceView* vel,ID3D11ShaderResourceView* sceneView,UINT W,UINT H,const HybridDlaaFrame* frame){
 const bool taa=temporalMethod==1;
 if((!taa&&!ngxDevice)||ctx->GetType()!=D3D11_DEVICE_CONTEXT_IMMEDIATE)return false;
 ComPtr<ID3D11Device> base;ctx->GetDevice(&base);if(!taa&&base.Get()!=ngxDevice)return fail("device mismatch");
 ComPtr<ID3D11Buffer> b;ctx->PSGetConstantBuffers(0,1,&b);if(!b)return fail("b0");
 const bool useNative=frame&&frame->width==W&&frame->height==H;
 const bool reverse=useNative?frame->reversedZ!=0:inverted;
 const bool fallbackTaa=taa&&!useNative&&smaaCoexist&&taaVelocityFallback;
 if(taa&&((!useNative&&!fallbackTaa)||!depthView||!sceneView||!vel)){strcpy_s(aaMsg,"TAA waiting for validated camera/velocity/depth");resetAA=true;return false;}
 if(!taa&&bridgeRequested&&(jitterEnabled||smaaCoexist)&&nativeEvaluations>0&&!useNative){strcpy_s(aaMsg,"Jitter enabled but native frame unavailable");resetAA=true;return false;}
 if(state&&(reverse!=depthReversed||lastTaa!=taa||owner.Get()!=base.Get()))clear();
 if(!state||w!=W||y!=H){clear();w=W;y=H;owner=base;lastTaa=taa;depthReversed=reverse;
 ComPtr<ID3D11Device1>d;if(FAILED(base.As(&d))||FAILED(ctx->QueryInterface(IID_PPV_ARGS(c.GetAddressOf()))))return fail("D3D11.1");
 auto fl=d->GetFeatureLevel();if(FAILED(d->CreateDeviceContextState(0,&fl,1,D3D11_SDK_VERSION,__uuidof(ID3D11Device),nullptr,&state)))return fail("state");
 D3D11_TEXTURE2D_DESC t{};t.Width=W;t.Height=H;t.MipLevels=t.ArraySize=t.SampleDesc.Count=1;t.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_UNORDERED_ACCESS;t.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;
 if(FAILED(d->CreateTexture2D(&t,nullptr,&out))||FAILED(d->CreateShaderResourceView(out.Get(),nullptr,&view)))return fail("color");
 if(taa&&(FAILED(d->CreateTexture2D(&t,nullptr,&history))||FAILED(d->CreateShaderResourceView(history.Get(),nullptr,&historyView))||FAILED(d->CreateUnorderedAccessView(out.Get(),nullptr,&outUav))))return fail("TAA history");
 t.Format=DXGI_FORMAT_R32G32_FLOAT;
 if(FAILED(d->CreateTexture2D(&t,nullptr,&mv))||FAILED(d->CreateUnorderedAccessView(mv.Get(),nullptr,&u)))return fail("vectors");
 const char* src=R"(Texture2D<float2> v:register(t0);RWTexture2D<float2> o:register(u0);cbuffer B:register(b0){float4 g[7];};[numthreads(8,8,1)] void main(uint3 i:SV_DispatchThreadID){uint w,h;o.GetDimensions(w,h);if(i.x>=w||i.y>=h)return;float2 a=v.Load(int3(i.xy,0))*2-1;o[i.xy]=sign(a)*max(abs(a)-1.001/255,0)*g[6].y*float2(w,h);})";
 ComPtr<ID3DBlob> blob;if(FAILED(D3DCompile(src,strlen(src),nullptr,nullptr,nullptr,"main","cs_5_0",0,0,&blob,nullptr))||FAILED(d->CreateComputeShader(blob->GetBufferPointer(),blob->GetBufferSize(),nullptr,&cs)))return fail("decode");
 blob.Reset();
 if(FAILED(D3DCompile(kDlaaMotion,strlen(kDlaaMotion),nullptr,nullptr,nullptr,"motionCS","cs_5_0",0,0,&blob,nullptr))||FAILED(d->CreateComputeShader(blob->GetBufferPointer(),blob->GetBufferSize(),nullptr,&fpCS)))return fail("FP32 motion shader");
 D3D11_BUFFER_DESC cbd{};cbd.ByteWidth=96;cbd.Usage=D3D11_USAGE_DEFAULT;cbd.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
 if(FAILED(d->CreateBuffer(&cbd,nullptr,&fpCB)))return fail("FP32 motion constants");
 if(taa){
  if(FAILED(d->CreateShaderResourceView(mv.Get(),nullptr,&mvView)))return fail("TAA MV view");
  blob.Reset();if(FAILED(D3DCompile(kTaaResolve,strlen(kTaaResolve),nullptr,nullptr,nullptr,"taaCS","cs_5_0",0,0,&blob,nullptr))||FAILED(d->CreateComputeShader(blob->GetBufferPointer(),blob->GetBufferSize(),nullptr,&taaCS)))return fail("TAA resolve shader");
  cbd.ByteWidth=64;if(FAILED(d->CreateBuffer(&cbd,nullptr,&taaCB)))return fail("TAA constants");
  D3D11_SAMPLER_DESC sd{};sd.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;sd.AddressU=sd.AddressV=sd.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;sd.MaxLOD=D3D11_FLOAT32_MAX;sd.ComparisonFunc=D3D11_COMPARISON_ALWAYS;sd.MaxAnisotropy=1;
  if(FAILED(d->CreateSamplerState(&sd,&taaSampler)))return fail("TAA sampler");
 }else{auto rc=NVSDK_NGX_D3D11_GetCapabilityParameters(&p);if(NVSDK_NGX_FAILED(rc)||!p)return fail("params",rc);}
 }
 UINT firstCB=0,numCB=0;ComPtr<ID3D11Buffer> capturedCB;c->PSGetConstantBuffers1(0,1,capturedCB.GetAddressOf(),&firstCB,&numCB);
 D3D11_BUFFER_DESC gameCB{};b->GetDesc(&gameCB);
 if(gameCB.ByteWidth<112u || (numCB && (numCB<7u || (uint64_t(firstCB)+7u)*16u>gameCB.ByteWidth)))return fail("velocity b0 range");
 ComPtr<ID3DDeviceContextState> old;c->SwapDeviceContextState(state.Get(),&old);
 struct Restore{ID3D11DeviceContext1* c;ID3DDeviceContextState* s;~Restore(){c->ClearState();ComPtr<ID3DDeviceContextState> discarded;c->SwapDeviceContextState(s,discarded.GetAddressOf());}} restore{c.Get(),old.Get()};
 if(!taa&&!h){NVSDK_NGX_DLSS_Create_Params a{};a.Feature.InWidth=W;a.Feature.InTargetWidth=W;a.Feature.InHeight=H;a.Feature.InTargetHeight=H;a.Feature.InPerfQualityValue=NVSDK_NGX_PerfQuality_Value_DLAA;a.InFeatureCreateFlags=NVSDK_NGX_DLSS_Feature_Flags_IsHDR|NVSDK_NGX_DLSS_Feature_Flags_MVLowRes|(reverse?NVSDK_NGX_DLSS_Feature_Flags_DepthInverted:0);depthReversed=reverse;
 auto rc=NGX_D3D11_CREATE_DLSS_EXT(ctx,&h,p,&a);if(NVSDK_NGX_FAILED(rc)||!h)return fail("create",rc);}
 if(useNative||fallbackTaa){
    struct Params {float m[16],jitter[2]; UINT width,height; float vehicleStrength; UINT velocitySource; float nativeScale,pad;} params{};
    static_assert(sizeof(Params)==96);
    if(useNative){memcpy(params.m,frame->reproj,sizeof(params.m));params.jitter[0]=adjustMV027?frame->jitterX:0.f;params.jitter[1]=adjustMV027?frame->jitterY:0.f;}
    params.width=W;params.height=H;params.vehicleStrength=vehicleHistoryStrength;params.velocitySource=fallbackTaa?2u:UINT(velocitySource031);params.nativeScale=nativeScale031;
    c->UpdateSubresource(fpCB.Get(),0,nullptr,&params,0,0);
    c->CSSetShader(fpCS.Get(),nullptr,0);c->CSSetConstantBuffers(0,1,fpCB.GetAddressOf());if(numCB)c->CSSetConstantBuffers1(1,1,b.GetAddressOf(),&firstCB,&numCB);else c->CSSetConstantBuffers(1,1,b.GetAddressOf());ID3D11ShaderResourceView* inputs[]={depthView,sceneView,vel};c->CSSetShaderResources(0,3,inputs);
    if(useNative){if(!lastNative||frame->cameraCut||frame->frame!=lastFrame+1)resetAA=true;}
    else if(lastNative||lastTaaPresent+1!=taaPresentTicks)resetAA=true;
 }else{
    c->CSSetShader(cs.Get(),nullptr,0);if(numCB)c->CSSetConstantBuffers1(0,1,b.GetAddressOf(),&firstCB,&numCB);else c->CSSetConstantBuffers(0,1,b.GetAddressOf());c->CSSetShaderResources(0,1,&vel);
    if(lastNative)resetAA=true;
 }
 c->CSSetUnorderedAccessViews(0,1,u.GetAddressOf(),nullptr);c->Dispatch((W+7)/8,(H+7)/8,1);c->ClearState();
 if(useNative && zeroMotion027){const float zeros[4]={};c->ClearUnorderedAccessViewFloat(u.Get(),zeros);}
 if(taa){
  struct TaaParams{float jitter[2];UINT width,height;float feedback;UINT reset;float carJitter,carClamp;UINT enhanced,reverseZ;float edgeAA,rejectStrength;float compensation,specular,pad[2];} params{};static_assert(sizeof(TaaParams)==64);
  float sign=taaInvertJitter?-1.f:1.f;params.jitter[0]=useNative?sign*frame->jitterX:0.f;params.jitter[1]=useNative?sign*frame->jitterY:0.f;params.width=W;params.height=H;params.feedback=fallbackTaa?std::min(taaFeedback,.65f):taaFeedback;params.reset=resetAA?1u:0u;params.carJitter=taaCarJitter;params.carClamp=taaCarClamp;params.enhanced=fallbackTaa?0u:UINT(taaResolveMode);params.reverseZ=reverse?1u:0u;params.edgeAA=taaEdgeAA;params.rejectStrength=taaReject;params.compensation=taaCompensation;params.specular=taaSpecular;
  c->UpdateSubresource(taaCB.Get(),0,nullptr,&params,0,0);ID3D11ShaderResourceView* inputs[]={sceneView,historyView.Get(),mvView.Get(),depthView};
  c->CSSetShader(taaCS.Get(),nullptr,0);c->CSSetShaderResources(0,4,inputs);c->CSSetUnorderedAccessViews(0,1,outUav.GetAddressOf(),nullptr);c->CSSetConstantBuffers(0,1,taaCB.GetAddressOf());c->CSSetSamplers(0,1,taaSampler.GetAddressOf());c->Dispatch((W+7)/8,(H+7)/8,1);c->ClearState();c->CopyResource(history.Get(),out.Get());
  if(jitterTrace||aaFrames%300==0){if(jitterTrace)--jitterTrace;char msg[320];sprintf_s(msg,"[TAA036] eval=%llu reset=%u frame=%u feedback=%.2f jitter=(%.5f,%.5f) source=%d scale=%.2f carJitter=%.2f clamp=%.2f resolve=%u edge=%.2f reject=%.2f detail=%.2f spec=%.2f smaa=%d",aaFrames+1,params.reset,useNative?frame->frame:0u,params.feedback,params.jitter[0],params.jitter[1],fallbackTaa?2:velocitySource031,nativeScale031,taaCarJitter,taaCarClamp,params.enhanced,taaEdgeAA,taaReject,taaCompensation,taaSpecular,int(smaaCoexist));reshade::log::message(reshade::log::level::info,msg);}
  ++aaFrames;lastTaaPresent=taaPresentTicks;lastNative=useNative;resetAA=false;
  if(useNative){++nativeEvaluations;lastFrame=frame->frame;lastJitterX=frame->jitterX;lastJitterY=frame->jitterY;strcpy_s(aaMsg,"TAA / native camera reprojection");}
  else{++taaFallbackFrames;lastFrame=0;lastJitterX=lastJitterY=0;strcpy_s(aaMsg,"TAA / RG8 velocity fallback (jitter unknown)");if(taaFallbackFrames==1)reshade::log::message(reshade::log::level::info,"[TAA036] first fallback resolve: native velocity only, no camera matrices or assumed jitter");}
  return true;
 }
 NVSDK_NGX_D3D11_DLSS_Eval_Params e{};e.Feature.pInColor=rgb;e.Feature.pInOutput=out.Get();e.pInDepth=z;e.pInMotionVectors=mv.Get();e.InMVScaleX=e.InMVScaleY=useNative?1.f:aaScale;
 // Sampling offset is opposite the raster point displacement.
 if(useNative){const float sx[]={-1,1,1,-1,0},sy[]={-1,1,-1,1,0};e.InJitterOffsetX=sx[ngxMode]*frame->jitterX;e.InJitterOffsetY=sy[ngxMode]*frame->jitterY;}e.InRenderSubrectDimensions.Width=W;e.InRenderSubrectDimensions.Height=H;e.InReset=resetAA;
 auto rc=NGX_D3D11_EVALUATE_DLSS_EXT(ctx,h,p,&e);if(NVSDK_NGX_FAILED(rc))return fail("evaluate",rc);
 if(!aaFrames)reshade::log::message(reshade::log::level::info,"Hybrid: first NGX DLAA evaluation succeeded");
 if(useNative){
   if(jitterTrace){--jitterTrace;char trace[320];sprintf_s(trace,"[DLAA033] mode=%d zero=%d adjust=%d reset=%d eval=%llu enabled=%d amplitude=%.3f car=%.2f output=%d source=%d scale=%.2f raster=(%.5f,%.5f) NGX=(%.5f,%.5f) smaa=%d",ngxMode,int(zeroMotion027),int(adjustMV027),int(e.InReset),nativeEvaluations,int(jitterEnabled),jitterStrength,vehicleHistoryStrength,dlaaOutputMode,velocitySource031,nativeScale031,frame->jitterX,frame->jitterY,e.InJitterOffsetX,e.InJitterOffsetY,int(smaaCoexist));reshade::log::message(reshade::log::level::info,trace);}
   if(!nativeEvaluations){char msg[256];sprintf_s(msg,"[DLAA] native FP32 camera motion, %ux%u, reverseZ=%d raster jitter %.4f %.4f",W,H,int(reverse),frame->jitterX,frame->jitterY);reshade::log::message(reshade::log::level::info,msg);}
   ++nativeEvaluations;lastFrame=frame->frame;lastJitterX=frame->jitterX;lastJitterY=frame->jitterY;
   strcpy_s(aaMsg,"DLAA / native camera reprojection");
 }else{lastJitterX=lastJitterY=0;strcpy_s(aaMsg,"DLAA / legacy RG8, zero jitter");}
 lastNative=useNative;++aaFrames;resetAA=false;return true;
 }
} aaLab;

void testNgx(ID3D11DeviceContext* ctx){
 if(!ngxRequest || ctx->GetType()!=D3D11_DEVICE_CONTEXT_IMMEDIATE)return;
 ngxRequest=false;
 ComPtr<ID3D11Device> d;ctx->GetDevice(&d);
 wchar_t dir[MAX_PATH]={};if(!GetTempPathW(MAX_PATH,dir))return;
 auto rc=NVSDK_NGX_D3D11_Init_with_ProjectID("bd570d7d-889e-484d-b4ac-7a71471c0119",NVSDK_NGX_ENGINE_TYPE_CUSTOM,"RivalsEnhanced",dir,d.Get());
 if(NVSDK_NGX_FAILED(rc)){sprintf_s(ngxStatus,"NGX init failed: 0x%08X",(unsigned)rc);return;}
 ngxDevice=d.Get();
 NVSDK_NGX_Parameter* p=nullptr;
 rc=NVSDK_NGX_D3D11_GetCapabilityParameters(&p);
 int available=0;
 if(p){rc=p->Get(NVSDK_NGX_Parameter_SuperSampling_Available,&available);NVSDK_NGX_D3D11_DestroyParameters(p);}
 sprintf_s(ngxStatus,"NGX: 0x%08X | Super Sampling available: %d",(unsigned)rc,available);
}
float profiles[4][4]={}; int activeGrade=0;
float fogRange=85.f;
float haze=0,hazeStart=35,hazeTint=0;
bool horizon=false, suppressSunFlare=false;
unsigned long long lastNativeGradeSerial=0;
int aoPower=0,aoRadius=45,previewInput=0;
int mode=vector_blur,intensity=100,max_pixels=96,quality=1,depth_rejection=0;
int native_rejection=10,flow_rejection=25,shutter_softness=55,length_scale=100;
int extraCurve=0; float curveMix=1.f; bool tone_enabled=true;
int vig=0,radV=70;
int glowAmount=0,glowRadius=5;
int exposure=0,contrast=0,shadows=0,highlights=0,saturation=100,gamma=100,warmth=0,ca=0,shoulder=0;
int atmosphere=0;
float edgeBlur=0.f,edgeStart=.55f;
float nativeAoRadius=1.f,nativeAoPower=1.f;
float lutStrength=1.f, nativeGain=1.f,nativeBloom=1.f,nativeGrain=1.f,nativeVig=1.f;
char gradeSection[96]="NFSRivalsEnhanced",atmosphereSection[64]="NFSRivalsEnhanced";
int lutResult=0;
bool lutPending=true;

const char *toneStatus="waiting for scene pass";
unsigned generated=0,matched=0,applied=0,fallback=0,toneMatched=0,toneApplied=0,toneFallback=0,fxaaMatched=0,fxaaApplied=0;
thread_local bool inside=false;
struct Inside { Inside(){inside=true;} ~Inside(){inside=false;} };
void log(const char *s){reshade::log::message(reshade::log::level::info,s);}
uint32_t hash(const void *data,size_t n){
    auto p=static_cast<const uint8_t*>(data);uint32_t h=2166136261u;
    for(size_t i=0;i<n;++i)h=(h^p[i])*16777619u;return h;
}
template<class View> ComPtr<ID3D11Resource> resource(View *v){
    ComPtr<ID3D11Resource> r;if(v)v->GetResource(r.GetAddressOf());return r;
}
bool desc(ID3D11Resource *r,D3D11_TEXTURE2D_DESC &d){
    ComPtr<ID3D11Texture2D> t;if(!r||FAILED(r->QueryInterface(IID_PPV_ARGS(t.GetAddressOf()))))return false;
    t->GetDesc(&d);return d.SampleDesc.Count==1&&d.ArraySize==1;
}
bool dims(const D3D11_TEXTURE2D_DESC &a,const D3D11_TEXTURE2D_DESC &b){
    return a.Width==b.Width&&a.Height==b.Height;
}
void init_pipeline(device *dev,pipeline_layout,uint32_t count,const pipeline_subobject *objects,pipeline p){
    if(inside||dev->get_api()!=device_api::d3d11||!p.handle)return;
    for(uint32_t i=0;i<count;++i){
      if(objects[i].type!=pipeline_subobject_type::pixel_shader||!objects[i].count||!objects[i].data)continue;
      auto &s=*static_cast<const shader_desc*>(objects[i].data);
      if(!s.code||(s.code_size!=2036&&s.code_size!=4844&&s.code_size!=4996&&s.code_size!=4612&&s.code_size!=4864&&s.code_size!=6492))continue;
      auto h=hash(s.code,s.code_size);
      Kind k=(s.code_size==2036&&h==0x974E2C81)?generator:(s.code_size==4844&&h==0x9AFA3EC0)?consumer:
           ((s.code_size==4996&&h==0x470BA25C)||(s.code_size==4612&&h==0x8DFB15EC)||(s.code_size==4864&&h==0xB2F2A291))?tonemap:(s.code_size==6492&&h==0xE913A4A5)?fxaa:none;
      if(k!=none){std::lock_guard<std::recursive_mutex> lock(mutex);known[p.handle]=k;log(k==generator?"[Rivals] Native velocity generator matched.":k==consumer?"[Rivals] Native motion blur matched.":k==tonemap?"[Rivals] Native tone variant matched.":"[Rivals] Native pre-HUD FXAA matched.");}
    }
}
void destroy_pipeline(device*,pipeline p){std::lock_guard<std::recursive_mutex> lock(mutex);known.erase(p.handle);}
void bind_pipeline(command_list *cmd,pipeline_stage stages,pipeline p){
    if(inside||cmd->get_device()->get_api()!=device_api::d3d11||!(uint32_t(stages)&uint32_t(pipeline_stage::pixel_shader)))return;
    std::lock_guard<std::recursive_mutex> lock(mutex);
    auto it=known.find(p.handle);if(it!=known.end())bound[cmd]=it->second;else bound.erase(cmd);
}
void destroy_cmd(command_list *cmd){std::lock_guard<std::recursive_mutex> lock(mutex);captured.erase(cmd);bound.erase(cmd);}
void destroy_device(device *dev){std::lock_guard<std::recursive_mutex> lock(mutex);if(aaLab.owner.Get()==(void*)dev->get_native()){updateBridge(false);aaLab.clear();aaFrames=nativeEvaluations=taaFallbackFrames=0;}if(ngxDevice && (void*)dev->get_native()==ngxDevice){updateBridge(false);aaLab.clear();NVSDK_NGX_D3D11_Shutdown1(ngxDevice);ngxDevice=nullptr;ngxRequest=true;aaFrames=nativeEvaluations=taaFallbackFrames=0;}resources.erase(dev);captured.clear();}
void updateAtmosphere();
void present(effect_runtime *rt){
    if(rt->get_device()->get_api()!=device_api::d3d11)return;
    std::lock_guard<std::recursive_mutex> lock(mutex);captured.clear();
    updateBridge(tryAA&&(temporalMethod==1||ngxDevice)&&(mode==vector_blur||mode==off)&&!previewInput&&(temporalMethod==1||aaFrames>0));
    if(temporalMethod==1&&(++taaPresentTicks==1||taaPresentTicks%300==0)){
      char msg[256];sprintf_s(msg,"[TAA036 heartbeat] enabled=%d coexist=%d bridge=%d presents=%llu attempts=%llu eval=%llu status=%s",int(tryAA),int(smaaCoexist),int(bridgeRequested),taaPresentTicks,taaAttempts,aaFrames,aaMsg);log(msg);
    }
    updateAtmosphere();
    auto serial=proxyFn<unsigned long long(*)()>("RivalsHybridGradeSerial");
    if(serial)lastNativeGradeSerial=serial();
    auto scene=proxyFn<void(*)(int)>("RivalsHybridScenePassRequest");
    if(scene) scene((bridgeRequested||haze>0||edgeBlur>0||aoPower>0||profiles[activeGrade][0]!=0||profiles[activeGrade][1]!=0||profiles[activeGrade][2]!=0||profiles[activeGrade][3]!=0)?1:0);
    auto it=resources.find(rt->get_device());if(it!=resources.end())it->second.gradedThisFrame=false;
}
Resources &prepare(device *dev,ID3D11DeviceContext *ctx){
    auto &r=resources[dev];
    if(r.attempted)return r;
    r.attempted=true;
    ComPtr<ID3D11Device> native;ctx->GetDevice(native.GetAddressOf());if(!native)return r;
    ComPtr<ID3DBlob> bytecode,error;
    if(FAILED(D3DCompile(kShader,strlen(kShader),"RivalsVMB",nullptr,nullptr,"mainPS","ps_5_0",
                      D3DCOMPILE_OPTIMIZATION_LEVEL3,0,bytecode.GetAddressOf(),error.GetAddressOf()))){
        log("[Rivals] Shader compile failed; stock pass retained.");
        if(error)log(static_cast<const char*>(error->GetBufferPointer()));
        return r;
    }
    Inside internal;
    if(FAILED(native->CreatePixelShader(bytecode->GetBufferPointer(),bytecode->GetBufferSize(),nullptr,r.shader.GetAddressOf())))return r;
    D3D11_BUFFER_DESC d{};d.ByteWidth=sizeof(Controls);d.Usage=D3D11_USAGE_DEFAULT;d.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
    if(FAILED(native->CreateBuffer(&d,nullptr,r.cb.GetAddressOf())))r.shader.Reset();
    return r;
}
bool grade_active(){
    return tone_enabled&&(extraCurve||exposure||contrast||shadows||highlights||saturation!=100||gamma!=100||warmth||ca||shoulder||glowAmount||vig);
}
bool prepare_tone(device *dev,ID3D11DeviceContext *ctx,UINT w,UINT h){
    auto &r=resources[dev];
    ComPtr<ID3D11Device> native;ctx->GetDevice(native.GetAddressOf());if(!native)return false;
    Inside internal;
    if(!r.toneAttempted){
        r.toneAttempted=true;
        ComPtr<ID3DBlob> code,error;
        if(FAILED(D3DCompile(kToneShader,strlen(kToneShader),"RivalsTone",nullptr,nullptr,"gradePS","ps_5_0",
            D3DCOMPILE_OPTIMIZATION_LEVEL3,0,code.GetAddressOf(),error.GetAddressOf()))){
            log("[Rivals] Tone shader compile failed; native tonemapping retained.");
            if(error)log(static_cast<const char*>(error->GetBufferPointer()));return false;
        }
        if(FAILED(native->CreatePixelShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,r.toneShader.GetAddressOf())))return false;
        D3D11_BUFFER_DESC d{};d.ByteWidth=sizeof(ToneControls);d.Usage=D3D11_USAGE_DEFAULT;d.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        if(FAILED(native->CreateBuffer(&d,nullptr,r.toneCB.GetAddressOf())))r.toneShader.Reset();
    }
    if(!r.toneShader||!r.toneCB)return false;
    if(r.toneWidth==w&&r.toneHeight==h&&r.toneRTV&&r.toneSRV)return true;
    r.toneRTV.Reset();r.toneSRV.Reset();r.toneTexture.Reset();r.toneWidth=r.toneHeight=0;
    D3D11_TEXTURE2D_DESC d{};d.Width=w;d.Height=h;d.MipLevels=1;d.ArraySize=1;
    d.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;d.SampleDesc.Count=1;d.Usage=D3D11_USAGE_DEFAULT;
    d.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
    if(FAILED(native->CreateTexture2D(&d,nullptr,r.toneTexture.GetAddressOf()))||
       FAILED(native->CreateRenderTargetView(r.toneTexture.Get(),nullptr,r.toneRTV.GetAddressOf()))||
       FAILED(native->CreateShaderResourceView(r.toneTexture.Get(),nullptr,r.toneSRV.GetAddressOf())))return false;
    r.toneWidth=w;r.toneHeight=h;return true;
}
template<class F> bool apply_tone(command_list *cmd,ID3D11DeviceContext *ctx,ID3D11PixelShader *stock,
    ID3D11RenderTargetView *rtv,ID3D11DepthStencilView *dsv,ID3D11Resource *target,const D3D11_TEXTURE2D_DESC &td,bool ldr,F issue){
    if(ldr)++fxaaMatched;else ++toneMatched;
    if(ldr){auto serial=proxyFn<unsigned long long(*)()>("RivalsHybridGradeSerial");
        if(serial&&serial()!=lastNativeGradeSerial)return false;}

    if(!grade_active()){toneStatus="neutral / disabled";return false;}
    auto &state=resources[cmd->get_device()];
    if(state.gradedThisFrame)return false;
    ComPtr<ID3D11ShaderResourceView> source;ctx->PSGetShaderResources(0,1,source.GetAddressOf());
    auto sr=resource(source.Get());D3D11_TEXTURE2D_DESC sd{};
    D3D11_SHADER_RESOURCE_VIEW_DESC sv{};if(source)source->GetDesc(&sv);
    D3D11_RENDER_TARGET_VIEW_DESC tv{};if(rtv)rtv->GetDesc(&tv);
    const auto isLdr=[](DXGI_FORMAT f){return f==DXGI_FORMAT_R8G8B8A8_UNORM||f==DXGI_FORMAT_R8G8B8A8_UNORM_SRGB||f==DXGI_FORMAT_B8G8R8A8_UNORM||f==DXGI_FORMAT_B8G8R8A8_UNORM_SRGB||f==DXGI_FORMAT_R10G10B10A2_UNORM;};
    const auto isHdr=[](DXGI_FORMAT f){return f==DXGI_FORMAT_R16G16B16A16_FLOAT||f==DXGI_FORMAT_R11G11B10_FLOAT;};
    const auto reject=[&](const char *reason){
        if(toneFallback==0){char msg[256];snprintf(msg,sizeof(msg),"[Rivals] Grade fallback: %s | input view %u %ux%u output view %u %ux%u",reason,unsigned(sv.Format),sd.Width,sd.Height,unsigned(tv.Format),td.Width,td.Height);log(msg);}
        ++toneFallback;toneStatus=reason;return false;};
    if(!sr||sr.Get()==target||!desc(sr.Get(),sd)||!dims(sd,td))return reject("scene resource or dimensions mismatch");
    if(sv.ViewDimension!=D3D11_SRV_DIMENSION_TEXTURE2D||sv.Texture2D.MostDetailedMip!=0||tv.ViewDimension!=D3D11_RTV_DIMENSION_TEXTURE2D||tv.Texture2D.MipSlice!=0)
        return reject("unexpected scene view or mip");
    if(!(ldr?isLdr(sv.Format):isHdr(sv.Format))||!(isLdr(tv.Format)||isHdr(tv.Format)))
        return reject("unexpected scene view format");
    // Exact fullscreen viewport and single output only. Leave any unexpected state stock.
    UINT n=1;D3D11_VIEWPORT vp{};ctx->RSGetViewports(&n,&vp);
    if(n!=1||vp.TopLeftX!=0||vp.TopLeftY!=0||vp.Width!=float(td.Width)||vp.Height!=float(td.Height))return reject("viewport mismatch");
    ID3D11RenderTargetView *extra[8]{};ctx->OMGetRenderTargets(8,extra,nullptr);
    bool other=false;for(unsigned i=0;i<8;i++)if(extra[i]){if(i)other=true;extra[i]->Release();}
    if(other||!prepare_tone(cmd->get_device(),ctx,td.Width,td.Height))return reject("extra render targets or shader resources unavailable");
    auto &r=resources[cmd->get_device()];
    ToneControls c{exposure*0.01f,contrast*0.01f,shadows*0.01f,highlights*0.01f,
                   saturation*0.01f,gamma*0.01f,warmth*0.01f,ca*0.1f,shoulder*0.01f,
                   (ldr&&sv.Format!=DXGI_FORMAT_R8G8B8A8_UNORM_SRGB&&sv.Format!=DXGI_FORMAT_B8G8R8A8_UNORM_SRGB)?1.f:0.f,0,0};
    c.reserved0=float(extraCurve);c.reserved1=curveMix;c.vignette=vig*.01f;c.radiusV=radV*.01f;c.pad0=glowAmount*.01f;c.pad1=float(glowRadius);
    ComPtr<ID3D11Buffer> prevCB;ctx->PSGetConstantBuffers(13,1,prevCB.GetAddressOf());
    ComPtr<ID3D11BlendState> blend;FLOAT factor[4]{};UINT mask=0;ctx->OMGetBlendState(blend.GetAddressOf(),factor,&mask);
    ComPtr<ID3D11DepthStencilState> depthState;UINT stencilRef=0;ctx->OMGetDepthStencilState(depthState.GetAddressOf(),&stencilRef);
    {
        Inside internal;
        ctx->UpdateSubresource(r.toneCB.Get(),0,nullptr,&c,0,0);
        ID3D11RenderTargetView *scratch=r.toneRTV.Get();ctx->OMSetRenderTargets(1,&scratch,nullptr);
        const FLOAT white[4]={1,1,1,1};ctx->OMSetBlendState(nullptr,white,0xffffffffu);
        ctx->OMSetDepthStencilState(nullptr,0);
        ID3D11Buffer *cb=r.toneCB.Get();ctx->PSSetConstantBuffers(13,1,&cb);
        ctx->PSSetShader(r.toneShader.Get(),nullptr,0);
        // Use the game's existing verified fullscreen draw; no backbuffer or HUD touched.
        issue(ctx);
        ctx->OMSetRenderTargets(1,&rtv,dsv);
        ctx->OMSetBlendState(blend.Get(),factor,mask);
        ctx->OMSetDepthStencilState(depthState.Get(),stencilRef);
        ctx->PSSetShader(stock,nullptr,0);
        ID3D11Buffer *old=prevCB.Get();ctx->PSSetConstantBuffers(13,1,&old);
        ID3D11ShaderResourceView *graded=r.toneSRV.Get();ctx->PSSetShaderResources(0,1,&graded);
        issue(ctx);
        ID3D11ShaderResourceView *originalInput=source.Get();ctx->PSSetShaderResources(0,1,&originalInput);
    }
    state.gradedThisFrame=true;
    if(ldr){toneStatus="active: pre-FXAA display grade";if(++fxaaApplied==1)log("[Rivals] Pre-FXAA fallback grade/CA applied.");}
    else{toneStatus="active: native HDR grade";if(++toneApplied==1)log("[Rivals] Native pre-tonemap grade/CA applied.");}
    return true;
}

template<class F> bool draw_impl(command_list *cmd,uint32_t count,uint32_t instances,F issue){
    if(inside||(count!=6&&count!=3)||instances!=1||cmd->get_device()->get_api()!=device_api::d3d11)return false;
    std::lock_guard<std::recursive_mutex> lock(mutex);
    auto b=bound.find(cmd);if(b==bound.end())return false;
    auto *ctx=reinterpret_cast<ID3D11DeviceContext*>(cmd->get_native());
    if(!ctx||ctx->GetType()!=D3D11_DEVICE_CONTEXT_IMMEDIATE)return false;
    ComPtr<ID3D11PixelShader> stock;ctx->PSGetShader(stock.GetAddressOf(),nullptr,nullptr);
    auto k=known.find(reinterpret_cast<uint64_t>(stock.Get()));
    if(k==known.end()||k->second!=b->second)return false;
    ComPtr<ID3D11RenderTargetView> rtv;
    ComPtr<ID3D11DepthStencilView> dsv;
    ctx->OMGetRenderTargets(1,rtv.GetAddressOf(),dsv.GetAddressOf());
    auto target=resource(rtv.Get());
    D3D11_TEXTURE2D_DESC td{};if(!desc(target.Get(),td))return false;
    if(k->second==tonemap||k->second==fxaa)return apply_tone(cmd,ctx,stock.Get(),rtv.Get(),dsv.Get(),target.Get(),td,k->second==fxaa,issue);
    if(count!=6)return false;
    if(k->second==generator){
        captured.erase(cmd);
        if(td.Format!=DXGI_FORMAT_R8G8_UNORM||td.Width<320||td.Height<180)return false;
        ComPtr<ID3D11ShaderResourceView> depth;
        ctx->PSGetShaderResources(0,1,depth.GetAddressOf());
        auto dr=resource(depth.Get());D3D11_TEXTURE2D_DESC dd{};
        D3D11_SHADER_RESOURCE_VIEW_DESC vd{};if(depth)depth->GetDesc(&vd);
        if(desc(dr.Get(),dd)&&dims(td,dd)&&vd.Format==DXGI_FORMAT_R24_UNORM_X8_TYPELESS){
            Capture cap;cap.depth=depth;cap.velocity=target;captured[cmd]=std::move(cap);
            ++generated;
        }
        return false;
    }
    ++matched;
    if(mode==original){captured.erase(cmd);return false;}
    auto ci=captured.find(cmd);
    if(ci==captured.end()){++fallback;return false;}
    Capture cap=std::move(ci->second);captured.erase(ci);
    ComPtr<ID3D11ShaderResourceView> color,velocity;
    ctx->PSGetShaderResources(1,1,color.GetAddressOf());
    ctx->PSGetShaderResources(3,1,velocity.GetAddressOf());
    auto cr=resource(color.Get()), vr=resource(velocity.Get()), dr=resource(cap.depth.Get()), dsres=resource(dsv.Get());
    D3D11_TEXTURE2D_DESC cd{},vd{},dd{};
    if(inquiryLeft>0){
        D3D11_TEXTURE2D_DESC c{},v{},z{};
        if(cr)desc(cr.Get(),c); if(vr)desc(vr.Get(),v); if(dr)desc(dr.Get(),z);
        char msg[512]; sprintf_s(msg,"[DLAA-Inquiry] remaining=%d color=%ux%u:%d velocity=%ux%u:%d depth=%ux%u:%d target=%ux%u:%d DSVbound=%d immediate=%d",--inquiryLeft,c.Width,c.Height,int(c.Format),v.Width,v.Height,int(v.Format),z.Width,z.Height,int(z.Format),td.Width,td.Height,int(td.Format),int(dr&&dr.Get()==dsres.Get()),int(ctx->GetType()==D3D11_DEVICE_CONTEXT_IMMEDIATE));log(msg);
    }
    if(!cr||cr.Get()==target.Get()||vr.Get()!=cap.velocity.Get()||!desc(cr.Get(),cd)||!desc(vr.Get(),vd)
       ||!dims(cd,td)||!dims(vd,td)||td.Format!=DXGI_FORMAT_R16G16B16A16_FLOAT||
       cd.Format!=DXGI_FORMAT_R16G16B16A16_FLOAT||vd.Format!=DXGI_FORMAT_R8G8_UNORM){++fallback;return false;}
    bool valid_depth=dr&&dr.Get()!=dsres.Get()&&dr.Get()!=target.Get()&&desc(dr.Get(),dd)&&dims(td,dd);
    auto &r=prepare(cmd->get_device(),ctx);
    auto depthForFx=cap.depth;
    const bool wantDepth=haze>0||aoPower>0||previewInput==1||depth_rejection>0;
    if(!valid_depth&&wantDepth&&dr&&dr.Get()==dsres.Get()&&desc(dr.Get(),dd)&&dims(td,dd)&&dd.Format==DXGI_FORMAT_R24G8_TYPELESS){
        Inside internal;
        if(r.depthW!=dd.Width||r.depthH!=dd.Height||r.depthFormat!=dd.Format||!r.depthCopyView){
            r.depthCopy.Reset();r.depthCopyView.Reset();
            ComPtr<ID3D11Device> d;ctx->GetDevice(d.GetAddressOf());
            D3D11_TEXTURE2D_DESC copy=dd;copy.Usage=D3D11_USAGE_DEFAULT;copy.BindFlags=D3D11_BIND_SHADER_RESOURCE;copy.CPUAccessFlags=0;copy.MiscFlags=0;
            D3D11_SHADER_RESOURCE_VIEW_DESC srv{};srv.Format=DXGI_FORMAT_R24_UNORM_X8_TYPELESS;srv.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2D;srv.Texture2D.MipLevels=1;
            if(SUCCEEDED(d->CreateTexture2D(&copy,nullptr,&r.depthCopy))&&SUCCEEDED(d->CreateShaderResourceView(r.depthCopy.Get(),&srv,&r.depthCopyView))){
                r.depthW=dd.Width;r.depthH=dd.Height;r.depthFormat=dd.Format;
                log("[Rivals] Allocated detached native depth for pre-HUD atmosphere/AO.");
            }
        }
        if(r.depthCopyView){
            // Release the depth binding briefly; restore all original RTs and DSV before drawing.
            ID3D11RenderTargetView* saved[8]{};ctx->OMGetRenderTargets(8,saved,nullptr);
            ctx->OMSetRenderTargets(8,saved,nullptr);
            ctx->CopyResource(r.depthCopy.Get(),dr.Get());
            ctx->OMSetRenderTargets(8,saved,dsv.Get());for(auto* v:saved)if(v)v->Release();
            depthForFx=r.depthCopyView;valid_depth=true;
        }
    }
    if(!r.shader||!r.cb){++fallback;return false;}
    Controls controls{float(intensity)*0.01f,float(max_pixels),quality?16.f:8.f,float(mode),
                      native_rejection*0.01f,flow_rejection*0.01f,depth_rejection*0.01f,valid_depth?1.f:0.f,
                      shutter_softness*0.01f,length_scale*0.01f,previewInput==1?1.f:aoPower*.01f,previewInput==2?-2.f:(previewInput==1?-.01f:.01f)*aoRadius,haze,hazeStart,hazeTint,fogRange,{}};
    for(int i=0;i<4;i++) controls.profile[i]=profiles[activeGrade][i];
    controls.temporal[1]=edgeBlur;controls.temporal[2]=edgeStart;
    ComPtr<ID3D11Buffer> oldCB;
    ComPtr<ID3D11ShaderResourceView> oldDepth,oldMask;
    ctx->PSGetConstantBuffers(13,1,oldCB.GetAddressOf());ctx->PSGetShaderResources(0,1,oldDepth.GetAddressOf());ctx->PSGetShaderResources(5,1,oldMask.GetAddressOf());
    {
        Inside internal;
        const bool ngxDepth=dr && dr.Get()!=target.Get() && desc(dr.Get(),dd) && dims(td,dd) && (dd.BindFlags&D3D11_BIND_SHADER_RESOURCE) && dd.SampleDesc.Count==1;
        if(tryAA && temporalMethod==0 && ngxRequest && (hybridAuto||hybridManual) && GetTickCount64()-hybridStart>=1000ULL*hybridDelay && ngxDepth && !previewInput && (mode==vector_blur||mode==off) && ctx->GetType()==D3D11_DEVICE_CONTEXT_IMMEDIATE){
            hybridManual=false; log("[NGX] delayed init begin"); testNgx(ctx); log(ngxStatus);
        }
        if(tryAA && temporalMethod==0 && !ngxDevice)strcpy_s(aaMsg,"NGX unavailable: see status");
        else if(tryAA && !ngxDepth)strcpy_s(aaMsg,"Depth missing, bound or incompatible");
        else if(tryAA && (previewInput || mode>vector_blur))strcpy_s(aaMsg,"Debug view active");
        // NGX runs with the game context swapped out, so a bound DSV can be sampled there only.
        if(tryAA && ngxDevice && !ngxDepth) strcpy_s(aaMsg,"NGX: missing or incompatible depth SRV");
        HybridDlaaFrame frame{};
        auto getFrame=proxyFn<FrameFn>("RivalsHybridDlaaFrame");
        const bool eligible=tryAA&&(temporalMethod==1||ngxDevice)&&ctx->GetType()==D3D11_DEVICE_CONTEXT_IMMEDIATE&&ngxDepth&&(mode==vector_blur||mode==off)&&!previewInput;
        bool liveFrame=eligible&&nativeMV&&getFrame&&getFrame(&frame);
        strcpy_s(motionStatus,liveFrame?(smaaCoexist?"Passive SMAA T2x camera matrices received":"Native camera matrices received"):getFrame?(smaaCoexist?"Awaiting passive main-view camera matrices":"Native camera bridge awaiting eligible view (native AA must be Off)"):"Native camera bridge proxy not detected");
        bool usedAA=false;
        if(temporalMethod==1){
          ++taaAttempts;
          if(!tryAA)strcpy_s(aaMsg,"TAA disabled");
          else if(!ngxDepth)strcpy_s(aaMsg,"TAA blocked: depth invalid");
          else if(!eligible)strcpy_s(aaMsg,"TAA blocked: motion blur/debug mode");
          else if(!liveFrame && smaaCoexist && taaVelocityFallback)usedAA=aaLab.run(ctx,cr.Get(),dr.Get(),cap.depth.Get(),velocity.Get(),color.Get(),cd.Width,cd.Height,nullptr);
          else if(!liveFrame)strcpy_s(aaMsg,!nativeMV?"TAA blocked: native camera disabled":!getFrame?"TAA blocked: bridge export missing":"TAA blocked: no native frame");
          else if(frame.width!=cd.Width||frame.height!=cd.Height)sprintf_s(aaMsg,"TAA blocked: frame %ux%u vs scene %ux%u",frame.width,frame.height,cd.Width,cd.Height);
          else usedAA=aaLab.run(ctx,cr.Get(),dr.Get(),cap.depth.Get(),velocity.Get(),color.Get(),cd.Width,cd.Height,&frame);
          if(!usedAA&&(strcmp(lastTaaBlock,aaMsg)!=0||taaAttempts%300==0)){
            strcpy_s(lastTaaBlock,aaMsg);char msg[320];sprintf_s(msg,"[TAA036 blocked] attempt=%llu eval=%llu request=%d export=%d native=%d coexist=%d depth=%d frame=%ux%u scene=%ux%u reason=%s",taaAttempts,aaFrames,int(bridgeRequested),int(getFrame!=nullptr),int(liveFrame),int(smaaCoexist),int(ngxDepth),frame.width,frame.height,cd.Width,cd.Height,aaMsg);log(msg);
          }else if(usedAA)lastTaaBlock[0]=0;
        }else if(eligible)usedAA=aaLab.run(ctx,cr.Get(),dr.Get(),cap.depth.Get(),velocity.Get(),color.Get(),cd.Width,cd.Height,liveFrame?&frame:nullptr);
        if(usedAA){ctx->PSSetShaderResources(1,1,aaLab.view.GetAddressOf());ctx->PSSetShaderResources(5,1,color.GetAddressOf());controls.temporal[0]=1.f;controls.temporal[3]=temporalMethod==1?(taaProofTint?5.f:0.f):float(dlaaOutputMode);}else resetAA=true;
        if(!tryAA)updateBridge(false);
        ctx->UpdateSubresource(r.cb.Get(),0,nullptr,&controls,0,0);
        ID3D11Buffer *cb=r.cb.Get();ctx->PSSetConstantBuffers(13,1,&cb);
        ID3D11ShaderResourceView *depthSrv=valid_depth?depthForFx.Get():nullptr;
        ctx->PSSetShaderResources(0,1,&depthSrv);
        ctx->PSSetShader(r.shader.Get(),nullptr,0);
        bool didAO=false;
        if(horizon&&valid_depth&&mode==vector_blur&&previewInput!=2&&controls.unused0>0){
          if(r.aw!=cd.Width||r.ah!=cd.Height||!r.aoView){
            r.aoTex.Reset();r.aoRT.Reset();r.aoView.Reset();
            ComPtr<ID3D11Device> dev;ctx->GetDevice(dev.GetAddressOf());
            D3D11_TEXTURE2D_DESC t{};t.Width=cd.Width;t.Height=cd.Height;t.MipLevels=t.ArraySize=t.SampleDesc.Count=1;t.Format=cd.Format;t.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
            if(SUCCEEDED(dev->CreateTexture2D(&t,nullptr,r.aoTex.GetAddressOf()))&&SUCCEEDED(dev->CreateRenderTargetView(r.aoTex.Get(),nullptr,r.aoRT.GetAddressOf()))&&SUCCEEDED(dev->CreateShaderResourceView(r.aoTex.Get(),nullptr,r.aoView.GetAddressOf()))){r.aw=t.Width;r.ah=t.Height;}
          }
          if(r.aoView){
            Controls pre=controls;pre.fogDensity=-10;
            ctx->UpdateSubresource(r.cb.Get(),0,nullptr,&pre,0,0);
            ID3D11RenderTargetView *saved[8]{};ctx->OMGetRenderTargets(8,saved,nullptr);
            ctx->OMSetRenderTargets(1,r.aoRT.GetAddressOf(),nullptr);issue(ctx);
            ctx->OMSetRenderTargets(8,saved,dsv.Get());for(auto p:saved)if(p)p->Release();
            ctx->PSSetShaderResources(1,1,r.aoView.GetAddressOf());
            controls.unused0=controls.unused1=0;controls.temporal[3]=0; // raw/DLAA selection already composed into AO input
            if(previewInput==1){controls.strength=0;controls.fogDensity=0;}
            ctx->UpdateSubresource(r.cb.Get(),0,nullptr,&controls,0,0);didAO=true;
          }
        }
        issue(ctx);
        if(usedAA||didAO)ctx->PSSetShaderResources(1,1,color.GetAddressOf());
        if(usedAA)ctx->PSSetShaderResources(5,1,oldMask.GetAddressOf());
        ctx->PSSetShader(stock.Get(),nullptr,0);
        ID3D11ShaderResourceView *previous=oldDepth.Get();ctx->PSSetShaderResources(0,1,&previous);
        ID3D11Buffer *previousCB=oldCB.Get();ctx->PSSetConstantBuffers(13,1,&previousCB);
    }
    if(++applied==1)log("[Rivals] First validated native VMB draw replaced.");
    return true;
}
bool draw(command_list *cmd,uint32_t v,uint32_t i,uint32_t start,uint32_t startInstance){
    return draw_impl(cmd,v,i,[&](ID3D11DeviceContext *ctx){ctx->DrawInstanced(v,i,start,startInstance);});
}
bool draw_indexed(command_list *cmd,uint32_t v,uint32_t i,uint32_t start,int32_t base,uint32_t startInstance){
    return draw_impl(cmd,v,i,[&](ID3D11DeviceContext *ctx){ctx->DrawIndexedInstanced(v,i,start,base,startInstance);});
}
void resetGradeDefaults(){
 tone_enabled=true;exposure=contrast=shadows=highlights=warmth=ca=shoulder=glowAmount=vig=extraCurve=0;
 saturation=gamma=100;glowRadius=5;radV=70;curveMix=1;
 fogRange=85;haze=0;hazeStart=35;hazeTint=0;nativeGain=nativeBloom=nativeGrain=nativeVig=lutStrength=1;
 edgeBlur=0;edgeStart=.55f;suppressSunFlare=false;nativeAoRadius=nativeAoPower=1;aoPower=0;aoRadius=45;horizon=false;for(auto& profile:profiles)for(auto& value:profile)value=0;
 if(atmosphere==21){exposure=-12;contrast=12;shadows=-5;highlights=-15;saturation=82;warmth=32;shoulder=20;haze=.32f;hazeStart=25;hazeTint=.8f;}
}
void selectGradeSection(bool base=false){
 if(atmosphere==0)strcpy_s(atmosphereSection,section);
 else sprintf_s(atmosphereSection,"NFSRivalsAtmosphere%02d",atmosphere);
 const char* suffix=base||activeGrade==0?"":activeGrade==1?"_AgX":activeGrade==2?"_GT7":"_Stock";
 sprintf_s(gradeSection,"%s%s",atmosphereSection,suffix);
}
void loadGrade(){
    reshade::get_config_value(nullptr,gradeSection,"ToneEnabled",tone_enabled);
    reshade::get_config_value(nullptr,gradeSection,"Exposure",exposure);exposure=std::clamp(exposure,-300,300);
    reshade::get_config_value(nullptr,gradeSection,"Contrast",contrast);contrast=std::clamp(contrast,-100,100);
    reshade::get_config_value(nullptr,gradeSection,"Shadows",shadows);shadows=std::clamp(shadows,-100,100);
    reshade::get_config_value(nullptr,gradeSection,"Highlights",highlights);highlights=std::clamp(highlights,-100,100);
    reshade::get_config_value(nullptr,gradeSection,"Saturation",saturation);saturation=std::clamp(saturation,0,200);
    reshade::get_config_value(nullptr,gradeSection,"Gamma",gamma);gamma=std::clamp(gamma,60,160);
    reshade::get_config_value(nullptr,gradeSection,"Warmth",warmth);warmth=std::clamp(warmth,-100,100);
    reshade::get_config_value(nullptr,gradeSection,"CA",ca);ca=std::clamp(ca,0,50);
    reshade::get_config_value(nullptr,gradeSection,"glowAmount",glowAmount);glowAmount=std::clamp(glowAmount,0,200);
    reshade::get_config_value(nullptr,gradeSection,"glowRadius",glowRadius);glowRadius=std::clamp(glowRadius,1,18);
    reshade::get_config_value(nullptr,gradeSection,"vig",vig);vig=std::clamp(vig,0,100);
    reshade::get_config_value(nullptr,gradeSection,"radV",radV);radV=std::clamp(radV,0,130);
    reshade::get_config_value(nullptr,gradeSection,"Shoulder",shoulder);shoulder=std::clamp(shoulder,0,100);
    reshade::get_config_value(nullptr,gradeSection,"Curve",extraCurve);extraCurve=std::clamp(extraCurve,0,3);
    reshade::get_config_value(nullptr,gradeSection,"CurveMix",curveMix);curveMix=std::clamp(curveMix,0.f,1.f);
    reshade::get_config_value(nullptr,gradeSection,"FogRange",fogRange);fogRange=std::clamp(fogRange,5.f,400.f);
    reshade::get_config_value(nullptr,gradeSection,"Haze",haze);haze=std::clamp(haze,0.f,1.f);
    reshade::get_config_value(nullptr,gradeSection,"HazeStart",hazeStart);hazeStart=std::clamp(hazeStart,0.f,200.f);
    reshade::get_config_value(nullptr,gradeSection,"HazeTint",hazeTint);hazeTint=std::clamp(hazeTint,-1.f,1.f);
    reshade::get_config_value(nullptr,gradeSection,"NativeGain",nativeGain);nativeGain=std::clamp(nativeGain,0.1f,3.f);
    reshade::get_config_value(nullptr,gradeSection,"NativeBloom",nativeBloom);nativeBloom=std::clamp(nativeBloom,0.f,4.f);
    reshade::get_config_value(nullptr,gradeSection,"NativeGrain",nativeGrain);nativeGrain=std::clamp(nativeGrain,0.f,2.f);
    reshade::get_config_value(nullptr,gradeSection,"NativeVig",nativeVig);nativeVig=std::clamp(nativeVig,0.f,3.f);
    reshade::get_config_value(nullptr,gradeSection,"NativeAoRadius",nativeAoRadius);nativeAoRadius=std::clamp(nativeAoRadius,.25f,2.f);
    reshade::get_config_value(nullptr,gradeSection,"NativeAoPower",nativeAoPower);nativeAoPower=std::clamp(nativeAoPower,.1f,2.f);
    reshade::get_config_value(nullptr,gradeSection,"ExtraAoStrength",aoPower);aoPower=std::clamp(aoPower,0,200);
    reshade::get_config_value(nullptr,gradeSection,"ExtraAoRadius",aoRadius);aoRadius=std::clamp(aoRadius,10,140);
    reshade::get_config_value(nullptr,gradeSection,"HorizonAO",horizon);
    reshade::get_config_value(nullptr,gradeSection,"LutStrength",lutStrength);lutStrength=std::clamp(lutStrength,0.f,1.f);
    reshade::get_config_value(nullptr,gradeSection,"SuppressSunFlare",suppressSunFlare);
    reshade::get_config_value(nullptr,gradeSection,"EdgeBlur",edgeBlur);edgeBlur=std::clamp(edgeBlur,0.f,4.f);
    reshade::get_config_value(nullptr,gradeSection,"EdgeStart",edgeStart);edgeStart=std::clamp(edgeStart,.3f,.9f);
    for(int j=1;j<=2;j++)for(int i=0;i<4;i++){char key[32];sprintf_s(key,"HDRProfile%d_%d",j,i);reshade::get_config_value(nullptr,gradeSection,key,profiles[j][i]);}
 }
void saveGrade(){
    reshade::set_config_value(nullptr,gradeSection,"ToneEnabled",tone_enabled);
    reshade::set_config_value(nullptr,gradeSection,"Exposure",exposure);
    reshade::set_config_value(nullptr,gradeSection,"Contrast",contrast);
    reshade::set_config_value(nullptr,gradeSection,"Shadows",shadows);
    reshade::set_config_value(nullptr,gradeSection,"Highlights",highlights);
    reshade::set_config_value(nullptr,gradeSection,"Saturation",saturation);
    reshade::set_config_value(nullptr,gradeSection,"Gamma",gamma);
    reshade::set_config_value(nullptr,gradeSection,"Warmth",warmth);
    reshade::set_config_value(nullptr,gradeSection,"CA",ca);
    reshade::set_config_value(nullptr,gradeSection,"glowAmount",glowAmount);
    reshade::set_config_value(nullptr,gradeSection,"glowRadius",glowRadius);
    reshade::set_config_value(nullptr,gradeSection,"vig",vig);
    reshade::set_config_value(nullptr,gradeSection,"radV",radV);
    reshade::set_config_value(nullptr,gradeSection,"Shoulder",shoulder);
    reshade::set_config_value(nullptr,gradeSection,"Curve",extraCurve);
    reshade::set_config_value(nullptr,gradeSection,"CurveMix",curveMix);
    reshade::set_config_value(nullptr,gradeSection,"FogRange",fogRange);
    reshade::set_config_value(nullptr,gradeSection,"Haze",haze);
    reshade::set_config_value(nullptr,gradeSection,"HazeStart",hazeStart);
    reshade::set_config_value(nullptr,gradeSection,"HazeTint",hazeTint);
    reshade::set_config_value(nullptr,gradeSection,"NativeGain",nativeGain);
    reshade::set_config_value(nullptr,gradeSection,"NativeBloom",nativeBloom);
    reshade::set_config_value(nullptr,gradeSection,"NativeGrain",nativeGrain);
    reshade::set_config_value(nullptr,gradeSection,"NativeVig",nativeVig);
    reshade::set_config_value(nullptr,gradeSection,"NativeAoRadius",nativeAoRadius);
    reshade::set_config_value(nullptr,gradeSection,"NativeAoPower",nativeAoPower);
    reshade::set_config_value(nullptr,gradeSection,"ExtraAoStrength",aoPower);
    reshade::set_config_value(nullptr,gradeSection,"ExtraAoRadius",aoRadius);
    reshade::set_config_value(nullptr,gradeSection,"HorizonAO",horizon);
    reshade::set_config_value(nullptr,gradeSection,"LutStrength",lutStrength);
    reshade::set_config_value(nullptr,gradeSection,"SuppressSunFlare",suppressSunFlare);
    reshade::set_config_value(nullptr,gradeSection,"EdgeBlur",edgeBlur);
    reshade::set_config_value(nullptr,gradeSection,"EdgeStart",edgeStart);
    for(int j=1;j<=2;j++)for(int i=0;i<4;i++){char key[32];sprintf_s(key,"HDRProfile%d_%d",j,i);reshade::set_config_value(nullptr,gradeSection,key,profiles[j][i]);}
}
void loadAtmosphereGrade(bool loadTone){
 selectGradeSection(true);
 if(loadTone){activeGrade=0;reshade::get_config_value(nullptr,atmosphereSection,"HybridTone",activeGrade);activeGrade=std::clamp(activeGrade,0,3);}
 // Existing unsuffixed settings form the migration baseline; the selected tonemap overrides them.
 resetGradeDefaults();loadGrade();
 selectGradeSection();
 if(activeGrade!=0)loadGrade();
 lutPending=true;lutResult=0;
}
void changeAtmosphere(int next){
 if(next==atmosphere)return;
 saveGrade();atmosphere=next;reshade::set_config_value(nullptr,section,"AtmospherePreset",atmosphere);
 loadAtmosphereGrade(true);
}
void changeTone(int next){
 if(next==activeGrade)return;
 saveGrade();activeGrade=next;
 reshade::set_config_value(nullptr,atmosphereSection,"HybridTone",activeGrade);
 loadAtmosphereGrade(false);
}
void updateAtmosphere(){
 auto grade=proxyFn<void(*)(float,float,float,float)>("RivalsHybridGrade");
 auto tone=proxyFn<void(*)(int)>("RivalsHybridTone");
 if(grade)grade(nativeGain,nativeBloom,nativeGrain,nativeVig);
 if(tone)tone(activeGrade);
 auto ao=proxyFn<void(*)(float,float)>("RivalsHybridAO");
 if(ao)ao(nativeAoRadius,nativeAoPower);
 auto nativeGrade=proxyFn<void(*)(const float*)>("RivalsHybridSceneGrade");
 if(nativeGrade){
    float v[16]={tone_enabled?1.f:0.f,exposure*.01f,contrast*.01f,shadows*.01f,highlights*.01f,
        saturation*.01f,gamma*.01f,warmth*.01f,ca*.1f,shoulder*.01f,glowAmount*.01f,float(glowRadius),
        vig*.01f,radV*.01f,float(extraCurve),curveMix};
    nativeGrade(v);
 }
 auto flare=proxyFn<void(*)(int)>("RivalsHybridSunFlare");
 if(flare)flare(suppressSunFlare?1:0);
 if(!lutPending)return;
 auto fn=proxyFn<int(*)(int,float)>("RivalsHybridAtmosphere");
 if(fn){lutResult=fn(atmosphere<=20?atmosphere:0,lutStrength);lutPending=lutResult==-1;}
 else lutResult=-1;
}
void overlay(effect_runtime*){
    std::lock_guard<std::recursive_mutex> lock(mutex);
    ImGui::TextUnformatted("NFS Rivals Enhanced Hybrid 0.36 EXP");

    if(ImGui::CollapsingHeader("Temporal antialiasing",ImGuiTreeNodeFlags_DefaultOpen)){
        if(ImGui::Combo("AA method",&temporalMethod,"DLAA (NGX)\0TAA (experimental)\0")){updateBridge(false);aaLab.clear();tryAA=true;aaFrames=nativeEvaluations=0;jitterTrace=24;taaFallbackFrames=taaAttempts=taaPresentTicks=0;lastTaaBlock[0]=0;reshade::set_config_value(nullptr,section,"TemporalMethod035",temporalMethod);if(temporalMethod==0&&!ngxDevice)ngxRequest=true;}
        if(temporalMethod==1){ImGui::TextUnformatted(smaaCoexist?"Passive TAA: camera matrices preferred; native velocity fallback optional.":"TAA requires native camera motion and game AA Off.");if(ImGui::Combo("TAA resolve",&taaResolveMode,"Classic 0.31\0SMAA-inspired enhanced\0SMAA coexist quality 0.34\0")){resetAA=true;jitterTrace=24;}if(taaResolveMode){bool changed=false;changed|=ImGui::SliderFloat("Spatial edge AA",&taaEdgeAA,0.f,1.f,"%.2f");changed|=ImGui::SliderFloat("Dual-gated history rejection",&taaReject,0.f,1.f,"%.2f");changed|=ImGui::SliderFloat("History detail compensation",&taaCompensation,0.f,.5f,"%.2f");if(taaResolveMode==2)changed|=ImGui::SliderFloat("Specular temporal stability",&taaSpecular,0.f,1.f,"%.2f");if(changed){resetAA=true;jitterTrace=24;}}if(ImGui::SliderFloat("TAA history weight",&taaFeedback,.50f,.97f,"%.2f"))resetAA=true;if(ImGui::Checkbox("Invert TAA sampling jitter",&taaInvertJitter))resetAA=true;if(ImGui::SliderFloat("Car sampling jitter",&taaCarJitter,-1.f,1.f,"%.2f")){resetAA=true;jitterTrace=24;}if(ImGui::SliderFloat("Car history clamp relaxation",&taaCarClamp,0.f,.5f,"%.2f")){resetAA=true;jitterTrace=24;}}
        if(ImGui::Checkbox("Enable temporal AA",&tryAA)){resetAA=true;updateBridge(false);reshade::set_config_value(nullptr,section,"TemporalEnabled035",tryAA);}
        if(temporalMethod==1){ImGui::Checkbox("TAA proof tint (green when executed)",&taaProofTint);if(ImGui::Checkbox("Allow native velocity fallback (EXP)",&taaVelocityFallback)){aaLab.clear();resetAA=true;}ImGui::Text("TAA attempts: %llu | resolved: %llu",taaAttempts,aaFrames);ImGui::Text("Matrix resolves: %llu | RG8 fallback: %llu",nativeEvaluations,taaFallbackFrames);ImGui::TextUnformatted(motionStatus);}
        ImGui::Text("%s | Evaluations: %llu",aaMsg,aaFrames);
        if(ImGui::Checkbox("Native camera motion (FP32)",&nativeMV)){resetAA=true;jitterTrace=24;updateBridge(false);reshade::set_config_value(nullptr,section,"TemporalNative035",nativeMV);}
        if(ImGui::Checkbox("Native SMAA T2x coexist (passive jitter)",&smaaCoexist)){updateBridge(false);aaLab.clear();resetAA=true;aaFrames=nativeEvaluations=taaFallbackFrames=taaAttempts=taaPresentTicks=0;jitterTrace=24;reshade::set_config_value(nullptr,section,"TemporalCoexist035",smaaCoexist);}
        if(smaaCoexist)ImGui::TextUnformatted("Set game AA to SMAA T2x. Native jitter is read only; no custom jitter injection.");
        if(nativeMV){
            if(!smaaCoexist&&ImGui::Checkbox("8-phase projection jitter (EXP)",&jitterEnabled))resetAA=true;
            if(!smaaCoexist&&jitterEnabled&&ImGui::SliderFloat("Jitter amplitude",&jitterStrength,.1f,1.f))resetAA=true;
            const char* modes027[]={"Legacy -X -Y","Direct +X +Y","Invert Y +X -Y","Invert X -X +Y","Zero NGX offset"};
            bool changed027=ImGui::Combo("NGX convention",&ngxMode,modes027,5);
            changed027|=ImGui::Checkbox("Pass jitter to camera MV shader",&adjustMV027);
            changed027|=ImGui::Checkbox("Zero motion (parked test only)",&zeroMotion027);
            changed027|=ImGui::Combo("Temporal velocity source",&velocitySource031,"Camera + car suppression (0.30)\0Camera + native car velocity\0Native velocity full scene (diagnostic)\0");
            if(velocitySource031!=0) changed027|=ImGui::SliderFloat("Native velocity scale / sign",&nativeScale031,-2.f,2.f,"%.2f");
            changed027|=ImGui::SliderFloat("Chase-car history stabilization (EXP)",&vehicleHistoryStrength,0.f,1.f,"%.2f");
            if(ImGui::IsItemHovered()) ImGui::SetTooltip("Blends masked car motion toward the selected source. The native mask and native velocity are not verified object IDs or rigid-body vectors.");
            if(changed027){resetAA=true;jitterTrace=24;}
            ImGui::Combo("DLAA output comparison",&dlaaOutputMode,"DLAA full scene\0Raw scene (jitter stays active)\0Split: raw left / DLAA right\0Raw protected car\0Spatial AA protected car\0");
            if(ImGui::IsItemHovered()) ImGui::SetTooltip("Keeps NGX and raster jitter active. Raw-car modes use the original protected-alpha mask, not verified object IDs. Spatial mode filters high-contrast edges only.");
            if(ImGui::Button("Trace 24 jitter frames"))jitterTrace=24;
            ImGui::Text("Native frames: %llu | jitter: %.3f, %.3f px",nativeEvaluations,lastJitterX,lastJitterY);
        }
        if(ImGui::TreeNode("DLAA advanced / diagnostics")){
            ImGui::TextUnformatted(motionStatus);
            ImGui::TextUnformatted(ngxRequest?"Waiting for validated scene draw":ngxStatus);
            ImGui::TextUnformatted(smaaCoexist?"Use game SMAA T2x, 100% scale. Native jitter capture only.":"Use game AA Off, 100% scale. Jitter arms after a native evaluation.");
            ImGui::Checkbox("Auto initialize NGX",&hybridAuto);
            ImGui::SliderInt("NGX delay (seconds)",&hybridDelay,5,60);
            if(ImGui::Checkbox("Reversed depth (legacy path)",&inverted)){aaLab.clear();resetAA=true;}
            if(ImGui::SliderFloat("Legacy RG8 MV scale",&aaScale,-2.f,2.f))resetAA=true;
            if(ImGui::Button("Reset history"))resetAA=true;
            ImGui::SameLine();if(ImGui::Button("Retry NGX")){aaLab.clear();tryAA=true;ngxRequest=!ngxDevice;hybridManual=!ngxDevice;aaFrames=nativeEvaluations=0;}
            if(!ngxDevice&&ImGui::Button("Check NGX after delay")){ngxRequest=true;hybridManual=true;}
            if(ImGui::Button("Capture 8 scene draws")){inquiryLeft=8;log("[DLAA-Inquiry] armed");}
            ImGui::TreePop();
        }
    }
    if(ImGui::CollapsingHeader("Vector Motion Blur 2.0")){
        if(ImGui::Combo("Motion blur",&mode,"Original\0Off\0Vector 2.0\0Velocity debug\0Native mask debug\0Alpha repair\0Alpha vs motion\0"))
            reshade::set_config_value(nullptr,section,"Mode",mode);
        if(ImGui::Combo("Quality",&quality,"Performance (8)\0Quality (16)\0"))reshade::set_config_value(nullptr,section,"QualityV3",quality);
        if(ImGui::SliderInt("Intensity",&intensity,0,400,"%d%%"))reshade::set_config_value(nullptr,section,"Intensity",intensity);
        if(ImGui::TreeNode("Shutter & rejection")){
            if(ImGui::SliderInt("Max shutter length (px)",&max_pixels,8,256))reshade::set_config_value(nullptr,section,"MaxPixels",max_pixels);
            if(ImGui::SliderInt("Native mask rejection",&native_rejection,0,100,"%d%%"))reshade::set_config_value(nullptr,section,"NativeRejectionV3",native_rejection);
            if(ImGui::SliderInt("Automatic vector rejection",&flow_rejection,0,100,"%d%%"))reshade::set_config_value(nullptr,section,"FlowRejectionV3",flow_rejection);
            if(ImGui::SliderInt("Shutter softness",&shutter_softness,0,100,"%d%%"))reshade::set_config_value(nullptr,section,"ShutterSoftnessV3",shutter_softness);
            if(ImGui::SliderInt("Shutter length",&length_scale,25,250,"%d%%"))reshade::set_config_value(nullptr,section,"LengthScale",length_scale);
            if(ImGui::SliderInt("Depth rejection",&depth_rejection,0,100,"%d%%"))reshade::set_config_value(nullptr,section,"Depth",depth_rejection);
            if(ImGui::Button("Reset VMB defaults")){
                native_rejection=10;flow_rejection=25;depth_rejection=0;shutter_softness=55;quality=1;length_scale=100;intensity=100;max_pixels=96;
                reshade::set_config_value(nullptr,section,"NativeRejectionV3",native_rejection);
                reshade::set_config_value(nullptr,section,"FlowRejectionV3",flow_rejection);
                reshade::set_config_value(nullptr,section,"Depth",depth_rejection);
                reshade::set_config_value(nullptr,section,"ShutterSoftnessV3",shutter_softness);
                reshade::set_config_value(nullptr,section,"QualityV3",quality);
                reshade::set_config_value(nullptr,section,"LengthScale",length_scale);
                reshade::set_config_value(nullptr,section,"Intensity",intensity);
                reshade::set_config_value(nullptr,section,"MaxPixels",max_pixels);
            }
            ImGui::TreePop();
        }
        ImGui::Text("Matched %u | Rendered %u | Fallback %u",matched,applied,fallback);
    }
    if(ImGui::CollapsingHeader("Grading & atmosphere",ImGuiTreeNodeFlags_DefaultOpen)){
        const char* names[]={"Game default","Coastal Midday","Coastal Night","Coastal Sunrise","Coastal Sunset","Coastal Dawn","Coastal Storm Dusk","Desert Morning","Desert Midday","Desert Evening","Desert Sunrise","Desert Sunset","Desert Dusk","Desert Night","Forest Midday","Forest Night","Mountain Morning","Mountain Midday","Mountain Evening","Mountain Sunrise","Mountain Dusk","Rockport custom"};
        int next=activeGrade;
        if(ImGui::Combo("Tonemapper preset",&next,"Follow game\0AgX\0GT7\0Stock\0"))changeTone(next);
        int nextAtmo=atmosphere;
        if(ImGui::Combo("Atmosphere",&nextAtmo,names,22))changeAtmosphere(nextAtmo);
        if(atmosphere>0&&atmosphere<=20){
            if(ImGui::SliderFloat("Atmosphere LUT blend",&lutStrength,0.f,1.f)){lutPending=true;reshade::set_config_value(nullptr,gradeSection,"LutStrength",lutStrength);}
            if(lutResult<0)ImGui::TextUnformatted(lutResult==-2?"Native LUT unavailable":"Waiting for native LUT bridge");
        }
        ImGui::TextUnformatted("Each tonemapper + atmosphere combination has independent saved settings.");
        if(ImGui::Button("Save preset"))saveGrade();
        ImGui::SameLine();if(ImGui::Button("Reset preset")){resetGradeDefaults();saveGrade();lutPending=true;}

        if(ImGui::Checkbox("Enable scene grading",&tone_enabled))reshade::set_config_value(nullptr,gradeSection,"ToneEnabled",tone_enabled);
        if(ImGui::SliderInt("Exposure (0.01 EV)",&exposure,-300,300))reshade::set_config_value(nullptr,gradeSection,"Exposure",exposure);
        if(ImGui::SliderInt("Contrast",&contrast,-100,100,"%d%%"))reshade::set_config_value(nullptr,gradeSection,"Contrast",contrast);
        if(ImGui::SliderInt("Shadows",&shadows,-100,100,"%d%%"))reshade::set_config_value(nullptr,gradeSection,"Shadows",shadows);
        if(ImGui::SliderInt("Highlights",&highlights,-100,100,"%d%%"))reshade::set_config_value(nullptr,gradeSection,"Highlights",highlights);
        if(ImGui::SliderInt("Saturation",&saturation,0,200,"%d%%"))reshade::set_config_value(nullptr,gradeSection,"Saturation",saturation);
        if(ImGui::SliderInt("Gamma",&gamma,60,160,"%d%%"))reshade::set_config_value(nullptr,gradeSection,"Gamma",gamma);
        if(ImGui::SliderInt("Temperature",&warmth,-100,100,"%d%%"))reshade::set_config_value(nullptr,gradeSection,"Warmth",warmth);
        if(ImGui::SliderInt("Highlight shoulder",&shoulder,0,100,"%d%%"))reshade::set_config_value(nullptr,gradeSection,"Shoulder",shoulder);

        ImGui::Separator();ImGui::TextUnformatted("Light & bloom");
        if(ImGui::SliderFloat("Native light gain",&nativeGain,.1f,3.f))reshade::set_config_value(nullptr,gradeSection,"NativeGain",nativeGain);
        if(ImGui::SliderFloat("Native bloom gain",&nativeBloom,0.f,4.f))reshade::set_config_value(nullptr,gradeSection,"NativeBloom",nativeBloom);
        if(ImGui::SliderInt("Soft bloom intensity",&glowAmount,0,200,"%d%%"))reshade::set_config_value(nullptr,gradeSection,"glowAmount",glowAmount);
        if(ImGui::SliderInt("Soft bloom radius",&glowRadius,1,12))reshade::set_config_value(nullptr,gradeSection,"glowRadius",glowRadius);
        int flare=suppressSunFlare?1:0;
        if(ImGui::Combo("Native sun flare",&flare,"Game default\0Off\0")){suppressSunFlare=flare!=0;reshade::set_config_value(nullptr,gradeSection,"SuppressSunFlare",suppressSunFlare);}
        if(ImGui::IsItemHovered())ImGui::SetTooltip("Native intensity not mapped yet; this controls the verified enable flag only.");

        ImGui::Separator();ImGui::TextUnformatted("Lens effects");
        if(ImGui::SliderInt("Chromatic aberration (0.1 px)",&ca,0,50))reshade::set_config_value(nullptr,gradeSection,"CA",ca);
        if(ImGui::SliderFloat("Peripheral defocus (corner px)",&edgeBlur,0.f,4.f))reshade::set_config_value(nullptr,gradeSection,"EdgeBlur",edgeBlur);
        if(ImGui::SliderFloat("Peripheral defocus inner radius",&edgeStart,.3f,.9f))reshade::set_config_value(nullptr,gradeSection,"EdgeStart",edgeStart);
        if(ImGui::SliderInt("Vignette",&vig,0,100,"%d%%"))reshade::set_config_value(nullptr,gradeSection,"vig",vig);
        if(ImGui::SliderInt("Vignette radius",&radV,0,130,"%d%%"))reshade::set_config_value(nullptr,gradeSection,"radV",radV);
        if(ImGui::SliderFloat("Native grain gain",&nativeGrain,0.f,2.f))reshade::set_config_value(nullptr,gradeSection,"NativeGrain",nativeGrain);

        ImGui::Separator();ImGui::TextUnformatted("Haze & ambient occlusion");
        if(ImGui::SliderFloat("Haze intensity",&haze,0.f,1.f))reshade::set_config_value(nullptr,gradeSection,"Haze",haze);
        if(ImGui::SliderFloat("Haze start (m)",&hazeStart,0.f,200.f))reshade::set_config_value(nullptr,gradeSection,"HazeStart",hazeStart);
        if(ImGui::SliderFloat("Fog half-distance (m)",&fogRange,5.f,400.f))reshade::set_config_value(nullptr,gradeSection,"FogRange",fogRange);
        if(ImGui::SliderFloat("Haze tint (cool / warm)",&hazeTint,-1.f,1.f))reshade::set_config_value(nullptr,gradeSection,"HazeTint",hazeTint);
        if(ImGui::SliderFloat("Native VBAO intensity",&nativeAoPower,.1f,2.f))reshade::set_config_value(nullptr,gradeSection,"NativeAoPower",nativeAoPower);
        if(ImGui::SliderFloat("Native VBAO radius",&nativeAoRadius,.25f,2.f))reshade::set_config_value(nullptr,gradeSection,"NativeAoRadius",nativeAoRadius);
        if(ImGui::SliderInt("Extra AO intensity",&aoPower,0,200,"%d%%"))reshade::set_config_value(nullptr,gradeSection,"ExtraAoStrength",aoPower);
        if(ImGui::SliderInt("Extra AO radius (cm)",&aoRadius,10,140))reshade::set_config_value(nullptr,gradeSection,"ExtraAoRadius",aoRadius);
        if(ImGui::Checkbox("Horizon AO (EXP)",&horizon))reshade::set_config_value(nullptr,gradeSection,"HorizonAO",horizon);

        if(ImGui::TreeNode("Advanced grading / diagnostics")){
            if(ImGui::Combo("Extra scene curve",&extraCurve,"Neutral\0Reinhard\0ACES approximation\0Hable filmic\0"))reshade::set_config_value(nullptr,gradeSection,"Curve",extraCurve);
            if(ImGui::SliderFloat("Curve blend",&curveMix,0.f,1.f))reshade::set_config_value(nullptr,gradeSection,"CurveMix",curveMix);
            if(ImGui::SliderFloat("Native vignette gain",&nativeVig,0.f,3.f))reshade::set_config_value(nullptr,gradeSection,"NativeVig",nativeVig);
            if(activeGrade==1||activeGrade==2){
                auto q=profiles[activeGrade];
                ImGui::TextUnformatted("Legacy HDR trims (pre-tonemap)");
                if(ImGui::SliderFloat("HDR edge CA (px)",q,0,5))saveGrade();
                if(ImGui::SliderFloat("HDR saturation trim",q+1,-1,1))saveGrade();
                if(ImGui::SliderFloat("HDR exposure trim EV",q+2,-3,3))saveGrade();
                if(ImGui::SliderFloat("HDR highlight rolloff",q+3,0,1))saveGrade();
                if(ImGui::Button("Reset legacy trims")){for(int i=0;i<4;i++)q[i]=0;saveGrade();}
            }
            ImGui::RadioButton("Normal preview",&previewInput,0);
            ImGui::RadioButton("AO only",&previewInput,1);
            ImGui::RadioButton("DLAA motion / mask input",&previewInput,2);
            ImGui::Text("Legacy grade: %s | HDR %u | FXAA %u | fallback %u",toneStatus,toneApplied,fxaaApplied,toneFallback);
            ImGui::TextUnformatted("Native grade: AgX/GT7. Haze, extra AO and peripheral defocus: Vector or Off; keep game motion blur enabled.");
            ImGui::TreePop();
        }
    }
    updateAtmosphere();
}

}
extern "C" __declspec(dllexport) const char *NAME="NFS Rivals Enhanced";
extern "C" __declspec(dllexport) const char *DESCRIPTION="Rivals v0.4: VMB, HDR grade and pre-FXAA fallback, CA.";
extern "C" __declspec(dllexport) bool AddonInit(HMODULE addon,HMODULE reshade_module){
    if(!reshade::register_addon(addon,reshade_module))return false;
    reshade::get_config_value(nullptr,section,"TemporalMethod035",temporalMethod);temporalMethod=std::clamp(temporalMethod,0,1);
    reshade::get_config_value(nullptr,section,"TemporalEnabled035",tryAA);
    reshade::get_config_value(nullptr,section,"TemporalNative035",nativeMV);
    reshade::get_config_value(nullptr,section,"TemporalCoexist035",smaaCoexist);
    reshade::get_config_value(nullptr,section,"Mode",mode);mode=std::clamp(mode,0,4);
    reshade::get_config_value(nullptr,section,"QualityV3",quality);quality=std::clamp(quality,0,1);
    reshade::get_config_value(nullptr,section,"Intensity",intensity);intensity=std::clamp(intensity,0,400);
    reshade::get_config_value(nullptr,section,"MaxPixels",max_pixels);max_pixels=std::clamp(max_pixels,8,256);
    reshade::get_config_value(nullptr,section,"Depth",depth_rejection);depth_rejection=std::clamp(depth_rejection,0,100);
    // Migrate old disabled protection/rejection settings without carrying over the former binary full-strength default.
    bool oldMask=true,oldFlow=true;reshade::get_config_value(nullptr,section,"NativeMask",oldMask);reshade::get_config_value(nullptr,section,"AutoFlow",oldFlow);
    if(!oldMask)native_rejection=0;if(!oldFlow)flow_rejection=0;
    reshade::get_config_value(nullptr,section,"NativeRejectionV3",native_rejection);native_rejection=std::clamp(native_rejection,0,100);
    reshade::get_config_value(nullptr,section,"FlowRejectionV3",flow_rejection);flow_rejection=std::clamp(flow_rejection,0,100);
    reshade::get_config_value(nullptr,section,"ShutterSoftnessV3",shutter_softness);shutter_softness=std::clamp(shutter_softness,0,100);
    reshade::get_config_value(nullptr,section,"LengthScale",length_scale);length_scale=std::clamp(length_scale,25,250);
    reshade::get_config_value(nullptr,section,"AtmospherePreset",atmosphere);
    atmosphere=std::clamp(atmosphere,0,21);
    loadAtmosphereGrade(true);
    reshade::register_event<Event::init_pipeline>(init_pipeline);
    reshade::register_event<Event::destroy_pipeline>(destroy_pipeline);
    reshade::register_event<Event::bind_pipeline>(bind_pipeline);
    reshade::register_event<Event::destroy_command_list>(destroy_cmd);
    reshade::register_event<Event::destroy_device>(destroy_device);
    reshade::register_event<Event::draw>(draw);
    reshade::register_event<Event::draw_indexed>(draw_indexed);
    reshade::register_event<Event::reshade_present>(present);
    reshade::register_overlay("NFS Rivals Enhanced",overlay);
    log("[Rivals] Enhanced Hybrid 0.36 EXP VMB + HDR/FXAA grade loaded; DLAA / VMB / grading sections.");
    return true;
}
extern "C" __declspec(dllexport) void AddonUninit(HMODULE addon,HMODULE reshade_module){
    reshade::unregister_overlay("NFS Rivals Enhanced",overlay);
    reshade::unregister_event<Event::init_pipeline>(init_pipeline);
    reshade::unregister_event<Event::destroy_pipeline>(destroy_pipeline);
    reshade::unregister_event<Event::bind_pipeline>(bind_pipeline);
    reshade::unregister_event<Event::destroy_command_list>(destroy_cmd);
    reshade::unregister_event<Event::destroy_device>(destroy_device);
    reshade::unregister_event<Event::draw>(draw);
    reshade::unregister_event<Event::draw_indexed>(draw_indexed);
    reshade::unregister_event<Event::reshade_present>(present);
    updateBridge(false);
    if(auto scene=proxyFn<void(*)(int)>("RivalsHybridScenePassRequest"))scene(0);
    if(auto flare=proxyFn<void(*)(int)>("RivalsHybridSunFlare"))flare(0);
    if(auto lut=proxyFn<int(*)(int,float)>("RivalsHybridAtmosphere"))lut(0,1.f);
    if(auto nativeGrade=proxyFn<void(*)(const float*)>("RivalsHybridSceneGrade")){float v[16]{};nativeGrade(v);}
    captured.clear();resources.clear();bound.clear();known.clear();
    reshade::unregister_addon(addon,reshade_module);
}

