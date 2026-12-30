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

//Allowed number of months on screen
#define MONTHS_MIN 3
#define MONTHS_MAX 7

#define BLACK RGB(0,0,0) //Черный
#define RED RGB(180,0,0) //Красный
#define RED_DARK RGB(180,100,100) //Красный
#define MONTH_COLOR RGB(230,235,230) //Фон названий месяцев
#define TMONTH_COLOR RGB(30,55,30) //Текст названий месяцев
#define W_COLOR RGB(215,220,215) //Фон названий дней недели
#define DAYBG_COLOR RGB(45,90,40) //Фон для текущего дня
#define DAY_COLOR RGB(245,255,245) //Текст текущего дня
#define LINES_COLOR RGB(210,210,210) //Разделительные линии
#define BG_COLOR RGB(255,255,255) //Общий фон
#define TEXT_COLOR RGB(35,80,35) //Обычный текст
#define TEXT_COLOR_DARK RGB(115,140,115) //Обычный текст, серый
#define SELECTED_DAY_COLOR RGB(179,188,179) //Фон выбранного мышкой дня

//My Global
HWND hWnd;
bool bwinState = FALSE;
bool msTrack = FALSE;
bool bRestart = false;
bool bQuit = false;
SYSTEMTIME time;
HFONT fntMonth, fntTime;
RECT rcDays, rcClient, rcExit, rcMini, rcTime, rcWeekLeft, rcWeekRight, rcMonth;
RECT pRcMonth[12];
RECT pDt; //Free area of the main screen, without the taskbar

//Sizes in pixels at the current DPI
int iDpi=96;
int iCell=20, iGap=2, iStep=22; //day cell, gap between cells, cell+gap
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

wchar_t wNames[7][3] = {(L"Пн"),(L"Вт"),(L"Ср"),(L"Чт"),(L"Пт"),(L"Сб"),(L"Вс")};
wchar_t wNamesBig[7][15] = {(L" понедельник"),(L" вторник"),(L" среда"),(L" четверг"),(L" пятница"),(L" суббота"),(L" воскресенье")};
wchar_t sMonth[12][25] = {(L" января "),(L" февраля "),(L" марта "),(L" апреля "),(L" мая "),(L" июня "),(L" июля "),(L" августа "),(L" сентября "),(L" октября "),(L" ноября "),(L" декабря ")};
const wchar_t* month[13] = {L"",
	L"Январь/Сiчень",
	L"Февраль/Лютий",
	L"Март/Березень",
	L"Апрель/Квiтень",
	L"Май/Травень",
	L"Июнь/Червень",
	L"Июль/Липень",
	L"Август/Серпень",
	L"Сентябрь/Вересень",
	L"Октябрь/Жовтень",
	L"Ноябрь/Листопад",
	L"Декабрь/Грудень"};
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
	DeleteObject(fntMonth);
	DeleteObject(fntTime);
	fntMonth=fntTime=NULL;
	delete ptrayIcon; //removes the icon from the tray
	ptrayIcon=NULL;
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
    
	LoadHolidays();

	//Калькулируем количество столбцов и размер экрана
	CalculateLayout();

	//Создаем окно

   hWnd = CreateWindow(szWindowClass, szTitle, WS_POPUPWINDOW | WS_SYSMENU,
	   pDt.right-Screen.wSizeX-Screen.wBorderX , pDt.bottom-Screen.wSizeY-Screen.wBorderY, 
	   Screen.wSizeX, Screen.wSizeY, NULL, NULL, hInstance, NULL);
   SetWindowPos(hWnd,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE);

   if (!hWnd)
   {
      return FALSE;
   }

   //Setting tray icon
   ptrayIcon=new SystemTrayIcon();
   ptrayIcon->FAdd(hWnd,TRAYICON,LoadIcon(hInstance, MAKEINTRESOURCE(IDI_TRAY2)),L"Календарь",WM_TRAY);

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

//One line of text in the middle of a filled rectangle
void DrawLabel(HDC hDC,const wchar_t* text,RECT rc,COLORREF textColor,COLORREF bgColor)
{
	Fill(hDC,rc,bgColor);
	SetBkColor(hDC,bgColor);
	SetTextColor(hDC,textColor);
	DrawText(hDC,text,-1,&rc,DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

//Рисуем линии месяца по количеству столбцов
void DrawLns(HDC hDC)
{
	RECT tm={rcDays.left+S(5),rcDays.top+iCell,rcDays.right-S(5),rcDays.top+iCell+iGap}; //горизонтальные
	for (int i=1;i<7;i++) {
		Fill(hDC,tm,LINES_COLOR);
		OffsetRect(&tm,0,iStep);
	}
	SetRect(&tm,rcDays.left+iCell,rcDays.top+S(5),rcDays.left+iCell+iGap,rcDays.bottom-S(5)); //вертикальные
	for (int i=1;i<Screen.wColumns;i++) {
		Fill(hDC,tm,LINES_COLOR);
		OffsetRect(&tm,iStep,0);
	}
}

//Рисуем день
void DrawDay(HDC hDC,int i)
{
	const stDAY& d=pDayMap[i];
	if (!RectVisible(hDC,&d.rcDay)) return; //not in the part being repainted

	bool bToday=d.iDay==Today.iDay && d.iMonth==Today.iMonth;
	bool bSelected=i==iSelectedDay;
	bool bRed=i%7>=5 || d.bHoliday; //выходной или праздник
	COLORREF bg,text;
	if (bToday) {
		bg=bSelected ? DAY_COLOR : DAYBG_COLOR;
		text=bSelected ? DAYBG_COLOR : DAY_COLOR;
	}
	else if (bSelected) {
		bg=SELECTED_DAY_COLOR;
		text=BG_COLOR;
	}
	else {
		bg=d.iMonth%2 ? BG_COLOR : MONTH_COLOR; //нечетный и четный месяц
		if (d.iMonth==Today.iMonth) text=bRed ? RED : TEXT_COLOR;
		else text=bRed ? RED_DARK : TEXT_COLOR_DARK;
	}
	DrawLabel(hDC,d.strDay,d.rcDay,text,bg);

	//Small square in the corner of a holiday, so it is seen on weekends and today as well
	if (d.bHoliday) {
		RECT rc={d.rcDay.right-S(4),d.rcDay.top,d.rcDay.right,d.rcDay.top+S(4)};
		Fill(hDC,rc,bToday && !bSelected ? DAY_COLOR : RED); //light on the dark cell of today
	}
}

//Рисуем подсказку
void DrawHint(HDC hDC)
{
	if (!hint.bVisible) return;
	bool bDay=iSelectedDay!=-1;
	COLORREF color=bDay ? RED : BLACK;
	RECT rc=hint.rcHint;
	Fill(hDC,rc,BG_COLOR);
	InflateRect(&rc,-2*S(3),-S(3));
	SetBkColor(hDC,BG_COLOR);
	SetTextColor(hDC,color);
	DrawText(hDC,hint.text,-1,&rc,(bDay ? DT_CENTER : DT_LEFT) | DT_WORDBREAK | DT_NOPREFIX);
	SetDCBrushColor(hDC,color);
	FrameRect(hDC,&hint.rcHint,(HBRUSH)GetStockObject(DC_BRUSH));
}

//Собственно календарь, весь целиком
void DrawCalendar(HDC hDC)
{
	HGDIOBJ oldFont=SelectObject(hDC,fntMonth);

	//Заливаем фон
	Fill(hDC,rcClient,BG_COLOR);
	Fill(hDC,rcWeekLeft,W_COLOR);
	Fill(hDC,rcWeekRight,W_COLOR);
	RECT rc=rcMonth;
	rc.bottom=iCell;
	Fill(hDC,rc,MONTH_COLOR);

	//Рисуем названия дней недели
	for (int i=0;i<7;i++) {
		RECT wL={rcWeekLeft.left,rcWeekLeft.top+i*iStep,rcWeekLeft.right,rcWeekLeft.top+i*iStep+iCell};
		RECT wR={rcWeekRight.left,wL.top,rcWeekRight.right,wL.bottom};
		DrawLabel(hDC,wNames[i],wL,i<5 ? BLACK : RED,W_COLOR);
		DrawLabel(hDC,wNames[i],wR,i<5 ? BLACK : RED,W_COLOR);
	}

	//Рисуем карту дней
	DrawLns(hDC);
	for (int i=0;i<Screen.wColumns*7;i++) DrawDay(hDC,i);

	//Рисуем названия месяцев
	for (int j=0;j<Screen.wMonth;j++) {
		int m=(Today.iMonth-Screen.wMonth/2+j+11)%12+1;
		DrawLabel(hDC,month[m],pRcMonth[j],TMONTH_COLOR,m%2 ? BG_COLOR : MONTH_COLOR);
	}

	//Количество месяцев, выход и минимизация
	wchar_t str[128];
	RECT rcMonthNum={Screen.wSizeX-iCell,iCell,Screen.wSizeX,2*iCell};
	swprintf_s(str,128,L"%d",(int)Screen.wMonth);
	DrawLabel(hDC,str,rcMonthNum,BLACK,BG_COLOR);
	if (PtInRect(&rcExit,ptMouse)) DrawLabel(hDC,L"X",rcExit,DAYBG_COLOR,BG_COLOR);
	if (PtInRect(&rcMini,ptMouse)) DrawLabel(hDC,L"C",rcMini,DAYBG_COLOR,BG_COLOR);

	//Дата и время
	SelectObject(hDC,fntTime);
	swprintf_s(str,128,L"%d%s%d года,%s, %d:%02d:%02d",time.wDay,sMonth[time.wMonth-1],time.wYear,
		wNamesBig[(time.wDayOfWeek+6)%7],time.wHour,time.wMinute,time.wSecond);
	DrawLabel(hDC,str,rcTime,BLACK,W_COLOR);

	SelectObject(hDC,fntMonth);
	DrawHint(hDC);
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
		RefreshLayout(hWnd);
		return 0;
	}

	switch (message) 
	{
	//получаем сообщения из трея
	case WM_TRAY:
		if (lParam==WM_LBUTTONDOWN || lParam==WM_RBUTTONDOWN) ShowCalendar(hWnd,!bwinState);
		break;
	case WM_SHOWCALENDAR:
		ShowCalendar(hWnd,true);
		break;
	//The screen, its scale or the taskbar has changed
	case WM_DISPLAYCHANGE:
	case WM_DPICHANGED:
		RefreshLayout(hWnd);
		break;
	case WM_SETTINGCHANGE:
		if (wParam==SPI_SETWORKAREA) RefreshLayout(hWnd);
		break;
	//команды меню
	case WM_LBUTTONDOWN:
	{
		POINT pt={(short)LOWORD(lParam),(short)HIWORD(lParam)};
		if (PtInRect(&rcExit,pt)) DestroyWindow(hWnd);
		else if (PtInRect(&rcMini,pt)) ShowCalendar(hWnd,false);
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
			case 0x21: //PageUp
				if (Screen.wMonth<MONTHS_MAX) {
					Screen.wMonth++;
					RefreshLayout(hWnd);
				}
				break;
			case 0x22: //PageDown
				if (Screen.wMonth>MONTHS_MIN) {
					Screen.wMonth--;
					RefreshLayout(hWnd);
				}
				break;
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
	CalculateMonth(Today.iYear,Today.iMonth,Screen.wMonth);
	for (int i=0;i<Screen.wColumns*7;i++)
		pDayMap[i].bHoliday=IsHoliday(pDayMap[i].iYear,pDayMap[i].iMonth,pDayMap[i].iDay);
}

//Set the areas of the window from its size
void SetRects(HWND hWnd)
{
	GetClientRect(hWnd,&rcClient);
	SetRect(&rcExit,Screen.wSizeX-iCell,0,Screen.wSizeX,iCell); //Выход
	SetRect(&rcMini,Screen.wSizeX-iCell,Screen.wSizeY-iCell,Screen.wSizeX,Screen.wSizeY); //Минимизация
	SetRect(&rcTime,iCell,Screen.wSizeY-iCell,Screen.wSizeX-iCell,Screen.wSizeY);
	SetRect(&rcWeekLeft,0,2*iCell,iCell,Screen.wSizeY-iCell);
	SetRect(&rcWeekRight,Screen.wSizeX-iCell,2*iCell,Screen.wSizeX,Screen.wSizeY-iCell);
	SetRect(&rcMonth,iCell,0,Screen.wSizeX-iCell,2*iCell);
	SetRect(&rcDays,iCell,2*iCell,Screen.wSizeX-iCell,Screen.wSizeY-iCell);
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

HFONT CreateAppFont(const wchar_t* name,int px,int weight)
{
	LOGFONT lFnt;
	ZeroMemory(&lFnt,sizeof(lFnt));
	lFnt.lfHeight=-S(px);
	lFnt.lfWeight=weight;
	lFnt.lfCharSet=RUSSIAN_CHARSET;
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
	iCell=S(20);
	iGap=S(2);
	iStep=iCell+iGap;
	Screen.wSizeY=2*iCell+7*iCell+6*iGap+iCell; //Title+Days+TimeDisplay
	Screen.wBorderX=Screen.wBorderY=S(5);
	SystemParametersInfo(SPI_GETWORKAREA,0,&pDt,0);

	DeleteObject(fntMonth);
	DeleteObject(fntTime);
	fntMonth=CreateAppFont(L"Tahoma",10,FW_BOLD);
	fntTime=CreateAppFont(L"Verdana",9,FW_NORMAL);
}

//Show or hide the calendar
void ShowCalendar(HWND hWnd,bool bShow)
{
	bwinState=bShow;
	if (bShow) {
		RefreshLayout(hWnd);
		ShowWindow(hWnd, SW_SHOW);
		StartClock(hWnd);
	}
	else {
		KillTimer(hWnd,TM_CLOCK);
		HideHint(hWnd);
		ShowWindow(hWnd, SW_HIDE);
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
	int month=Today.iMonth-Screen.wMonth/2;
	int year=Today.iYear;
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
	GetLocalTime(&time);
	UpdateMetrics();
	CalculateLayout();
	//Everything may have moved: wait for the mouse to move again
	HideHint(hWnd);
	iSelectedDay=-1;
	ptMouse.x=ptMouse.y=-1;
	SetWindowPos(hWnd,HWND_TOPMOST,
		pDt.right-Screen.wSizeX-Screen.wBorderX, pDt.bottom-Screen.wSizeY-Screen.wBorderY,
		Screen.wSizeX, Screen.wSizeY, SWP_NOACTIVATE);
	SetRects(hWnd);
	InvalidateRect(hWnd,NULL,FALSE);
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

	int total=0; //дней на карте, целое число недель
	for (int m=0;m<=num;m++) {
		int days=DaysInMonth(year,month);
		//Столбцы, в которых стоит название месяца; у соседних есть общий столбец
		int left=iCell+i/7*iStep;
		if (m<num) {
			pRcMonth[m].left=m ? left : iCell;
			pRcMonth[m].right=iCell+(i+days-1)/7*iStep+iCell;
			pRcMonth[m].top=month%2 ? 0 : iCell;
			pRcMonth[m].bottom=pRcMonth[m].top+iCell;
			//Месяц начинается с понедельника: общего столбца нет
			if (m && i%7==0) pRcMonth[m-1].right=left;
			total=((i+days-1)/7+1)*7;
		}
		for (int d=1;d<=days && (m<num || i<total);d++,i++) {
			pDayMap[i].iDay=d;
			pDayMap[i].iMonth=month;
			pDayMap[i].iYear=year;
		}
		if (++month>12) { month=1; year++; }
	}

	Screen.wColumns=total/7;
	Screen.wSizeX=2*iCell+Screen.wColumns*iStep-iGap;

	for (int k=0;k<total;k++) {
		stDAY& d=pDayMap[k];
		swprintf_s(d.strDay,3,L"%d",d.iDay);
		d.rcDay.left=iCell+k/7*iStep;
		d.rcDay.top=2*iCell+k%7*iStep;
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

	if (PtInRect(&rcExit,pt)!=PtInRect(&rcExit,ptMouse)) InvalidateRect(hWnd,&rcExit,FALSE);
	if (PtInRect(&rcMini,pt)!=PtInRect(&rcMini,ptMouse)) InvalidateRect(hWnd,&rcMini,FALSE);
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
	const int iBorder=S(3);
	RECT rcText={0,0,rcDays.right-rcDays.left-4*iBorder,0};
	HDC hDC=GetDC(hWnd);
	HGDIOBJ oldFont=SelectObject(hDC,fntMonth);
	DrawText(hDC,hint.text,-1,&rcText,DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT);
	SelectObject(hDC,oldFont);
	ReleaseDC(hWnd,hDC);

	RECT& rc=hint.rcHint;
	int iHeight=rcText.bottom+2*iBorder;
	if (iSelectedDay!=-1) {
		//О празднике: во всю ширину. Для понедельника-среды внизу, для четверга-воскресенья вверху
		if (iHeight>rcDays.bottom-rcDays.top) iHeight=rcDays.bottom-rcDays.top;
		rc=rcDays;
		if (iSelectedDay%7>2) rc.bottom=rc.top+iHeight;
		else rc.top=rc.bottom-iHeight;
	}
	else {
		//О месяце: возле мышки, но не выходя за окно
		int x=ptMouse.x+S(15),y=ptMouse.y+S(10);
		SetRect(&rc,x,y,x+rcText.right+4*iBorder,y+iHeight);
		if (rc.right>rcDays.right) OffsetRect(&rc,rcDays.right-rc.right,0);
		if (rc.bottom>rcDays.bottom) rc.bottom=rcDays.bottom;
	}
	hint.bVisible=true;
	InvalidateRect(hWnd,&rc,FALSE);
	SetTimer(hWnd,TM_HINT,HINT_TIME,NULL);
}
