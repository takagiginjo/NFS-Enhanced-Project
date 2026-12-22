#include <windows.h>
#include <d3dcompiler.h>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include "blur_shader.hpp"
#include "tone_shader.hpp"
#include "dlaa_motion.hpp"
bool check(const char *s,const char *entry,const char* target="ps_5_0"){
 ID3DBlob *code=nullptr,*errors=nullptr;
 HRESULT hr=D3DCompile(s,strlen(s),entry,nullptr,nullptr,entry,target,D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&code,&errors);
 if(errors){fprintf(stderr,"%s",static_cast<const char*>(errors->GetBufferPointer()));errors->Release();}
 if(code)code->Release();
 printf("%s: %s\n",entry,SUCCEEDED(hr)?"passed":"failed");
 return SUCCEEDED(hr);
}
int main(int argc,char** argv){
 bool ok=check(kShader,"mainPS")&&check(kToneShader,"gradePS")&&check(kDlaaMotion,"motionCS","cs_5_0")&&check(kTaaResolve,"taaCS","cs_5_0");
 if(argc>1){
   std::ifstream in(argv[1],std::ios::binary);
   std::string cpp((std::istreambuf_iterator<char>(in)),{});
   size_t begin=cpp.find("kTonemapCombineHlsl[]");
   begin=begin==std::string::npos?begin:cpp.find("R\"HLSL(",begin);
   size_t end=begin==std::string::npos?begin:cpp.find(")HLSL\"",begin);
   if(begin==std::string::npos||end==std::string::npos){fprintf(stderr,"Native shader extraction failed\n");return 1;}
   auto shader=cpp.substr(begin+7,end-(begin+7));
   ok=check(shader.c_str(),"VS_FullscreenTriangle","vs_5_0")&&ok;
   ok=check(shader.c_str(),"PS_TonemapFusedFast07")&&ok;
   ok=check(shader.c_str(),"PS_TonemapFusedUber")&&ok;
   ok=check(shader.c_str(),"CS_BakeGt7Lut","cs_5_0")&&ok;
   ok=check(shader.c_str(),"CS_BakeAgxLut","cs_5_0")&&ok;
 }
 return ok?0:1;
}
