#pragma once
#include <Windows.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "PluginAbi.h"
#include "imgui.h"
typedef unsigned long long U64;
struct RGPoint {int32_t x,y;};
struct RGRect {int32_t l,t,r,b;};
struct RGInput {
    DWORD type;
    union {
        struct {int32_t x,y; DWORD data,flags,time; uintptr_t extra;} m;
        struct {unsigned short key,scan;DWORD flags,time;uintptr_t extra;} k;
    };
};
static_assert(sizeof(RGInput)==40 && sizeof(PluginInfoAbi)==56);

// Safe append-only HostAbi tail check (SDK v6 contract: read tail pointers only
// when HostAbi::size_bytes covers the full pointer extent).
#define HAS_HOST_TAIL(h,field) ((h) && (h)->size_bytes >= offsetof(HostAbi, field) + sizeof((h)->field) && (h)->field != nullptr)

struct SRWLOCK_ABI { void* ptr; };
typedef DWORD (*ThreadProcFn)(void*);

extern "C" {
void* calloc(size_t,size_t);
__declspec(dllimport) U64 GetTickCount64();
__declspec(dllimport) HWND GetForegroundWindow();
__declspec(dllimport) short GetAsyncKeyState(int);
__declspec(dllimport) int GetClientRect(HWND,RGRect*);
__declspec(dllimport) DWORD GetWindowThreadProcessId(HWND,DWORD*);
__declspec(dllimport) int ClientToScreen(HWND,RGPoint*);
__declspec(dllimport) int GetSystemMetrics(int);
__declspec(dllimport) unsigned MapVirtualKeyW(unsigned,unsigned);
__declspec(dllimport) unsigned SendInput(unsigned,RGInput*,int);
__declspec(dllimport) HANDLE CreateFileW(const wchar_t*,DWORD,DWORD,void*,DWORD,DWORD,HANDLE);
__declspec(dllimport) DWORD GetFileSize(HANDLE,DWORD*);
__declspec(dllimport) int ReadFile(HANDLE,void*,DWORD,DWORD*,void*);
__declspec(dllimport) HANDLE OpenFileMappingW(DWORD,int,const wchar_t*);
__declspec(dllimport) void* MapViewOfFile(HANDLE,DWORD,DWORD,DWORD,size_t);
__declspec(dllimport) int UnmapViewOfFile(const void*);
__declspec(dllimport) int CloseHandle(HANDLE);
__declspec(dllimport) int MultiByteToWideChar(unsigned,DWORD,const char*,int,wchar_t*,int);
__declspec(dllimport) void ExitProcess(unsigned);
__declspec(dllimport) unsigned GetPrivateProfileIntW(const wchar_t*,const wchar_t*,int,const wchar_t*);
__declspec(dllimport) int WritePrivateProfileStringW(const wchar_t*,const wchar_t*,const wchar_t*,const wchar_t*);
__declspec(dllimport) HANDLE CreateThread(void*,size_t,ThreadProcFn,void*,DWORD,DWORD*);
__declspec(dllimport) DWORD WaitForSingleObject(HANDLE,DWORD);
__declspec(dllimport) HANDLE CreateEventW(void*,int,int,const wchar_t*);
__declspec(dllimport) int SetEvent(HANDLE);
__declspec(dllimport) void Sleep(DWORD);
__declspec(dllimport) void InitializeSRWLock(SRWLOCK_ABI*);
__declspec(dllimport) void AcquireSRWLockExclusive(SRWLOCK_ABI*);
__declspec(dllimport) void ReleaseSRWLockExclusive(SRWLOCK_ABI*);
}
void ImTextInitClassifiers();
#ifndef WALKER_HOST_TEST
extern "C" int _fltused=0;
void operator delete(void* p) noexcept {free(p);}
void operator delete(void* p,size_t) noexcept {free(p);}
using InitFunc=void(*)();
#pragma section(".CRT$XCA",read)
#pragma section(".CRT$XCZ",read)
__declspec(allocate(".CRT$XCA")) InitFunc crtStart[]={nullptr};
__declspec(allocate(".CRT$XCZ")) InitFunc crtEnd[]={nullptr};
static void Initialize(){
    for(auto f=crtStart+1;f<crtEnd;f++) if(*f)(*f)();
    ImTextInitClassifiers();
}

extern "C" float fabsf(float x){return __builtin_fabsf(x);}

// Match the UCRT entry points normally supplied by the MSVC inline stdio headers.
// Use legacy snprintf truncation semantics expected by Dear ImGui on Windows.
extern "C" {
int __stdio_common_vsprintf(U64, char*, size_t, const char*, void*, va_list);
int __stdio_common_vsscanf(U64, const char*, size_t, const char*, void*, va_list);
int _vsnprintf(char* buf,size_t len,const char* format,va_list args) {
    return __stdio_common_vsprintf(1,buf,len,format,nullptr,args);
}
int sscanf(const char* src,const char* format,...) {
    va_list args;
    va_start(args,format);
    int rc=__stdio_common_vsscanf(0,src,(size_t)-1,format,nullptr,args);
    va_end(args);
    return rc;
}
}
#endif
