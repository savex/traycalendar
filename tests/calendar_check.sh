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
static int S(int px){return px;}
void SetRect(RECT*r,int a,int b,int c,int d){r->left=a;r->top=b;r->right=c;r->bottom=d;}
E
# Pull the code under test out of the source by pattern, not line number.
sed -n '/^enum HOLIDAYTYPE/p; /^struct stHOLIDAY/,/^}/{s/} holidays.*/};/;p;}; /^struct stDAY/,/^};/p; /^struct stSCREEN/,/^} Screen;/p; /^stDAY pDayMap/p; /^int iCell/p; /^RECT pRcMonth/p' "$W/u.cpp"
for f in 'int DayNumber(int year,int month,int day)' 'int DaysInMonth(int year,int month)' 'int EasterNumber(int year,bool bWest)' 'int HolidayNumber(const stHOLIDAY& h,int year)' 'void CalculateMonth(int year,int month,int num)'; do
  sed -n "/^$f\$/,/^}/p" "$W/u.cpp"
done
cat <<'E'
// Easter dates published for 2024-2032 (month*100+day), then weekdays checked with mktime
int holidays_check(){
  int east[]={505,420,412,502,416,408,428,413,502},west[]={331,420,405,328,416,401,421,413,328},bad=0,n=0;
  for(int y=2024;y<=2032;y++){
    int e=east[y-2024],w=west[y-2024];
    stHOLIDAY h={};h.type=HT_EASTER;n++;bad+=HolidayNumber(h,y)!=DayNumber(y,e/100,e%100);
    h.iOffset=49;n++;bad+=HolidayNumber(h,y)!=DayNumber(y,e/100,e%100)+49;
    h.type=HT_EASTER_WEST;h.iOffset=0;n++;bad+=HolidayNumber(h,y)!=DayNumber(y,w/100,w%100);
    h={};h.type=HT_DATE;h.iDay=29;h.iMonth=2;n++;bad+=(HolidayNumber(h,y)!=-1)!=(y%4==0);
    for(int m=1;m<=12;m++)for(int wd=0;wd<7;wd++){
      int count=0,last=-1,seen[6]={-1,-1,-1,-1,-1,-1};
      for(int d=1;d<=31;d++){tm t={};t.tm_year=y-1900;t.tm_mon=m-1;t.tm_mday=d;t.tm_hour=12;mktime(&t);
        if(t.tm_mon==m-1&&(t.tm_wday+6)%7==wd)seen[++count]=last=DayNumber(y,m,d);}
      h={};h.type=HT_WEEKDAY;h.iMonth=m;h.iWeekDay=wd;
      for(int k=1;k<=5;k++){h.iDay=k;n++;bad+=HolidayNumber(h,y)!=seen[k];}
      h.iDay=-1;n++;bad+=HolidayNumber(h,y)!=last;
    }
  }
  printf("moving holidays=%d wrong=%d",n,bad);puts("");return bad!=0;
}
int main(int c,char**v){
  if(c<2)return holidays_check();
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
      if(u.tm_mday!=pDayMap[i].iDay||u.tm_mon+1!=pDayMap[i].iMonth||u.tm_year+1900!=pDayMap[i].iYear){b=1;break;}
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
"$W/h" || rc=1
for n in "$@"; do
  if ! "$W/h" "$n" > "$W/out" 2>&1; then rc=1; fi
  grep -E '^months=|runtime error|ERROR' "$W/out" | sed "s|$W/||g; s/^/[$n] /"
done
exit $rc
