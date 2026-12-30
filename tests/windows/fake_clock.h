#include <windows.h>
#include <stdlib.h>
// test clock: starts at 2027-12-31 23:59:50 local, or at noon on TC_DATE (2027-03-08)
static void WINAPI FakeLocalTime(LPSYSTEMTIME o){static ULONGLONG t0=GetTickCount64();SYSTEMTIME b={2027,12,5,31,23,59,50,0};wchar_t e[16]={};if(GetEnvironmentVariableW(L"TC_DATE",e,16)){b.wYear=(WORD)_wtoi(e);b.wMonth=(WORD)_wtoi(e+5);b.wDay=(WORD)_wtoi(e+8);b.wHour=12;b.wMinute=b.wSecond=0;}FILETIME f;SystemTimeToFileTime(&b,&f);ULARGE_INTEGER u;u.LowPart=f.dwLowDateTime;u.HighPart=f.dwHighDateTime;u.QuadPart+=(GetTickCount64()-t0)*10000;f.dwLowDateTime=u.LowPart;f.dwHighDateTime=u.HighPart;FileTimeToSystemTime(&f,o);}
#define GetLocalTime FakeLocalTime
// posted mouse messages have no real cursor behind them: do not auto-leave
#define TrackMouseEvent(p) (TRUE)
// screen scale to imitate, for example TC_DPI=144 for 150%
static UINT FakeDpi(){wchar_t b[8]={};GetEnvironmentVariableW(L"TC_DPI",b,8);int d=_wtoi(b);return d?d:96;}
#define PRIMARY_DPI() FakeDpi()
// Windows colour setting to imitate: dark with TC_DARK=1, or with a TestDark value in the
// program's registry key, which can change while it runs. Light otherwise.
static bool FakeLight(){wchar_t b[8]={};return !GetEnvironmentVariableW(L"TC_DARK",b,8)
	&& RegGetValueW(HKEY_CURRENT_USER,L"Software\\TrayCalendar",L"TestDark",RRF_RT_ANY,NULL,NULL,NULL);}
#define LIGHT_THEME(name) FakeLight()
