#!/bin/bash
# Checks CalculateMonth() from TrayCalendar.cpp against real dates, 2024-2032.
# Usage: tests/calendar_check.sh [month counts...]   (default: 3 4 5 6 7)
# Exits 1 if any date is wrong or a memory error is found.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
W="$(mktemp -d)"; trap 'rm -rf "$W"' EXIT
tr -d '\r' < "$ROOT/TrayCalendar.cpp" > "$W/u.cpp"
{
cat <<'E'
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <ctime>
#include <cwchar>
typedef unsigned short WORD;
struct RECT{int left,top,right,bottom;};
#define ZeroMemory(p,n) memset(p,0,n)
#define swprintf_s swprintf
E
# Pull the code under test out of the source by pattern, not line number.
sed -n '/^struct stDAY/,/^};/p; /^struct stSCREEN/,/^} Screen;/p; /^stDAY pDayMap/p; /^int iCell/p; /^RECT pRcMonth/p' "$W/u.cpp"
for f in 'int DayNumber(int year,int month,int day)' 'int DaysInMonth(int year,int month)' 'void CalculateMonth(int year,int month,int num)'; do
  sed -n "/^$f\$/,/^}/p" "$W/u.cpp"
done
cat <<'E'
int main(int,char**v){
  int num=atoi(v[1]),bad=0,total=0,by[13]={};
  for(int y=2024;y<=2032;y++)for(int m=1;m<=12;m++)for(int d=1;d<=31;d++){
    tm t={};t.tm_year=y-1900;t.tm_mon=m-1;t.tm_mday=d;t.tm_hour=12;mktime(&t);
    if(t.tm_mon!=m-1)continue;
    memset(&Screen,0,sizeof Screen);Screen.wMonth=num;
    CalculateMonth(y,m,num);total++;
    int at=-1,n=Screen.wColumns*7,b=0;
    for(int i=0;i<n;i++)if(pDayMap[i].iDay==d&&pDayMap[i].iMonth==m){at=i;break;}
    if(at<0||at%7!=(t.tm_wday+6)%7)b=1;
    else for(int i=0;i<n;i++){
      tm u={};u.tm_year=y-1900;u.tm_mon=m-1;u.tm_mday=d+i-at;u.tm_hour=12;mktime(&u);
      if(u.tm_mday!=pDayMap[i].iDay||u.tm_mon+1!=pDayMap[i].iMonth){b=1;break;}
    }
    bad+=b;by[m]+=b;
  }
  printf("months=%d dates=%d wrong=%d",num,total,bad);
  if(bad){printf(" (by month:");for(int q=1;q<=12;q++)printf(" %d",by[q]);printf(")");}
  puts("");return bad!=0;
}
E
} > "$W/h.cpp"
clang++ -w -g -fsanitize=address,undefined "$W/h.cpp" -o "$W/h"
[ $# -gt 0 ] || set -- 3 4 5 6 7
rc=0
for n in "$@"; do
  if ! "$W/h" "$n" > "$W/out" 2>&1; then rc=1; fi
  grep -E '^months=|runtime error|ERROR' "$W/out" | sed "s|$W/||g; s/^/[$n] /"
done
exit $rc
