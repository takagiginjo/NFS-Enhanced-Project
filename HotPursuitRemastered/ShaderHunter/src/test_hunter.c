/* Host-only logic test. Windows graphics and file operations are stubbed. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "hunter.c"
int K32EnumProcessModules(H a,H*b,U c,U*d){return 0;}
Q GetTickCount64(void){return 0;} H GetCurrentProcess(void){return 0;} U GetCurrentProcessId(void){return 1;}
void *GetProcAddress(H a,const char*b){return 0;} U GetModuleFileNameA(H a,char*b,U c){return 0;}
int DisableThreadLibraryCalls(H a){return 1;} int CreateDirectoryA(const char*a,H b){return 1;}
H CreateFileA(const char*a,U b,U c,H d,U e,U f,H g){return INVALID;}
int WriteFile(H a,const void*b,U c,U*d,H e){return 0;} int CloseHandle(H a){return 1;}
void AcquireSRWLockExclusive(void*a){} void ReleaseSRWLockExclusive(void*a){}
short GetAsyncKeyState(int a){return 0;} H GetForegroundWindow(void){return 0;} U GetWindowThreadProcessId(H a,U*b){*b=1;return 1;}
int main(void){
 const unsigned char bytes[]="123456789", bytes2[]="compute";
 assert(crc32(bytes,9)==0xcbf43926u);
 ShaderHead a={bytes,9}, b={bytes2,7}; Sub sa={PS,1,&a}, sb={CS,1,&b};
 H c=(H)(uintptr_t)0x1234, other=(H)(uintptr_t)0x5678;
 init_pipe(0,0,1,&sa,0x1000);init_pipe(0,0,1,&sa,0x1001);init_pipe(0,0,1,&sb,0x2000);
 assert(nsh==2 && lookup(0x1000)==1 && lookup(0x1001)==1 && lookup(0x2000)==2);
 bind_pipe(c,ST_PS,0x1000);bind_pipe(c,ST_CS,0x2000);bind_pipe(other,ST_PS,0);
 View v={0,0,1920,1080,0,1};Q rt=0x12345;bind_vp(c,0,1,&v);bind_rt(c,1,&rt,0);
 capture_begin();assert(!draw(c,3,1,0,0));assert(!draw_indexed(c,300,1,0,0,0));assert(!dispatch(c,4,5,1));assert(!draw(other,3,1,0,0));
 assert(nt==4 && nordered==2 && sh[1].calls==2 && sh[1].small==1 && trace[0].w==1920 && trace[0].rt==rt && trace[3].id==0);
 capture_end();assert(nf==2&&selected_id==1&&!skip);skip=true;
 assert(draw(c,3,1,0,0));assert(!dispatch(c,4,5,1));assert(!draw(other,3,1,0,0));
 filter=2;rebuild();assert(nf==1&&selected_id==2&&!skip);skip=true;assert(dispatch(c,4,5,1));assert(!draw(c,3,1,0,0));
 skip=false;destroy_pipe(0,0x1000);assert(!lookup(0x1000)&&lookup(0x1001)==1);destroy_context(c);assert(!context(c,false));
 puts("PASS: CRC, deduplication, handle map, context tracking, frame capture, filters, selective suppression, reset.");return 0;
}
