// TrayCalendar.cpp : Defines the entry point for the application.
//

#include "stdafx.h"
#include "TrayCalendar.h"
#include "SystemTrayIcon.h"

#define MAX_LOADSTRING 100
#define TRAYICON 1
#define HK_MINIMIZE 101
#define HK_QUIT 102
#define HK_RESTART 103

#define TM_CLOCK 104
#define TM_HINT 105
#define TM_DAY 106
#define IDM_SHOW 40001 //tray menu: show or hide

//Tooltips: shown after the mouse has rested this long, and for how long, in ms
#define HINT_DELAY 1000
#define HINT_TIME 4000

#define WM_TRAY WM_USER //messages from the tray icon
#define WM_SHOWCALENDAR (WM_APP+1) //a second copy was started
#ifndef WM_DPICHANGED
#define WM_DPICHANGED 0x02E0
#endif

#define REG_KEY L"Software\\TrayCalendar"
#define REG_MONTHS L"MonthNumberToDisplay"
#define REG_LANGUAGE L"Language"

//Allowed number of months on screen
#define MONTHS_MIN 3
#define MONTHS_MAX 7

//Цвета календаря
struct stTHEME
{
	COLORREF bg;       //фон
	COLORREF text;     //главный месяц
	COLORREF dim;      //остальные месяцы
	COLORREF shade;    //фон главного месяца
	COLORREF red;      //выходные и праздники
	COLORREF redDim;   //они же в остальных месяцах
	COLORREF accent;   //сегодня
	COLORREF onAccent; //текст на нем
	COLORREF line;     //рамки и линии
	COLORREF hover;    //под мышкой
} theme;
const stTHEME themeLight={RGB(255,255,255),RGB(35,64,42),RGB(102,117,106),RGB(237,243,236),RGB(180,0,0),RGB(168,85,85),RGB(45,90,40),RGB(255,255,255),RGB(214,221,214),RGB(215,225,214)};
const stTHEME themeDark={RGB(31,36,32),RGB(227,236,227),RGB(152,166,154),RGB(42,51,43),RGB(255,138,128),RGB(201,136,130),RGB(140,192,132),RGB(16,36,14),RGB(57,67,58),RGB(62,74,63)};

//My Global
HWND hWnd;
bool bwinState = FALSE;
bool msTrack = FALSE;
bool bRestart = false;
bool bQuit = false;
SYSTEMTIME time;
HFONT fntDay, fntBold, fntIcon;
RECT rcDays, rcClient, rcTime;
enum { BTN_FEWER, BTN_MORE, BTN_CLOSE, BTN_COUNT };
RECT rcButton[BTN_COUNT];
bool bRoundFrame=false; //Windows 11 rounds the window and draws its border
HICON hDayIcon=NULL; //today's date, for the tray
int iViewOffset=0; //months scrolled away from today
RECT pRcMonth[12];
RECT pDt; //Free area of the main screen, without the taskbar

//Sizes in pixels at the current DPI
int iDpi=96;
int iCell=22, iGap=2, iStep=24, iLeft=36, iTop=32; //day cell, gap between cells, cell+gap, corner of the days
int S(int px) { return MulDiv(px,iDpi,96); }

//Global hotkeys. The text is read from the registry value and can be changed there.
struct stHOTKEY
{
	int id;
	const wchar_t* valueName;
	const wchar_t* defText;
	int idAbout; //control in the About box
	wchar_t text[64];
	bool bActive;
} hotkeys[] = {
	{HK_MINIMIZE, L"HotkeyShow",    L"Ctrl+Alt+Shift+Z", IDC_HK_SHOW},
	{HK_RESTART,  L"HotkeyRestart", L"Ctrl+Alt+Shift+W", IDC_HK_RESTART},
	{HK_QUIT,     L"HotkeyQuit",    L"Ctrl+Alt+Shift+Q", IDC_HK_QUIT},
};
#define HOTKEY_COUNT 3

//Holidays from hdays.dat, which lies next to the program
#define HOLIDAYS_MAX 400
enum HOLIDAYTYPE { HT_DATE, HT_WEEKDAY, HT_EASTER, HT_EASTER_WEST };
struct stHOLIDAY
{
	HOLIDAYTYPE type;
	int iDay; //for HT_WEEKDAY: which one in the month, from 1, or -1 for the last
	int iMonth;
	int iWeekDay; //HT_WEEKDAY: Monday is 0
	int iOffset; //HT_EASTER: days after Easter, negative before
	wchar_t name[64];
	wchar_t text[256];
} holidays[HOLIDAYS_MAX];
int iHolidays=0;

//Each day
struct stDAY
{
	int iDay; //День
	int iMonth; //Месяц
	int iYear; //Год
	wchar_t strDay[3]; //День (строка)
	bool bHoliday; //Праздник?
	RECT rcDay; //квадрат дня на экране
};

//The day the calendar is built around
struct stTODAY
{
	int iYear;
	int iMonth;
	int iDay;
} Today;

//The month in the middle of the calendar
struct stVIEW
{
	int iYear;
	int iMonth;
} View;

//Экран
struct stSCREEN
{
	WORD wSizeX;
	WORD wSizeY;
	WORD wColumns;
	WORD wMonth;
	WORD wBorderX;
	WORD wBorderY;
} Screen;

//Подсказка: одна на все окно, о празднике или о месяце
struct stHINT
{
	wchar_t text[2048];
	RECT rcHint;
	bool bVisible;
} hint;

//Тексты календаря. Язык задается в реестре, значение Language: ru или uk
struct stLANG
{
	const wchar_t* code;
	const wchar_t* month[13];
	const wchar_t* monthOf[13]; //родительный падеж, для даты
	const wchar_t* week[7];
	const wchar_t* weekBig[7];
	const wchar_t* menuShow;
	const wchar_t* menuHide;
	const wchar_t* menuAbout;
	const wchar_t* menuExit;
};
const stLANG languages[]={
	{L"ru",
		{L"",L"Январь",L"Февраль",L"Март",L"Апрель",L"Май",L"Июнь",L"Июль",L"Август",L"Сентябрь",L"Октябрь",L"Ноябрь",L"Декабрь"},
		{L"",L"января",L"февраля",L"марта",L"апреля",L"мая",L"июня",L"июля",L"августа",L"сентября",L"октября",L"ноября",L"декабря"},
		{L"Пн",L"Вт",L"Ср",L"Чт",L"Пт",L"Сб",L"Вс"},
		{L"Понедельник",L"Вторник",L"Среда",L"Четверг",L"Пятница",L"Суббота",L"Воскресенье"},
		L"Показать",L"Скрыть",L"О программе...",L"Выход"},
	{L"uk",
		{L"",L"Січень",L"Лютий",L"Березень",L"Квітень",L"Травень",L"Червень",L"Липень",L"Серпень",L"Вересень",L"Жовтень",L"Листопад",L"Грудень"},
		{L"",L"січня",L"лютого",L"березня",L"квітня",L"травня",L"червня",L"липня",L"серпня",L"вересня",L"жовтня",L"листопада",L"грудня"},
		{L"Пн",L"Вт",L"Ср",L"Чт",L"Пт",L"Сб",L"Нд"},
		{L"Понеділок",L"Вівторок",L"Середа",L"Четвер",L"П’ятниця",L"Субота",L"Неділя"},
		L"Показати",L"Сховати",L"Про програму...",L"Вихід"},
};
const stLANG* lang=&languages[0];
stDAY pDayMap[256];
POINT ptMouse={-1,-1}; //-1,-1: the mouse is not over the calendar
int iSelectedDay=-1; //day under the mouse

SystemTrayIcon* ptrayIcon;

// Global Variables:
HINSTANCE hInst;								// current instance
TCHAR szTitle[MAX_LOADSTRING];					// The title bar text
TCHAR szWindowClass[MAX_LOADSTRING];			// the main window class name

//My forwards
void CleanUp(HWND hWnd);
void CalculateMonth(int year,int month,int num);
void CalculateLayout();
void SetRects(HWND hWnd);
void RefreshLayout(HWND hWnd);
void UpdateMetrics();
void ApplyTheme(HWND hWnd);
void CheckDay(HWND hWnd);
void UpdateTrayIcon(HWND hWnd);
void ShowTrayMenu(HWND hWnd);
void LoadLanguage();
void ChangeMonths(HWND hWnd,int num);
void ScrollTo(HWND hWnd,int offset);
void ShowCalendar(HWND hWnd,bool bShow);
void StartClock(HWND hWnd);
void LoadHotkeys(HWND hWnd);
void LoadHolidays();
bool IsHoliday(int year,int month,int day);
bool GetHolidayText(int year,int month,int day,wchar_t* out,size_t size);
bool GetMonthText(POINT pt,wchar_t* out,size_t size);
void RegistryTrack();
void RegistryUpdate();
void MouseMoved(HWND hWnd,POINT pt);
void HideHint(HWND hWnd);
void OnHintTimer(HWND hWnd);

// Forward declarations of functions included in this code module:
ATOM				MyRegisterClass(HINSTANCE hInstance);
BOOL				InitInstance(HINSTANCE, int);
LRESULT CALLBACK	WndProc(HWND, UINT, WPARAM, LPARAM);
LRESULT CALLBACK	About(HWND, UINT, WPARAM, LPARAM);

//Чистим за собой: и при выходе, и при перезапуске
void CleanUp(HWND hWnd)
{
	DeleteObject(fntDay);
	DeleteObject(fntBold);
	DeleteObject(fntIcon);
	fntDay=fntBold=fntIcon=NULL;
	delete ptrayIcon; //removes the icon from the tray
	ptrayIcon=NULL;
	if (hDayIcon) DestroyIcon(hDayIcon);
	hDayIcon=NULL;
	for (int i=0;i<HOTKEY_COUNT;i++) UnregisterHotKey(hWnd,hotkeys[i].id);
}

int APIENTRY WinMain(HINSTANCE hInstance,
                     HINSTANCE hPrevInstance,
                     LPSTR     lpCmdLine,
                     int       nCmdShow)
{
		MSG msg;
		HACCEL hAccelTable;

	//Only one copy: ask the running one to show itself
	HANDLE hMutex=CreateMutex(NULL,FALSE,L"Local\\TrayCalendar_SingleInstance");
	if (hMutex && GetLastError()==ERROR_ALREADY_EXISTS) {
		LoadString(hInstance, IDC_TRAYCALENDAR, szWindowClass, MAX_LOADSTRING);
		HWND hOther=FindWindow(szWindowClass,NULL);
		if (hOther) PostMessage(hOther,WM_SHOWCALENDAR,0,0);
		CloseHandle(hMutex);
		return 0;
	}

	//Draw at the real resolution instead of being stretched by Windows.
	//Set here and not in a manifest, so every compiler gives the same result.
	typedef BOOL (WINAPI *SETDPICONTEXT)(HANDLE);
	SETDPICONTEXT pSetDpi=(SETDPICONTEXT)(void*)GetProcAddress(GetModuleHandle(L"user32.dll"),"SetProcessDpiAwarenessContext");
	if (!pSetDpi || !pSetDpi((HANDLE)-4)) //per monitor, version 2
		SetProcessDPIAware();

	do {
		GetLocalTime(&time);

		// Initialize global strings
		LoadString(hInstance, IDS_APP_TITLE, szTitle, MAX_LOADSTRING);
		LoadString(hInstance, IDC_TRAYCALENDAR, szWindowClass, MAX_LOADSTRING);
		MyRegisterClass(hInstance);

		// Perform application initialization:
		if (!InitInstance (hInstance, nCmdShow)) 
		{
			return FALSE;
		}

		hAccelTable = LoadAccelerators(hInstance, (LPCTSTR)IDC_TRAYCALENDAR);

		bRestart=false;
		// Main message loop:
		while (GetMessage(&msg, NULL, 0, 0)) 
		{
			if (!TranslateAccelerator(msg.hwnd, hAccelTable, &msg)) 
			{
				TranslateMessage(&msg);
				DispatchMessage(&msg);
			}
			if (bRestart) {
				RegistryUpdate();
				DestroyWindow(hWnd);
				UnregisterClass(szWindowClass,hInstance);
				break;
			}
		}
	} while (!bQuit);

	RegistryUpdate();
	return (int) msg.wParam;
}



//
//  FUNCTION: MyRegisterClass()
//
//  PURPOSE: Registers the window class.
//
//  COMMENTS:
//
//    This function and its usage are only necessary if you want this code
//    to be compatible with Win32 systems prior to the 'RegisterClassEx'
//    function that was added to Windows 95. It is important to call this function
//    so that the application will get 'well formed' small icons associated
//    with it.
//
ATOM MyRegisterClass(HINSTANCE hInstance)
{
	WNDCLASSEX wcex;

	wcex.cbSize = sizeof(WNDCLASSEX); 

	wcex.style			= 0;
	wcex.lpfnWndProc	= (WNDPROC)WndProc;
	wcex.cbClsExtra		= 0;
	wcex.cbWndExtra		= 0;
	wcex.hInstance		= hInstance;
	wcex.hIcon			= LoadIcon(hInstance, (LPCTSTR)IDI_TRAY1);
	wcex.hCursor		= LoadCursor(NULL, IDC_ARROW);
	wcex.hbrBackground	= NULL; //WM_PAINT draws everything
	wcex.lpszMenuName	= 0; //(LPCTSTR)IDC_TRAYCALENDAR;
	wcex.lpszClassName	= szWindowClass;
	wcex.hIconSm		= LoadIcon(wcex.hInstance, (LPCTSTR)IDI_TRAY2);

	return RegisterClassEx(&wcex);
}

//
//   FUNCTION: InitInstance(HANDLE, int)
//
//   PURPOSE: Saves instance handle and creates main window
//
//   COMMENTS:
//
//        In this function, we save the instance handle in a global variable and
//        create and display the main program window.
//
BOOL InitInstance(HINSTANCE hInstance, int nCmdShow)
{
   hInst = hInstance; // Store instance handle in our global variable
	
	ZeroMemory(&Screen,sizeof(Screen));

	UpdateMetrics();

	//Работаем с реестром
	RegistryTrack();
	LoadLanguage();

	LoadHolidays();

	//Калькулируем количество столбцов и размер экрана
	CalculateLayout();

	//Создаем окно

   hWnd = CreateWindow(szWindowClass, szTitle, WS_POPUP | WS_SYSMENU,
	   pDt.right-Screen.wSizeX-Screen.wBorderX , pDt.bottom-Screen.wSizeY-Screen.wBorderY, 
	   Screen.wSizeX, Screen.wSizeY, NULL, NULL, hInstance, NULL);
   SetWindowPos(hWnd,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE);

   if (!hWnd)
   {
      return FALSE;
   }

   ApplyTheme(hWnd);

   //Setting tray icon
   ptrayIcon=new SystemTrayIcon();
   ptrayIcon->FAdd(hWnd,TRAYICON,LoadIcon(hInstance, MAKEINTRESOURCE(IDI_TRAY2)),L"Календарь",WM_TRAY);
   CheckDay(hWnd);

   //Регистрируем горячую клавишу
   LoadHotkeys(hWnd);

   //Регионы вывода
   SetRects(hWnd);

   msTrack=false; //a restart creates a new window

   //After a restart the calendar comes back on screen
   bwinState=false;
   if (bRestart) ShowCalendar(hWnd,true);


   return TRUE;
}
void Fill(HDC hDC,const RECT& rc,COLORREF color)
{
	SetDCBrushColor(hDC,color);
	FillRect(hDC,&rc,(HBRUSH)GetStockObject(DC_BRUSH));
}

//Smooth rounded rectangle or circle on a plain background: drawn large, then shrunk
void FillRound(HDC hDC,const RECT& rc,int radius,COLORREF color,COLORREF bg)
{
	const int K=4;
	int w=rc.right-rc.left,h=rc.bottom-rc.top;
	HDC hMem=CreateCompatibleDC(hDC);
	HBITMAP hBmp=hMem ? CreateCompatibleBitmap(hDC,w*K,h*K) : NULL;
	if (hBmp) {
		HGDIOBJ oldBmp=SelectObject(hMem,hBmp);
		RECT all={0,0,w*K,h*K};
		Fill(hMem,all,bg);
		SetDCBrushColor(hMem,color);
		SelectObject(hMem,GetStockObject(DC_BRUSH));
		SelectObject(hMem,GetStockObject(NULL_PEN));
		RoundRect(hMem,0,0,w*K+1,h*K+1,2*radius*K,2*radius*K);
		int oldMode=SetStretchBltMode(hDC,HALFTONE);
		SetBrushOrgEx(hDC,0,0,NULL);
		StretchBlt(hDC,rc.left,rc.top,w,h,hMem,0,0,w*K,h*K,SRCCOPY);
		SetStretchBltMode(hDC,oldMode);
		SelectObject(hMem,oldBmp);
		DeleteObject(hBmp);
	}
	else Fill(hDC,rc,color);
	if (hMem) DeleteDC(hMem);
}

void DrawLabel(HDC hDC,const wchar_t* text,RECT rc,COLORREF color,UINT align=DT_CENTER)
{
	SetTextColor(hDC,color);
	DrawText(hDC,text,-1,&rc,align | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
}

bool IsViewMonth(const stDAY& d)
{
	return d.iMonth==View.iMonth && d.iYear==View.iYear;
}

//Рисуем день
void DrawDay(HDC hDC,int i)
{
	const stDAY& d=pDayMap[i];
	if (!RectVisible(hDC,&d.rcDay)) return; //not in the part being repainted

	bool bView=IsViewMonth(d);
	bool bToday=d.iDay==Today.iDay && d.iMonth==Today.iMonth && d.iYear==Today.iYear;
	bool bRed=i%7>=5 || d.bHoliday; //выходной или праздник
	COLORREF bg=bView ? theme.shade : theme.bg;
	COLORREF text=bRed ? (bView ? theme.red : theme.redDim) : (bView ? theme.text : theme.dim);

	if (i==iSelectedDay) {
		FillRound(hDC,d.rcDay,S(5),theme.hover,bg);
		bg=theme.hover;
		if (!bRed) text=theme.text;
		else text=theme.red;
	}
	if (bToday) {
		FillRound(hDC,d.rcDay,iCell/2,theme.accent,bg);
		text=theme.onAccent;
		bg=theme.accent;
	}
	SelectObject(hDC,bToday ? fntBold : fntDay);
	DrawLabel(hDC,d.strDay,d.rcDay,text);

	//Dot under a holiday, so it is seen on weekends and today as well
	if (d.bHoliday) {
		int size=S(4),x=d.rcDay.left+(iCell-size)/2,y=d.rcDay.bottom-S(1)-size;
		RECT rc={x,y,x+size,y+size};
		FillRound(hDC,rc,size/2,bToday ? theme.onAccent : theme.red,bg);
	}
}

//Рисуем подсказку
void DrawHint(HDC hDC)
{
	if (!hint.bVisible) return;
	RECT rc=hint.rcHint;
	Fill(hDC,rc,theme.bg);
	SetDCBrushColor(hDC,theme.dim);
	FrameRect(hDC,&rc,(HBRUSH)GetStockObject(DC_BRUSH));
	InflateRect(&rc,-S(8),-S(5));
	SelectObject(hDC,fntDay);
	SetTextColor(hDC,theme.text);
	DrawText(hDC,hint.text,-1,&rc,DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
}

//Собственно календарь, весь целиком
void DrawCalendar(HDC hDC)
{
	HGDIOBJ oldFont=SelectObject(hDC,fntDay);
	SetBkMode(hDC,TRANSPARENT);
	Fill(hDC,rcClient,theme.bg);

	//Рисуем названия дней недели
	for (int i=0;i<7;i++) {
		RECT rc={iLeft-iGap-iCell,iTop+i*iStep,iLeft-iGap,iTop+i*iStep+iCell};
		DrawLabel(hDC,lang->week[i],rc,i<5 ? theme.dim : theme.redDim);
	}

	//Фон главного месяца, потом дни
	for (int i=0;i<Screen.wColumns*7;i++) {
		if (!IsViewMonth(pDayMap[i])) continue;
		RECT rc=pDayMap[i].rcDay;
		InflateRect(&rc,iGap/2,iGap/2);
		Fill(hDC,rc,theme.shade);
	}
	for (int i=0;i<Screen.wColumns*7;i++) DrawDay(hDC,i);

	//Рисуем названия месяцев; год нужен, если он не текущий
	wchar_t str[128];
	SelectObject(hDC,fntBold);
	for (int j=0;j<Screen.wMonth;j++) {
		int n=View.iYear*12+View.iMonth-1-Screen.wMonth/2+j;
		bool bView=j==Screen.wMonth/2;
		RECT rc=pRcMonth[j];
		if (bView) {
			RECT rcShade={rc.left-iGap/2,rc.top,rc.right-iGap/2,iTop};
			Fill(hDC,rcShade,theme.shade);
		}
		if (n/12==Today.iYear) wcscpy_s(str,128,lang->month[n%12+1]);
		else swprintf_s(str,128,L"%s %d",lang->month[n%12+1],n/12);
		rc.left+=S(5);
		DrawLabel(hDC,str,rc,bView ? theme.text : theme.dim,DT_LEFT);
	}

	//Дата и время; если календарь прокручен, то щелчок по ним возвращает к сегодня
	RECT rcLine={S(10),rcTime.top-S(5),rcClient.right-S(10),rcTime.top-S(5)+(S(1)>1 ? S(1) : 1)};
	Fill(hDC,rcLine,theme.line);
	COLORREF color=theme.dim;
	if (iViewOffset) {
		color=theme.accent;
		if (PtInRect(&rcTime,ptMouse)) FillRound(hDC,rcTime,S(5),theme.hover,theme.bg);
	}
	SelectObject(hDC,fntDay);
	swprintf_s(str,128,L"%s, %d %s %d, %d:%02d:%02d",lang->weekBig[(time.wDayOfWeek+6)%7],time.wDay,lang->monthOf[time.wMonth],
		time.wYear,time.wHour,time.wMinute,time.wSecond);
	RECT rcText=rcTime;
	rcText.left+=S(6);
	DrawLabel(hDC,str,rcText,color,DT_LEFT);

	//Кнопки
	static const wchar_t* glyphs[BTN_COUNT]={L"\xE738",L"\xE710",L"\xE8BB"}; //minus, plus, cross
	SelectObject(hDC,fntIcon);
	for (int i=0;i<BTN_COUNT;i++) {
		bool bUsable=(i!=BTN_FEWER || Screen.wMonth>MONTHS_MIN) && (i!=BTN_MORE || Screen.wMonth<MONTHS_MAX);
		if (bUsable && PtInRect(&rcButton[i],ptMouse)) FillRound(hDC,rcButton[i],S(5),theme.hover,theme.bg);
		DrawLabel(hDC,glyphs[i],rcButton[i],bUsable ? theme.text : theme.line);
	}

	DrawHint(hDC);
	if (!bRoundFrame) { //Windows 10
		SetDCBrushColor(hDC,theme.dim);
		FrameRect(hDC,&rcClient,(HBRUSH)GetStockObject(DC_BRUSH));
	}
	SelectObject(hDC,oldFont);
}

//Draw off-screen first and copy only the part that has changed, so nothing flickers
void Paint(HWND hWnd)
{
	PAINTSTRUCT ps;
	HDC hDC=BeginPaint(hWnd,&ps);
	if (!hDC) return;
	const RECT& rc=ps.rcPaint;
	HDC hMem=CreateCompatibleDC(hDC);
	HBITMAP hBmp=hMem ? CreateCompatibleBitmap(hDC,rcClient.right,rcClient.bottom) : NULL;
	if (hBmp) {
		HGDIOBJ oldBmp=SelectObject(hMem,hBmp);
		IntersectClipRect(hMem,rc.left,rc.top,rc.right,rc.bottom);
		DrawCalendar(hMem);
		BitBlt(hDC,rc.left,rc.top,rc.right-rc.left,rc.bottom-rc.top,hMem,rc.left,rc.top,SRCCOPY);
		SelectObject(hMem,oldBmp);
		DeleteObject(hBmp);
	}
	else DrawCalendar(hDC); //out of memory: draw directly
	if (hMem) DeleteDC(hMem);
	EndPaint(hWnd,&ps);
}

//
//  FUNCTION: WndProc(HWND, unsigned, WORD, LONG)
//
//  PURPOSE:  Processes messages for the main window.
//
//  WM_COMMAND	- process the application menu
//  WM_PAINT	- Paint the main window
//  WM_DESTROY	- post a quit message and return
//
//
LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{

	//Explorer has restarted: the tray is empty, put the icon back
	static const UINT uTaskbarCreated=RegisterWindowMessage(L"TaskbarCreated");
	if (message==uTaskbarCreated && uTaskbarCreated) {
		if (ptrayIcon) ptrayIcon->FRestore();
		CheckDay(hWnd);
		RefreshLayout(hWnd);
		return 0;
	}

	switch (message) 
	{
	//получаем сообщения из трея
	case WM_TRAY:
		if (lParam==WM_LBUTTONDOWN) ShowCalendar(hWnd,!bwinState);
		else if (lParam==WM_RBUTTONUP) ShowTrayMenu(hWnd);
		break;
	case WM_SHOWCALENDAR:
		ShowCalendar(hWnd,true);
		break;
	//The screen, its scale or the taskbar has changed
	case WM_DISPLAYCHANGE:
	case WM_DPICHANGED:
		RefreshLayout(hWnd);
		UpdateTrayIcon(hWnd);
		break;
	case WM_SETTINGCHANGE:
		if (wParam==SPI_SETWORKAREA) RefreshLayout(hWnd);
		//Dark or light colours were chosen in Windows
		if (wParam==SPI_SETHIGHCONTRAST || (lParam && !wcscmp((const wchar_t*)lParam,L"ImmersiveColorSet"))) {
			ApplyTheme(hWnd);
			UpdateTrayIcon(hWnd);
		}
		break;
	//The clock was changed, or the computer woke up
	case WM_TIMECHANGE:
		CheckDay(hWnd);
		break;
	case WM_POWERBROADCAST:
		if (wParam==PBT_APMRESUMEAUTOMATIC) CheckDay(hWnd);
		return TRUE;
	//команды меню
	case WM_LBUTTONDOWN:
	{
		POINT pt={(short)LOWORD(lParam),(short)HIWORD(lParam)};
		if (PtInRect(&rcButton[BTN_FEWER],pt)) ChangeMonths(hWnd,Screen.wMonth-1);
		else if (PtInRect(&rcButton[BTN_MORE],pt)) ChangeMonths(hWnd,Screen.wMonth+1);
		else if (PtInRect(&rcButton[BTN_CLOSE],pt)) ShowCalendar(hWnd,false);
		else if (PtInRect(&rcTime,pt)) ScrollTo(hWnd,0);
		break;
	}
	case WM_MOUSEWHEEL:
	{
		//Touchpads send small steps: collect them into whole ones
		static int iWheel=0;
		iWheel+=(short)HIWORD(wParam);
		int steps=iWheel/WHEEL_DELTA;
		iWheel-=steps*WHEEL_DELTA;
		if (steps) ScrollTo(hWnd,iViewOffset-steps); //up is back in time
		break;
	}
	case WM_MOUSEMOVE:
	{
		//Ask for WM_MOUSELEAVE, whatever size the window is
		if (!msTrack) {
			TRACKMOUSEEVENT tme;
			ZeroMemory(&tme,sizeof(tme));
			tme.cbSize=sizeof(tme);
			tme.dwFlags=TME_LEAVE;
			tme.hwndTrack=hWnd;
			msTrack=(TrackMouseEvent(&tme)!=FALSE);
		}
		POINT pt={(short)LOWORD(lParam),(short)HIWORD(lParam)};
		MouseMoved(hWnd,pt);
		break;
	}
	case WM_MOUSELEAVE:
	{
		msTrack=false;
		POINT pt={-1,-1};
		MouseMoved(hWnd,pt);
		break;
	}
	case WM_KEYUP:
		switch (wParam) {
			case VK_PRIOR: ChangeMonths(hWnd,Screen.wMonth+1); break;
			case VK_NEXT: ChangeMonths(hWnd,Screen.wMonth-1); break;
			case VK_LEFT: ScrollTo(hWnd,iViewOffset-1); break;
			case VK_RIGHT: ScrollTo(hWnd,iViewOffset+1); break;
			case VK_HOME: ScrollTo(hWnd,0); break;
		}
		break;
	case WM_HOTKEY:
		switch (wParam) {
			case HK_MINIMIZE:
				ShowCalendar(hWnd,!bwinState);
				break;
			case HK_RESTART:
				bRestart=true; //the message loop does the rest
				break;
			case HK_QUIT:
				DestroyWindow(hWnd);
				break;
		}
		break;
	case WM_COMMAND:
		// Parse the menu selections:
		switch (LOWORD(wParam))
		{
		case IDM_CCMINIMIZE:
			break;
		case IDM_SHOW:
			ShowCalendar(hWnd,!bwinState);
			break;
		case IDM_ABOUT:
			DialogBox(hInst, (LPCTSTR)IDD_ABOUTBOX, hWnd, (DLGPROC)About);
			break;
		case IDM_EXIT:
			DestroyWindow(hWnd);
			break;
		default:
			return DefWindowProc(hWnd, message, wParam, lParam);
		}
		break;
	case WM_ERASEBKGND:
		return 1; //WM_PAINT draws everything
	case WM_PAINT:
		Paint(hWnd);
		break;
	case WM_TIMER:
		if (wParam==TM_HINT) OnHintTimer(hWnd);
		else if (wParam==TM_DAY) CheckDay(hWnd);
		else if (wParam==TM_CLOCK && bwinState) {
			GetLocalTime(&time);
			//A new day: rebuild the calendar around it
			if (time.wDay!=Today.iDay || time.wMonth!=Today.iMonth || time.wYear!=Today.iYear)
				RefreshLayout(hWnd);
			else InvalidateRect(hWnd,&rcTime,FALSE);
			StartClock(hWnd);
		}
		break;
	case WM_DESTROY:
		CleanUp(hWnd);
		if (!bRestart) {
			PostQuitMessage(0);
			bQuit=true;
		}
		break;
	default:
		return DefWindowProc(hWnd, message, wParam, lParam);
	}
	return 0;
}

// Message handler for about box.
LRESULT CALLBACK About(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
	switch (message)
	{
	case WM_INITDIALOG:
		//The hotkeys as they are really set
		for (int i=0;i<HOTKEY_COUNT;i++) {
			wchar_t str[80];
			wcscpy_s(str,80,hotkeys[i].text[0] ? hotkeys[i].text : L"-");
			if (hotkeys[i].text[0] && !hotkeys[i].bActive) wcscat_s(str,80,L" (занято)");
			SetDlgItemText(hDlg,hotkeys[i].idAbout,str);
		}
		return TRUE;

	case WM_COMMAND:
		if (LOWORD(wParam) == IDOK || LOWORD(wParam) == IDCANCEL) 
		{
			EndDialog(hDlg, LOWORD(wParam));
			return TRUE;
		}
		break;
	}
	return FALSE;
}

//Number of a date, counted in days, so that dates can be compared and stepped through.
//Years are taken from March, which puts the leap day at the end.
int DayNumber(int year,int month,int day)
{
	if (month<3) { year--; month+=12; }
	return year*365+year/4-year/100+year/400+(153*(month-3)+2)/5+day-1;
}

int DaysInMonth(int year,int month)
{
	return month==12 ? 31 : DayNumber(year,month+1,1)-DayNumber(year,month,1);
}

//Easter, as a day number: orthodox by the Julian calendar, western by the Gregorian
int EasterNumber(int year,bool bWest)
{
	int a=year%19;
	if (!bWest) {
		int d=(19*a+15)%30;
		int e=(2*(year%4)+4*(year%7)-d+34)%7;
		int n=d+e+114;
		return DayNumber(year,n/31,n%31+1)+year/100-year/400-2; //from Julian to Gregorian
	}
	int b=year/100,c=year%100;
	int h=(19*a+b-b/4-(b-(b+8)/25+1)/3+15)%30;
	int l=(32+2*(b%4)+2*(c/4)-h-c%4)%7;
	int n=h+l-7*((a+11*h+22*l)/451)+114;
	return DayNumber(year,n/31,n%31+1);
}

//Day number of a holiday in this year, or -1 if the year does not have it
int HolidayNumber(const stHOLIDAY& h,int year)
{
	if (h.type==HT_EASTER || h.type==HT_EASTER_WEST)
		return EasterNumber(year,h.type==HT_EASTER_WEST)+h.iOffset;

	int days=DaysInMonth(year,h.iMonth);
	int day=h.iDay;
	if (h.type==HT_WEEKDAY) {
		int first=(h.iWeekDay-(DayNumber(year,h.iMonth,1)+2)%7+7)%7+1; //first such weekday
		day=h.iDay>0 ? first+(h.iDay-1)*7 : first+(days-first)/7*7;
	}
	return day<=days ? DayNumber(year,h.iMonth,day) : -1;
}

//Build the day map around the current date
void CalculateLayout()
{
	Today.iYear=time.wYear;
	Today.iMonth=time.wMonth;
	Today.iDay=time.wDay;
	int n=Today.iYear*12+Today.iMonth-1+iViewOffset;
	View.iYear=n/12;
	View.iMonth=n%12+1;
	CalculateMonth(View.iYear,View.iMonth,Screen.wMonth);
	for (int i=0;i<Screen.wColumns*7;i++)
		pDayMap[i].bHoliday=IsHoliday(pDayMap[i].iYear,pDayMap[i].iMonth,pDayMap[i].iDay);
}

//Set the areas of the window from its size
void SetRects(HWND hWnd)
{
	GetClientRect(hWnd,&rcClient);
	const int iMargin=S(10),iButton=S(24);
	SetRect(&rcDays,iLeft,iTop,Screen.wSizeX-iMargin,iTop+7*iStep-iGap);
	int top=rcDays.bottom+S(11);
	for (int i=0;i<BTN_COUNT;i++) {
		int x=Screen.wSizeX-iMargin-(BTN_COUNT-i)*iButton;
		SetRect(&rcButton[i],x,top,x+iButton,top+iButton);
	}
	SetRect(&rcTime,S(6),top,rcButton[0].left-S(4),top+iButton);
}

//DPI of the main screen, where the tray is
UINT GetPrimaryDpi()
{
	typedef HRESULT (WINAPI *GETDPIFORMONITOR)(HMONITOR,int,UINT*,UINT*);
	static HMODULE hShcore=LoadLibraryEx(L"shcore.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
	static GETDPIFORMONITOR pGetDpi=hShcore ? (GETDPIFORMONITOR)(void*)GetProcAddress(hShcore,"GetDpiForMonitor") : NULL;
	POINT pt={0,0};
	UINT x=0,y=0;
	if (pGetDpi && pGetDpi(MonitorFromPoint(pt,MONITOR_DEFAULTTOPRIMARY),0,&x,&y)==S_OK && x) return x;

	HDC hDC=GetDC(NULL);
	x=GetDeviceCaps(hDC,LOGPIXELSX);
	ReleaseDC(NULL,hDC);
	return x ? x : 96;
}
#ifndef PRIMARY_DPI //the UI test supplies its own
#define PRIMARY_DPI() GetPrimaryDpi()
#endif

HFONT CreateAppFont(const wchar_t* name,int px,int weight,BYTE charset=RUSSIAN_CHARSET)
{
	LOGFONT lFnt;
	ZeroMemory(&lFnt,sizeof(lFnt));
	lFnt.lfHeight=-S(px);
	lFnt.lfWeight=weight;
	lFnt.lfCharSet=charset;
	lFnt.lfOutPrecision=OUT_STROKE_PRECIS;
	lFnt.lfClipPrecision=CLIP_STROKE_PRECIS;
	lFnt.lfQuality=ANTIALIASED_QUALITY;
	lFnt.lfPitchAndFamily=VARIABLE_PITCH | FF_SWISS;
	wcscpy_s(lFnt.lfFaceName,LF_FACESIZE,name);
	return CreateFontIndirect(&lFnt);
}

//Take the sizes, fonts and free screen area from the main screen
void UpdateMetrics()
{
	iDpi=PRIMARY_DPI();
	iCell=S(22);
	iGap=S(2);
	iStep=iCell+iGap;
	iLeft=S(10)+iCell+S(4);
	iTop=S(8)+iCell+iGap;
	Screen.wSizeY=iTop+7*iStep-iGap+S(11)+S(24)+S(6); //Title+Days+TimeDisplay
	Screen.wBorderX=Screen.wBorderY=S(8);
	SystemParametersInfo(SPI_GETWORKAREA,0,&pDt,0);

	DeleteObject(fntDay);
	DeleteObject(fntBold);
	DeleteObject(fntIcon);
	fntDay=CreateAppFont(L"Segoe UI",12,FW_NORMAL);
	fntBold=CreateAppFont(L"Segoe UI",12,FW_SEMIBOLD);
	fntIcon=CreateAppFont(L"Segoe MDL2 Assets",10,FW_NORMAL,DEFAULT_CHARSET);
}

//Is the light theme chosen in Windows? AppsUseLightTheme is for windows, SystemUsesLightTheme for the taskbar
bool ReadLightTheme(const wchar_t* valueName)
{
	DWORD data=1,size=sizeof(data);
	RegGetValue(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",valueName,RRF_RT_REG_DWORD,NULL,&data,&size);
	return data!=0;
}
#ifndef LIGHT_THEME //the UI test supplies its own
#define LIGHT_THEME(name) ReadLightTheme(name)
#endif

//Take the colours from the Windows settings, round the corners on Windows 11
void ApplyTheme(HWND hWnd)
{
	bool bLight=LIGHT_THEME(L"AppsUseLightTheme");
	theme=bLight ? themeLight : themeDark;
	HIGHCONTRAST hc={sizeof(hc)};
	if (SystemParametersInfo(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0) && (hc.dwFlags & HCF_HIGHCONTRASTON)) {
		theme.bg=theme.shade=theme.hover=GetSysColor(COLOR_WINDOW);
		theme.text=theme.dim=theme.red=theme.redDim=GetSysColor(COLOR_WINDOWTEXT);
		theme.accent=GetSysColor(COLOR_HIGHLIGHT);
		theme.onAccent=GetSysColor(COLOR_HIGHLIGHTTEXT);
		theme.line=GetSysColor(COLOR_GRAYTEXT);
	}

	typedef HRESULT (WINAPI *DWMSETATTRIBUTE)(HWND,DWORD,LPCVOID,DWORD);
	static HMODULE hDwm=LoadLibraryEx(L"dwmapi.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
	static DWMSETATTRIBUTE pSet=hDwm ? (DWMSETATTRIBUTE)(void*)GetProcAddress(hDwm,"DwmSetWindowAttribute") : NULL;
	if (pSet) {
		int corner=2; //DWMWCP_ROUND
		bRoundFrame=pSet(hWnd,33,&corner,sizeof(corner))==S_OK; //DWMWA_WINDOW_CORNER_PREFERENCE
		pSet(hWnd,34,&theme.line,sizeof(theme.line)); //DWMWA_BORDER_COLOR
	}
	InvalidateRect(hWnd,NULL,FALSE);
}

//Icon with the day of the month under a bar, like a page of a calendar
HICON CreateDayIcon(int day,COLORREF color)
{
	int n=S(16);
	BITMAPINFO bi;
	ZeroMemory(&bi,sizeof(bi));
	bi.bmiHeader.biSize=sizeof(bi.bmiHeader);
	bi.bmiHeader.biWidth=n;
	bi.bmiHeader.biHeight=-n;
	bi.bmiHeader.biPlanes=1;
	bi.bmiHeader.biBitCount=32;
	DWORD* bits=NULL;
	HDC hDC=CreateCompatibleDC(NULL);
	HBITMAP hColor=CreateDIBSection(hDC,&bi,DIB_RGB_COLORS,(void**)&bits,NULL,0);
	HBITMAP hMask=CreateBitmap(n,n,1,1,NULL);
	HICON hIcon=NULL;
	if (hDC && hColor && hMask) {
		//White on black first: the brightness becomes the opacity
		HGDIOBJ oldBmp=SelectObject(hDC,hColor);
		HFONT font=CreateAppFont(L"Segoe UI",13,FW_SEMIBOLD);
		HGDIOBJ oldFont=SelectObject(hDC,font);
		RECT rc={0,0,n,n};
		Fill(hDC,rc,RGB(0,0,0));
		RECT rcBar={S(1),0,n-S(1),S(2)};
		Fill(hDC,rcBar,RGB(255,255,255));
		wchar_t str[8];
		swprintf_s(str,8,L"%d",day);
		SetBkMode(hDC,TRANSPARENT);
		SetTextColor(hDC,RGB(255,255,255));
		rc.top=S(2);
		DrawText(hDC,str,-1,&rc,DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);
		GdiFlush();
		DWORD rgb=(GetRValue(color)<<16) | (GetGValue(color)<<8) | GetBValue(color);
		for (int i=0;i<n*n;i++) bits[i]=((bits[i]>>8 & 0xFF)<<24) | rgb;
		SelectObject(hDC,oldFont);
		DeleteObject(font);
		SelectObject(hDC,hMask);
		PatBlt(hDC,0,0,n,n,BLACKNESS); //the mask is not used with opacity, but must be clean
		SelectObject(hDC,oldBmp);
		ICONINFO ii={TRUE,0,0,hMask,hColor};
		hIcon=CreateIconIndirect(&ii);
	}
	if (hMask) DeleteObject(hMask);
	if (hColor) DeleteObject(hColor);
	if (hDC) DeleteDC(hDC);
	return hIcon;
}

//Show today's date in the tray
void UpdateTrayIcon(HWND hWnd)
{
	if (!ptrayIcon) return;
	HICON hNew=CreateDayIcon(time.wDay,LIGHT_THEME(L"SystemUsesLightTheme") ? RGB(0,0,0) : RGB(255,255,255));
	if (!hNew) return;
	if (!ptrayIcon->FChangeIcon(hNew)) { //Explorer is restarting: keep the old one, TaskbarCreated will follow
		DestroyIcon(hNew);
		return;
	}
	SendMessage(hWnd,WM_SETICON,ICON_SMALL,(LPARAM)hNew);
	wchar_t str[64];
	swprintf_s(str,64,L"%s, %d %s %d",lang->weekBig[(time.wDayOfWeek+6)%7],time.wDay,lang->monthOf[time.wMonth],time.wYear);
	ptrayIcon->FChangeTip(str);
	if (hDayIcon) DestroyIcon(hDayIcon);
	hDayIcon=hNew;
}

//Bring the tray icon up to date and wake up again at midnight, also when the calendar is hidden
void CheckDay(HWND hWnd)
{
	GetLocalTime(&time);
	UpdateTrayIcon(hWnd);
	if (bwinState) RefreshLayout(hWnd);
	SetTimer(hWnd,TM_DAY,((23-time.wHour)*3600+(59-time.wMinute)*60+60-time.wSecond)*1000-time.wMilliseconds+50,NULL);
}

void ShowTrayMenu(HWND hWnd)
{
	HMENU hMenu=CreatePopupMenu();
	if (!hMenu) return;
	AppendMenu(hMenu,MF_STRING,IDM_SHOW,bwinState ? lang->menuHide : lang->menuShow);
	AppendMenu(hMenu,MF_STRING,IDM_ABOUT,lang->menuAbout);
	AppendMenu(hMenu,MF_SEPARATOR,0,NULL);
	AppendMenu(hMenu,MF_STRING,IDM_EXIT,lang->menuExit);
	SetMenuDefaultItem(hMenu,IDM_SHOW,FALSE);
	POINT pt;
	GetCursorPos(&pt);
	SetForegroundWindow(hWnd); //otherwise the menu stays open after a click elsewhere
	TrackPopupMenu(hMenu,TPM_RIGHTBUTTON,pt.x,pt.y,0,hWnd,NULL);
	PostMessage(hWnd,WM_NULL,0,0);
	DestroyMenu(hMenu);
}

void ChangeMonths(HWND hWnd,int num)
{
	if (num<MONTHS_MIN || num>MONTHS_MAX) return;
	Screen.wMonth=(WORD)num;
	RefreshLayout(hWnd);
}

//Show the months around another one: 0 is today, 100 years at most either way
void ScrollTo(HWND hWnd,int offset)
{
	if (offset<-1200) offset=-1200;
	if (offset>1200) offset=1200;
	if (offset==iViewOffset) return;
	iViewOffset=offset;
	RefreshLayout(hWnd);
}

//Show or hide the calendar
void ShowCalendar(HWND hWnd,bool bShow)
{
	bwinState=bShow;
	iViewOffset=0; //always opens at today
	if (bShow) {
		RefreshLayout(hWnd);
		ShowWindow(hWnd, SW_SHOW);
		StartClock(hWnd);
	}
	else {
		KillTimer(hWnd,TM_CLOCK);
		HideHint(hWnd);
		ShowWindow(hWnd, SW_HIDE);
		ptMouse.x=ptMouse.y=-1;
		iSelectedDay=-1;
		msTrack=false;
	}
}

//Wake up when the next second begins
void StartClock(HWND hWnd)
{
	SetTimer(hWnd,TM_CLOCK,1000-time.wMilliseconds,NULL);
}

//Read text like "Ctrl+Alt+K" or "Win+F9". False if it is not a usable hotkey.
bool ParseHotkey(const wchar_t* text,UINT* mods,UINT* vk)
{
	wchar_t buf[64];
	wchar_t* next=NULL;
	*mods=*vk=0;
	if (wcslen(text)>=64) return false;
	wcscpy_s(buf,64,text);
	for (wchar_t* t=wcstok_s(buf,L"+ ",&next);t;t=wcstok_s(NULL,L"+ ",&next)) {
		if (*vk) return false; //the key must come last
		if (!_wcsicmp(t,L"Ctrl")) *mods|=MOD_CONTROL;
		else if (!_wcsicmp(t,L"Alt")) *mods|=MOD_ALT;
		else if (!_wcsicmp(t,L"Shift")) *mods|=MOD_SHIFT;
		else if (!_wcsicmp(t,L"Win")) *mods|=MOD_WIN;
		else if (!t[1] && ((*t>='0' && *t<='9') || (*t>='A' && *t<='Z') || (*t>='a' && *t<='z'))) *vk=towupper(*t);
		else if (*t=='F' || *t=='f') {
			int n=_wtoi(t+1);
			if (n<1 || n>24) return false;
			*vk=VK_F1+n-1;
		}
		else return false;
	}
	//A plain letter, or one with Shift only, would block normal typing
	return *vk && (*mods & ~MOD_SHIFT);
}

//Read the hotkeys from the registry and register them.
//A missing value is created with the default, an empty one turns the hotkey off.
void LoadHotkeys(HWND hWnd)
{
	HKEY hkRegKey=NULL;
	RegOpenKeyEx(HKEY_CURRENT_USER,REG_KEY,0,KEY_QUERY_VALUE | KEY_SET_VALUE,&hkRegKey);
	for (int i=0;i<HOTKEY_COUNT;i++) {
		stHOTKEY* hk=&hotkeys[i];
		UINT mods,vk;
		DWORD type=0,size=sizeof(hk->text)-sizeof(wchar_t);
		LONG err=ERROR_FILE_NOT_FOUND;

		ZeroMemory(hk->text,sizeof(hk->text));
		if (hkRegKey) err=RegQueryValueEx(hkRegKey,hk->valueName,NULL,&type,(LPBYTE)hk->text,&size);
		if (err || type!=REG_SZ || (hk->text[0] && !ParseHotkey(hk->text,&mods,&vk))) {
			ZeroMemory(hk->text,sizeof(hk->text));
			wcscpy_s(hk->text,64,hk->defText);
			if (hkRegKey && err==ERROR_FILE_NOT_FOUND)
				RegSetValueEx(hkRegKey,hk->valueName,0,REG_SZ,(const BYTE*)hk->text,(DWORD)((wcslen(hk->text)+1)*sizeof(wchar_t)));
		}
		hk->bActive=hk->text[0] && ParseHotkey(hk->text,&mods,&vk)
			&& RegisterHotKey(hWnd,hk->id,mods | MOD_NOREPEAT,vk);
	}
	if (hkRegKey) RegCloseKey(hkRegKey);
}

//Read the day and month fields. The day can also be
//  easter or easter-west, and the second field is then the number of days after it;
//  mon1 to sun5, or mon-1 to sun-1 for the last such weekday of the month.
bool ParseHolidayDate(wchar_t* day,const wchar_t* month,stHOLIDAY* h)
{
	static const wchar_t* names[7]={L"mon",L"tue",L"wed",L"thu",L"fri",L"sat",L"sun"};
	size_t len=wcslen(day);
	while (len && (day[len-1]==L' ' || day[len-1]==L'\t')) day[--len]=0;

	h->iWeekDay=h->iOffset=0;
	h->type=HT_DATE;
	h->iDay=_wtoi(day);
	h->iMonth=_wtoi(month);

	if (!_wcsicmp(day,L"easter") || !_wcsicmp(day,L"easter-west")) {
		h->type=day[6] ? HT_EASTER_WEST : HT_EASTER;
		h->iOffset=h->iMonth;
		h->iDay=h->iMonth=0;
		return h->iOffset>=-80 && h->iOffset<=200; //stays within the year
	}
	if (h->iMonth<1 || h->iMonth>12) return false;
	for (int i=0;i<7;i++) {
		if (_wcsnicmp(day,names[i],3)) continue;
		h->type=HT_WEEKDAY;
		h->iWeekDay=i;
		h->iDay=_wtoi(day+3);
		return h->iDay==-1 || (h->iDay>=1 && h->iDay<=5);
	}
	return h->iDay>=1 && h->iDay<=31;
}

//Read one line of the [HOLYDAYS] section: day;month;name;text~
bool ParseHoliday(wchar_t* line,stHOLIDAY* h)
{
	wchar_t* part[4]={line,NULL,NULL,NULL};
	for (int i=1;i<4;i++) {
		part[i]=wcschr(part[i-1],L';');
		if (!part[i]) {
			if (i<3) return false; //day, month and name are required
			break;
		}
		*part[i]++=0;
	}
	if (!ParseHolidayDate(part[0],part[1],h)) return false;

	wchar_t* last=part[3] ? part[3] : part[2];
	size_t len=wcslen(last);
	while (len && (last[len-1]==L'~' || last[len-1]==L' ' || last[len-1]==L'\t')) last[--len]=0;
	wcsncpy_s(h->name,64,part[2],_TRUNCATE);
	wcsncpy_s(h->text,256,part[3] ? part[3] : L"",_TRUNCATE);
	return h->name[0]!=0;
}

//Load hdays.dat, in UTF-8 or Windows-1251. Without the file there are no holidays.
void LoadHolidays()
{
	const DWORD MAX_BYTES=256*1024;
	wchar_t path[MAX_PATH];
	iHolidays=0;

	DWORD len=GetModuleFileName(NULL,path,MAX_PATH);
	wchar_t* slash=len<MAX_PATH ? wcsrchr(path,L'\\') : NULL;
	if (!slash || (slash+1-path)+wcslen(L"hdays.dat")>=MAX_PATH) return;
	wcscpy_s(slash+1,MAX_PATH-(slash+1-path),L"hdays.dat");

	HANDLE hFile=CreateFile(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
	if (hFile==INVALID_HANDLE_VALUE) return;
	DWORD size=GetFileSize(hFile,NULL), got=0;
	char* bytes=(char*)malloc(MAX_BYTES);
	wchar_t* text=(wchar_t*)malloc((MAX_BYTES+1)*sizeof(wchar_t));
	if (bytes && text && size && size<=MAX_BYTES && ReadFile(hFile,bytes,size,&got,NULL) && got) {
		int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,bytes,got,text,MAX_BYTES);
		if (!n) n=MultiByteToWideChar(1251,0,bytes,got,text,MAX_BYTES);
		text[n]=0;

		bool bSection=false;
		wchar_t* next=NULL;
		wchar_t* first=text[0]==0xFEFF ? text+1 : text; //skip the byte order mark
		for (wchar_t* line=wcstok_s(first,L"\r\n",&next);line && iHolidays<HOLIDAYS_MAX;line=wcstok_s(NULL,L"\r\n",&next)) {
			while (*line==L' ' || *line==L'\t') line++;
			if (line[0]==L'/' && line[1]==L'/') continue;
			if (line[0]==L'[') bSection=!_wcsnicmp(line,L"[HOLYDAYS]",10);
			else if (bSection && ParseHoliday(line,&holidays[iHolidays])) iHolidays++;
		}
	}
	free(text);
	free(bytes);
	CloseHandle(hFile);
}

bool IsHoliday(int year,int month,int day)
{
	int n=DayNumber(year,month,day);
	for (int i=0;i<iHolidays;i++)
		if (HolidayNumber(holidays[i],year)==n) return true;
	return false;
}

//Text of all the holidays on this day. False if there are none.
bool GetHolidayText(int year,int month,int day,wchar_t* out,size_t size)
{
	out[0]=0;
	int n=DayNumber(year,month,day);
	for (int i=0;i<iHolidays;i++) {
		if (HolidayNumber(holidays[i],year)!=n) continue;
		if (out[0]) wcsncat_s(out,size,L"\n",_TRUNCATE);
		wcsncat_s(out,size,holidays[i].name,_TRUNCATE);
		if (holidays[i].text[0]) {
			wcsncat_s(out,size,L"\n",_TRUNCATE);
			wcsncat_s(out,size,holidays[i].text,_TRUNCATE);
		}
	}
	return out[0]!=0;
}

//Holidays of the month whose name is at this point, one per line by date.
//False if there is no month name there or the month has no holidays.
bool GetMonthText(POINT pt,wchar_t* out,size_t size)
{
	out[0]=0;
	int month=View.iMonth-Screen.wMonth/2;
	int year=View.iYear;
	if (month<1) { month+=12; year--; }
	for (int k=0;k<Screen.wMonth;k++,month++) {
		if (month>12) { month=1; year++; }
		if (!PtInRect(&pRcMonth[k],pt)) continue;
		int first=DayNumber(year,month,1),days=DaysInMonth(year,month);
		for (int day=1;day<=days;day++)
			for (int i=0;i<iHolidays;i++) {
				if (HolidayNumber(holidays[i],year)!=first+day-1) continue;
				wchar_t line[80];
				swprintf_s(line,80,L"%s%d: %s",out[0] ? L"\n" : L"",day,holidays[i].name);
				wcsncat_s(out,size,line,_TRUNCATE);
			}
		break;
	}
	return out[0]!=0;
}

//Rebuild and resize the calendar in place: new day or new number of months
void RefreshLayout(HWND hWnd)
{
	int iOldWidth=Screen.wSizeX;
	POINT pt=ptMouse;
	GetLocalTime(&time);
	UpdateMetrics();
	CalculateLayout();
	HideHint(hWnd);
	iSelectedDay=-1;
	ptMouse.x=ptMouse.y=-1;
	SetWindowPos(hWnd,HWND_TOPMOST,
		pDt.right-Screen.wSizeX-Screen.wBorderX, pDt.bottom-Screen.wSizeY-Screen.wBorderY,
		Screen.wSizeX, Screen.wSizeY, SWP_NOACTIVATE);
	SetRects(hWnd);
	InvalidateRect(hWnd,NULL,FALSE);
	//The mouse has not moved, but there is something else under it. The right edge stays in place
	if (pt.x!=-1) {
		pt.x+=Screen.wSizeX-iOldWidth;
		MouseMoved(hWnd,pt);
	}
}

//Строим карту дней: num месяцев вокруг данного, по неделе в столбце
void CalculateMonth(int year,int month,int num)
{
	//Первый месяц на экране
	month-=num/2;
	if (month<1) { month+=12; year--; }

	//Карта начинается с понедельника недели, в которой 1-е число первого месяца
	int first=DayNumber(year,month,1);
	int offset=(first+2)%7; //день недели 1-го числа, понедельник - 0
	int i=offset; //место 1-го числа месяца на карте

	ZeroMemory(pDayMap,sizeof(pDayMap));
	ZeroMemory(pRcMonth,sizeof(pRcMonth));

	//Конец месяца, предшествующего первому
	int prev=month>1 ? DaysInMonth(year,month-1) : 31;
	for (int k=0;k<offset;k++) {
		pDayMap[k].iDay=prev-offset+1+k;
		pDayMap[k].iMonth=month>1 ? month-1 : 12;
		pDayMap[k].iYear=month>1 ? year : year-1;
	}

	//Столбцов всегда столько, чтобы хватило самым длинным месяцам: окно не прыгает при прокрутке
	Screen.wColumns=(WORD)((num*31+5+6)/7);
	int total=Screen.wColumns*7;
	for (int m=0;m<=num;m++) {
		int days=DaysInMonth(year,month);
		//Название месяца стоит над столбцами от его первого до первого столбца следующего
		int left=iLeft+i/7*iStep;
		if (m) pRcMonth[m-1].right=left;
		if (m<num) SetRect(&pRcMonth[m],left,iTop-iGap-iCell,iLeft+Screen.wColumns*iStep,iTop-iGap);
		for (int d=1;d<=days && i<total;d++,i++) {
			pDayMap[i].iDay=d;
			pDayMap[i].iMonth=month;
			pDayMap[i].iYear=year;
		}
		if (++month>12) { month=1; year++; }
	}

	Screen.wSizeX=iLeft+Screen.wColumns*iStep-iGap+S(10);

	for (int k=0;k<total;k++) {
		stDAY& d=pDayMap[k];
		swprintf_s(d.strDay,3,L"%d",d.iDay);
		d.rcDay.left=iLeft+k/7*iStep;
		d.rcDay.top=iTop+k%7*iStep;
		d.rcDay.right=d.rcDay.left+iCell;
		d.rcDay.bottom=d.rcDay.top+iCell;
	}
}

//Читаем количество месяцев из реестра, при необходимости создаем ключ
void RegistryTrack()
{
	HKEY hkRegKey;
	DWORD dwData=0,type=0,size=sizeof(dwData);
	Screen.wMonth=MONTHS_MIN;
	if (RegCreateKeyEx(HKEY_CURRENT_USER,REG_KEY,0,NULL,REG_OPTION_NON_VOLATILE,KEY_QUERY_VALUE | KEY_SET_VALUE,NULL,&hkRegKey,NULL)) return;
	LONG err=RegQueryValueEx(hkRegKey,REG_MONTHS,NULL,&type,(LPBYTE)&dwData,&size);
	RegCloseKey(hkRegKey);
	//Missing, wrong type or out of range: keep the default
	if (!err && type==REG_DWORD && dwData>=MONTHS_MIN && dwData<=MONTHS_MAX) Screen.wMonth=(WORD)dwData;
}

//Язык: ru или uk. Если значения нет, создаем его с ru
void LoadLanguage()
{
	HKEY hkRegKey;
	wchar_t code[8]={0};
	DWORD type=0,size=sizeof(code)-sizeof(wchar_t);
	lang=&languages[0];
	if (RegOpenKeyEx(HKEY_CURRENT_USER,REG_KEY,0,KEY_QUERY_VALUE | KEY_SET_VALUE,&hkRegKey)) return;
	LONG err=RegQueryValueEx(hkRegKey,REG_LANGUAGE,NULL,&type,(LPBYTE)code,&size);
	if (err==ERROR_FILE_NOT_FOUND) RegSetValueEx(hkRegKey,REG_LANGUAGE,0,REG_SZ,(const BYTE*)L"ru",3*sizeof(wchar_t));
	RegCloseKey(hkRegKey);
	if (err || type!=REG_SZ) return;
	for (int i=0;i<2;i++)
		if (!_wcsicmp(code,languages[i].code)) lang=&languages[i];
}

//Сохраняем значение в реестр
void RegistryUpdate()
{
	HKEY hkRegKey;
	DWORD dwData=Screen.wMonth;
	if (RegOpenKeyEx(HKEY_CURRENT_USER,REG_KEY,0,KEY_SET_VALUE,&hkRegKey)) return;
	RegSetValueEx(hkRegKey,REG_MONTHS,0,REG_DWORD,(const BYTE*)&dwData,sizeof(dwData));
	RegCloseKey(hkRegKey);
}

//Мышка двинулась: отмечаем день под ней и готовим подсказку.
//Точка -1,-1 означает, что мышка ушла из окна.
void MouseMoved(HWND hWnd,POINT pt)
{
	if (pt.x==ptMouse.x && pt.y==ptMouse.y) return; //Windows repeats the message on its own
	HideHint(hWnd);

	for (int i=0;i<BTN_COUNT;i++)
		if (PtInRect(&rcButton[i],pt)!=PtInRect(&rcButton[i],ptMouse)) InvalidateRect(hWnd,&rcButton[i],FALSE);
	if (PtInRect(&rcTime,pt)!=PtInRect(&rcTime,ptMouse)) InvalidateRect(hWnd,&rcTime,FALSE);
	ptMouse=pt;

	int iDay=-1;
	for (int i=0;i<Screen.wColumns*7 && iDay==-1;i++)
		if (PtInRect(&pDayMap[i].rcDay,pt)) iDay=i;
	if (iDay!=iSelectedDay) {
		if (iSelectedDay!=-1) InvalidateRect(hWnd,&pDayMap[iSelectedDay].rcDay,FALSE);
		if (iDay!=-1) InvalidateRect(hWnd,&pDayMap[iDay].rcDay,FALSE);
		iSelectedDay=iDay;
	}

	bool bText=iDay!=-1 ? GetHolidayText(pDayMap[iDay].iYear,pDayMap[iDay].iMonth,pDayMap[iDay].iDay,hint.text,2048)
		: GetMonthText(pt,hint.text,2048);
	if (bText) SetTimer(hWnd,TM_HINT,HINT_DELAY,NULL);
}

void HideHint(HWND hWnd)
{
	KillTimer(hWnd,TM_HINT);
	if (hint.bVisible) InvalidateRect(hWnd,&hint.rcHint,FALSE);
	hint.bVisible=false;
}

//Мышка постояла на месте - показываем подсказку, потом прячем
void OnHintTimer(HWND hWnd)
{
	if (hint.bVisible) {
		HideHint(hWnd);
		return;
	}

	//Размер текста
	RECT rcText={0,0,rcDays.right-rcDays.left-2*S(8),0};
	HDC hDC=GetDC(hWnd);
	HGDIOBJ oldFont=SelectObject(hDC,fntDay);
	DrawText(hDC,hint.text,-1,&rcText,DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT);
	SelectObject(hDC,oldFont);
	ReleaseDC(hWnd,hDC);

	//Возле мышки: ниже, а если там нет места, то выше
	RECT& rc=hint.rcHint;
	int w=rcText.right+2*S(8),h=rcText.bottom+2*S(5);
	int x=ptMouse.x+S(12),y=ptMouse.y+S(18);
	if (x+w>rcDays.right) x=rcDays.right-w;
	if (y+h>rcDays.bottom) y=ptMouse.y-S(8)-h;
	if (y<S(4)) y=S(4);
	SetRect(&rc,x,y,x+w,y+h);
	hint.bVisible=true;
	InvalidateRect(hWnd,&rc,FALSE);
	SetTimer(hWnd,TM_HINT,HINT_TIME,NULL);
}
