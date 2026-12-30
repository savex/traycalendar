#include <windows.h>
#include <stdlib.h>
// test clock: starts at 2027-12-31 23:59:50 local
static void WINAPI FakeLocalTime(LPSYSTEMTIME o){static ULONGLONG t0=GetTickCount64();SYSTEMTIME b={2027,12,5,31,23,59,50,0};FILETIME f;SystemTimeToFileTime(&b,&f);ULARGE_INTEGER u;u.LowPart=f.dwLowDateTime;u.HighPart=f.dwHighDateTime;u.QuadPart+=(GetTickCount64()-t0)*10000;f.dwLowDateTime=u.LowPart;f.dwHighDateTime=u.HighPart;FileTimeToSystemTime(&f,o);}
#define GetLocalTime FakeLocalTime
// posted mouse messages have no real cursor behind them: do not auto-leave
#define TrackMouseEvent(p) (TRUE)
// screen scale to imitate, for example TC_DPI=144 for 150%
static UINT FakeDpi(){wchar_t b[8]={};GetEnvironmentVariableW(L"TC_DPI",b,8);int d=_wtoi(b);return d?d:96;}
#define PRIMARY_DPI() FakeDpi()
