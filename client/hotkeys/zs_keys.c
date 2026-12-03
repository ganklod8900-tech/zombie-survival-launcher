// Physical M/Alt bridge for the launcher's hash-pinned SA-MP 0.3.7-R5 client.
// Layout/offset provenance: BlastHack SAMP-API (MIT), see THIRD_PARTY_NOTICES.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>
#include <stdint.h>
#include <string.h>
#include <wchar.h>
#include "key_policy.h"
static uintptr_t samp;
static HWND game_window;
static WNDPROC original_proc;
static ZS_KeyState keys;
static wchar_t ini[MAX_PATH];
static UINT menu_key='M', interact_key=VK_MENU;
static const unsigned char samp_sha[32]={0xb7,0x2b,0x5d,0xbe,0x72,0x5f,0x81,0x86,0x4c,0xa3,0xf7,0x8b,0xc7,0x06,0x3b,0xda,0x56,0xcc,0x05,0xfc,0x71,0x88,0xaf,0x82,0x2f,0xa7,0xa7,0x54,0x43,0x25,0x53,0xa2};
static int memory(uintptr_t at,void *out,SIZE_T size) {SIZE_T got=0;return ReadProcessMemory(GetCurrentProcess(),(void*)at,out,size,&got)&&got==size;}
static uintptr_t pointer(uintptr_t at){uintptr_t value=0;memory(at,&value,sizeof value);return value;}
static int integer(uintptr_t at){int value=0;memory(at,&value,sizeof value);return value;}
static int verified_samp(HMODULE module) {
 wchar_t path[MAX_PATH];if(!GetModuleFileNameW(module,path,MAX_PATH))return 0;
 HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,0,OPEN_EXISTING,0,0);if(file==INVALID_HANDLE_VALUE)return 0;
 BCRYPT_ALG_HANDLE algorithm=0;BCRYPT_HASH_HANDLE hash=0;unsigned char digest[32],buffer[32768];DWORD count;int valid=0;
 if(BCryptOpenAlgorithmProvider(&algorithm,BCRYPT_SHA256_ALGORITHM,0,0)<0)goto done;
 if(BCryptCreateHash(algorithm,&hash,0,0,0,0,0)<0)goto done;
 for(;;){if(!ReadFile(file,buffer,sizeof buffer,&count,0))goto done;if(!count)break;if(BCryptHashData(hash,buffer,count,0)<0)goto done;}
 if(BCryptFinishHash(hash,digest,sizeof digest,0)>=0)valid=!memcmp(digest,samp_sha,32);
 done:if(hash)BCryptDestroyHash(hash);if(algorithm)BCryptCloseAlgorithmProvider(algorithm,0);CloseHandle(file);return valid;
}
static int configured_server(uintptr_t net) {
 if(!net||integer(net+973)!=5)return 0;
 char host[257]={0},allowed[1024]={0};wchar_t wide_allowed[1024]={0};if(!memory(net+48,host,256))return 0;
 if(GetPrivateProfileIntW(L"keys",L"Port",0,ini)!=(UINT)integer(net+565))return 0;
 GetPrivateProfileStringW(L"keys",L"Hosts",L"",wide_allowed,1024,ini);if(!WideCharToMultiByte(CP_UTF8,0,wide_allowed,-1,allowed,sizeof allowed,0,0))return 0;
 char *part=allowed;while(*part){char *end=strchr(part,';');if(end)*end=0;if(!_stricmp(part,host))return 1;if(!end)break;part=end+1;}
 return 0;
}
#include "zs_text.h"
static UINT install_text_message;
static int blocked(uintptr_t input) {
 uintptr_t dialog=pointer(samp+0x26EB50),game=pointer(samp+0x26EBAC);
 if(!input||integer(input+5344)||!dialog||integer(dialog+40)||!game)return 1;
 typedef BOOL(__attribute__((thiscall))*MenuVisible)(void*);
 return ((MenuVisible)(samp+0xA0920))((void*)game)!=0;
}
static void send_command(uintptr_t input,const char *command) {
 typedef void(__attribute__((thiscall))*Send)(void*,const char*);
 ((Send)(samp+0x69900))((void*)input,command);
}
static LRESULT CALLBACK window_proc(HWND window,UINT message,WPARAM w,LPARAM l) {
 if(message==ui_ready_message&&ui_ready_message){
  uintptr_t input=pointer(samp+0x26EB84);
  if(input&&ui_server()&&w>0&&w<=99999999){
   char command[32];snprintf(command,sizeof command,"/zsui %lu scene2 scene3",(unsigned long)w);
   send_command(input,command);
  }
  return 0;
 }
 if(message==install_text_message&&install_text_message){if(!text_bridge)install_text_bridge();return 0;}
 if(message==WM_ACTIVATEAPP&&!w)zs_key_action(&keys,3,0,0,0,0,0,GetTickCount());
 int down=message==WM_KEYDOWN||message==WM_SYSKEYDOWN;
 int up=message==WM_KEYUP||message==WM_SYSKEYUP;
 if((down||up)&&(w==VK_F9||w==VK_F10)&&(GetAsyncKeyState(VK_CONTROL)&0x8000)&&
    GetForegroundWindow()==window&&ui_server()&&!blocked(pointer(samp+0x26EB84))) {
  if(down&&!(l&(1L<<30))&&w==VK_F9) toggle_route_benchmark();
  if(down&&!(l&(1L<<30))&&w==VK_F10){
   graphics_compare=!graphics_compare;
   atmosphere_drawn_at=world_drawn_at=graphics_sample_started=0;
   graphics_grade_state=graphics_compare?GRADE_DISABLED:GRADE_WAITING;
   write_graphics_report(0,0);
  }
  return 0;
 }
 if((down||up)&&(w==menu_key||w==interact_key||keys.alt_owned)) {
  int active=GetForegroundWindow()==window&&configured_server(pointer(samp+0x26EB94));
  uintptr_t input=pointer(samp+0x26EB84);
  int mods=(GetAsyncKeyState(VK_CONTROL)&0x8000)||(GetAsyncKeyState(VK_SHIFT)&0x8000)||(GetAsyncKeyState(VK_LWIN)&0x8000)||(GetAsyncKeyState(VK_RWIN)&0x8000)||(GetAsyncKeyState(VK_TAB)&0x8000);
  int quick=interact_key==VK_MENU&&keys.alt_owned&&w>='1'&&w<='3';
  if(w!=VK_MENU&&(GetAsyncKeyState(VK_MENU)&0x8000)&&!quick)mods=1;
  int owned=(w==menu_key&&keys.m_owned)||(w==interact_key&&keys.alt_owned);
  int action=zs_key_action_for(&keys,down?1:2,(int)w,(l&(1L<<30))!=0,active,blocked(input),mods,GetTickCount(),menu_key,interact_key);
  if(action){
   static const char *commands[]={"/menu","/interact","/quickuse 1","/quickuse 2","/quickuse 3"};
   send_command(input,commands[action-1]);return 0;
  }
  if(quick&&active&&!mods&&!blocked(input))return 0;
  if(active&&!mods&&((w==menu_key&&(owned||keys.m_owned))||(w==interact_key&&(owned||keys.alt_owned))))return 0;
 }
 return CallWindowProcA(original_proc,window,message,w,l);
}
static BOOL CALLBACK find_window(HWND window,LPARAM unused) {
 (void)unused;DWORD process=0;GetWindowThreadProcessId(window,&process);RECT rect;
 if(process==GetCurrentProcessId()&&!GetWindow(window,GW_OWNER)&&IsWindowVisible(window)&&GetClientRect(window,&rect)&&rect.right>320&&rect.bottom>200){game_window=window;return FALSE;}return TRUE;
}
static DWORD WINAPI initialise(void *unused) {
 (void)unused;HMODULE module=0;for(int i=0;i<1800&&!module;i++){module=GetModuleHandleA("samp.dll");if(!module)Sleep(100);}
 if(!module||!verified_samp(module))return 0;samp=(uintptr_t)module;
 graphics_world=GetPrivateProfileIntW(L"graphics",L"World",1,ini)==1;
 graphics_disabled=GetPrivateProfileIntW(L"graphics",L"Disabled",0,ini)&127u;
 graphics_profile=GetPrivateProfileIntW(L"graphics",L"Preset",0,ini);
 graphics_strength=GetPrivateProfileIntW(L"graphics",L"Effects",100,ini);
 graphics_brightness=GetPrivateProfileIntW(L"graphics",L"Brightness",100,ini);
 if(graphics_strength>100)graphics_strength=100;
 if(graphics_brightness<90||graphics_brightness>115)graphics_brightness=100;
 install_text_message=RegisterWindowMessageW(L"ZS.InstallUnicodeText.1");
 ui_ready_message=RegisterWindowMessageW(L"ZS.GameInterfaceReady.1");
 UINT configured=GetPrivateProfileIntW(L"keys",L"Menu",'M',ini);
 if(configured=='M'||configured=='J'||configured=='K')menu_key=configured;
 configured=GetPrivateProfileIntW(L"keys",L"Interact",VK_MENU,ini);
 if(configured==VK_MENU||configured=='E'||configured=='U')interact_key=configured;
 for(;;){if(!IsWindow(game_window)){game_window=0;EnumWindows(find_window,0);if(game_window){original_proc=(WNDPROC)GetWindowLongPtrA(game_window,GWLP_WNDPROC);if(!original_proc){game_window=0;continue;}SetLastError(0);WNDPROC previous=(WNDPROC)SetWindowLongPtrA(game_window,GWLP_WNDPROC,(LONG_PTR)window_proc);if(previous){
  original_proc=previous;
  if(install_text_message)PostMessageW(game_window,install_text_message,0,0);
 }else game_window=0;}}Sleep(1000);}
}
// Pure-policy exports exercised on Windows without GTA or the SAMP client.
static ZS_KeyState test_keys;
__declspec(dllexport) void WINAPI ZS_TestReset(void){test_keys=(ZS_KeyState){0};}
__declspec(dllexport) int WINAPI ZS_TestKey(int event,int key,int repeat,int active,int is_blocked,int modifiers,uint32_t now){return zs_key_action(&test_keys,event,key,repeat,active,is_blocked,modifiers,now);}
__declspec(dllexport) int WINAPI ZS_TestRemapped(int event,int key,int repeat,int active,int is_blocked,int modifiers,uint32_t now){
 return zs_key_action_for(&test_keys,event,key,repeat,active,is_blocked,modifiers,now,'J','E');
}
__declspec(dllexport) int WINAPI ZS_TestDecodeRussian(void) {
 wchar_t text[8];
 const char sample[]="!ZST!\xD0\xA0\xD1\x8E\xD0\xBA";
 return decode_ui(sample,text,8)==3 && text[0]==0x0420 && text[1]==0x044E && text[2]==0x043A
     && decode_ui("!ZSM!120:\xD0\xA0",text,8)==1 && text[0]==0x0420
     && !decode_ui("!ZSM!120oops",text,8) && !decode_ui("!ZSU!\xD0",text,8) && !decode_ui("ordinary text",text,8);
}
__declspec(dllexport) int WINAPI ZS_TestHudAnimation(void) {
 unsigned row,value,width;
 if(!decode_bar("3:25:190",&row,&value,&width) || row!=3 || value!=25 || width!=190 ||
    decode_bar("4:25:190",&row,&value,&width) || decode_bar("3:101:160",&row,&value,&width)) return 0;
 ZS_HudBar bar={0};
 float start=hud_bar_progress(&bar,100,100);
 float moving=hud_bar_progress(&bar,10,200);
 float reset=hud_bar_progress(&bar,10,1300);
 return start==100.0f && moving<100.0f && moving>10.0f && reset==10.0f;
}
__declspec(dllexport) int WINAPI ZS_TestCyrillicFont(void) {
 HDC dc=CreateCompatibleDC(NULL);
 if(!dc)return 0;
 HFONT font=CreateFontW(-20,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
                        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Segoe UI");
 if(!font){DeleteDC(dc);return 0;}
 HGDIOBJ previous=SelectObject(dc,font);
 WORD glyphs[3];
 const wchar_t sample[]={0x0420,0x044E,0x043A};
 DWORD count=GetGlyphIndicesW(dc,sample,3,glyphs,GGI_MARK_NONEXISTING_GLYPHS);
 SelectObject(dc,previous);DeleteObject(font);DeleteDC(dc);
 return count==3 && glyphs[0]!=0xFFFF && glyphs[1]!=0xFFFF && glyphs[2]!=0xFFFF;
}
BOOL WINAPI DllMain(HINSTANCE instance,DWORD reason,LPVOID reserved) {
 (void)reserved;if(reason!=DLL_PROCESS_ATTACH)return TRUE;DisableThreadLibraryCalls(instance);
 wchar_t path[MAX_PATH];if(!GetModuleFileNameW(0,path,MAX_PATH))return TRUE;wchar_t *name=wcsrchr(path,L'\\');if(!name||_wcsicmp(name+1,L"gta_sa.exe"))return TRUE;
 if((size_t)(name-path)+sizeof(L"zs-graphics-status.txt")/sizeof(wchar_t)+1>MAX_PATH)return TRUE;
 name[1]=0;
 wcscpy(ini,path);wcscat(ini,L"zs-hotkeys.ini");
 wcscpy(graphics_report_file,path);wcscat(graphics_report_file,L"zs-graphics-status.txt");
 HMODULE pinned;GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,(LPCSTR)instance,&pinned);
 HANDLE thread=CreateThread(0,0,initialise,0,0,0);if(thread)CloseHandle(thread);return TRUE;
}
