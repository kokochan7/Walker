#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>
#define assert(e) ((void)0)
#define _TRUNCATE ((size_t)-1)
typedef unsigned long DWORD;
typedef void* HWND;
typedef void* HANDLE;
typedef struct {void* data;} FILE;
typedef long long time_t;
struct tm {int tm_sec,tm_min,tm_hour,tm_mday,tm_mon,tm_year,tm_wday,tm_yday,tm_isdst;};
#define stdout ((FILE*)0)
#define stderr ((FILE*)0)
#define SEEK_END 2
#define SEEK_SET 0
extern "C" {
void* malloc(size_t); void free(void*); void* realloc(void*,size_t);
void* memcpy(void*,const void*,size_t);void* memmove(void*,const void*,size_t);void* memset(void*,int,size_t);int memcmp(const void*,const void*,size_t);void* memchr(const void*,int,size_t);
size_t strlen(const char*);int strcmp(const char*,const char*);int strncmp(const char*,const char*,size_t);char* strchr(const char*,int);char* strrchr(const char*,int);char* strstr(const char*,const char*);char* strcpy(char*,const char*);char* strncpy(char*,const char*,size_t);char* strcat(char*,const char*);size_t strspn(const char*,const char*);size_t strcspn(const char*,const char*);
long strtol(const char*,char**,int);unsigned long strtoul(const char*,char**,int);double atof(const char*);int atoi(const char*);
void qsort(void*,size_t,size_t,int(*)(const void*,const void*)); int abs(int);
int printf(const char*,...); int fprintf(FILE*,const char*,...); int vfprintf(FILE*,const char*,va_list); int vsnprintf(char*,size_t,const char*,va_list);int sscanf(const char*,const char*,...);int sprintf(char*,const char*,...);int fflush(FILE*);int fclose(FILE*);
long long _time64(long long*);int _localtime64_s(tm*,const time_t*);
#define time _time64
#define localtime_s _localtime64_s
#define FP1(x) double x(double);float x##f(float)
#define FP2(x) double x(double,double);float x##f(float,float)
FP1(fabs);FP1(sqrt);FP1(ceil);FP1(floor);FP1(acos);FP1(asin);FP1(cos);FP1(sin);FP1(tan);FP1(log);FP1(log10);FP1(exp);FP1(round);FP2(atan2);FP2(fmod);FP2(pow);
}
extern "C" int _vsnprintf(char*,size_t,const char*,va_list);
