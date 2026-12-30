// TrayCalendar.cpp : Defines the entry point for the application.
//

#include "stdafx.h"
#include "TrayCalendar.h"
#include "SystemTrayIcon.h"

#define MAX_LOADSTRING 100
#define TRAYICON 1
#define WSCALE 1
#define HK_MINIMIZE 101
#define HK_QUIT 102
#define HK_RESTART 103

#define TM_CLOCK 104
#define TM_REDRAW 105

#define WM_TRAY WM_USER //messages from the tray icon
#define WM_SHOWCALENDAR (WM_APP+1) //a second copy was started
#ifndef WM_DPICHANGED
#define WM_DPICHANGED 0x02E0
#endif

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
#define BG_COLOR_DARK RGB(240,240,202) //Общий фон, темный
#define TEXT_COLOR_DARK RGB(115,140,115) //Обычный текст, серый
#define SELECTED_DAY_COLOR RGB(179,188,179) //Фон выбранного мышкой дня

//My Global
HWND hWnd;
bool bwinState = FALSE;
bool msTrack = FALSE;
bool bRestart = false;
bool bQuit = false;
bool bRepainted=false;
HICON hIcon = NULL;
SYSTEMTIME time;
TIME_ZONE_INFORMATION timezone;
unsigned int iHourZone;
HBRUSH brBg, brCDay, brDay, brCDayBg, brLn, brW, brBlack, brRed, brMonth, brSelected;
HBRUSH brBgD, brDayD;
HFONT sysFont,fntMonth,fntDays, fntTime;
RECT rcDay, rcDays, rcClient, rcExit, rcMini, rcTime, rcWeekLeft, rcWeekRight, rcMonth;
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
struct stHOLIDAY
{
	int iDay;
	int iMonth;
	wchar_t name[64];
	wchar_t text[256];
} holidays[HOLIDAYS_MAX];
int iHolidays=0;
wchar_t strHoliday[1024]; //tooltip of the selected day
wchar_t strMonth[2048]; //tooltip of the month under the mouse

//Structures
//Config
struct stCONFIG
{
	UINT HintDelayTime;
	UINT HintHideTime;
	UINT RedrawTimer;
} config;

//Time
struct stTIME
{
	WORD wYear;
	WORD wMonth;
	WORD wDAY;
	WORD wHour;
	WORD wMinute;
};

//Event
struct stEVENT
{
	stTIME schTime; //Время срабатывания
	wchar_t note[256]; //Описание
	WORD wSound;    //Звук срабатывания
};

//Each day
struct stDAY
{
	int iDay; //День
	wchar_t strDay[3]; //День (строка)
	int iWeekDay; //День недели
	int iMonth; //Месяц
	bool bHoliday; //Праздник?
	wchar_t HolidayNote[128]; //Коментарий к празднику
	RECT rcDay; //квадрат текущего дня на экране
	HBRUSH DayBrush; //Браш для заливки фона
	COLORREF bkColor; //Цвет фона
	COLORREF textColor; //Цвет текста
	bool bUpdate; //Необходимо обновить при следующей перерисовке
	bool bSelected; //Над этим днем мышь?
} Day;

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

//Подсказка
struct stHINT
{
	RECT rcHint;
	int xPos;
	int yPos;
	bool bShow;
	bool bInvalidated;
	UINT iDelay;
} hint, dtHint;

int weekDay[] = {6,0,1,2,3,4,5};
int colMonth[] = {31,31,28,31,30,31,30,31,31,30,31,30,31,31,28};
wchar_t wNames[7][3] = {(L"Пн"),(L"Вт"),(L"Ср"),(L"Чт"),(L"Пт"),(L"Сб"),(L"Вс")};
wchar_t wNamesBig[7][15] = {(L" понедельник"),(L" вторник"),(L" среда"),(L" четверг"),(L" пятница"),(L" суббота"),(L" воскресенье")};
wchar_t sMonth[12][25] = {(L" января "),(L" февраля "),(L" марта "),(L" апреля "),(L" мая "),(L" июня "),(L" июля "),(L" августа "),(L" сентября "),(L" октября "),(L" ноября "),(L" декабря ")};
wchar_t month[15][25];
int day, xPos, yPos;
stDAY pDayMap[256];
int iStartDay,iStartMonth,iSelectedDay=-1;
WORD wLayoutYear; //year the day map was built for

SystemTrayIcon* ptrayIcon;

// Global Variables:
HINSTANCE hInst;								// current instance
TCHAR szTitle[MAX_LOADSTRING];					// The title bar text
TCHAR szWindowClass[MAX_LOADSTRING];			// the main window class name

//My forwards
bool CleanUp(HWND hWnd);
bool CleanForRestart(HWND hWnd, HINSTANCE hInstance);
bool DrawLns(HDC hDC);
void SetFebruary(int year,int month);
void CalculateMonth(WORD num);
void CalculateLayout();
void SetRects(HWND hWnd);
void RefreshLayout(HWND hWnd);
void UpdateMetrics();
void ShowCalendar(HWND hWnd,bool bShow);
void LoadHotkeys(HWND hWnd);
void LoadHolidays();
bool GetHolidayText(int day,int month,wchar_t* out,size_t size);
bool GetMonthText(POINT pt,wchar_t* out,size_t size);
bool RegistryTrack();
bool RegistryUpdate();
void DrawHint(HDC hDC,WORD xPos,WORD yPos,COLORREF bgColor, COLORREF textColor,const wchar_t* text);
void DrawHintHolyday(HDC hDC,COLORREF bgColor, COLORREF textColor,const wchar_t* text);
void DayMapUpdate(HDC hDC);
void DayMapMouseCheck();

// Forward declarations of functions included in this code module:
ATOM				MyRegisterClass(HINSTANCE hInstance);
BOOL				InitInstance(HINSTANCE, int);
LRESULT CALLBACK	WndProc(HWND, UINT, WPARAM, LPARAM);
LRESULT CALLBACK	About(HWND, UINT, WPARAM, LPARAM);

char* GetErrorText(DWORD nErrorCode)
{
	char* msg;
	// Ask Windows to prepare a standard message for a GetLastError() code:
	FormatMessageA(
		FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
		NULL,
		nErrorCode,
		MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
		(LPSTR)&msg,
		0,
		NULL
		);
	// Return the message
	return(msg);
}


//Чистим за собой
bool CleanUp(HWND hWnd)
{
	//Удаляем браши
	DeleteObject(brBg);
	DeleteObject(brBgD);
	DeleteObject(brCDay);
	DeleteObject(brCDayBg);
	DeleteObject(brDay);
	DeleteObject(brDayD);
	DeleteObject(brLn);
	DeleteObject(brMonth);
	DeleteObject(brBlack);
	DeleteObject(brRed);
	DeleteObject(brW);
	DeleteObject(brSelected);
	DeleteObject(fntMonth);
	DeleteObject(fntTime);
	fntMonth=fntTime=NULL;
	ptrayIcon->FDelete();
	delete ptrayIcon;
	ptrayIcon=NULL;
	for (int i=0;i<HOTKEY_COUNT;i++) UnregisterHotKey(hWnd,hotkeys[i].id);
	return true;
}

//Чистим переменные и удаляем классы и окна для перезапуска
bool CleanForRestart(HWND hWnd, HINSTANCE hInstance)
{
	DeleteObject(brBg);
	DeleteObject(brBgD);
	DeleteObject(brCDay);
	DeleteObject(brCDayBg);
	DeleteObject(brDay);
	DeleteObject(brDayD);
	DeleteObject(brLn);
	DeleteObject(brMonth);
	DeleteObject(brBlack);
	DeleteObject(brRed);
	DeleteObject(brW);
	DeleteObject(brSelected);
	DeleteObject(fntMonth);
	DeleteObject(fntTime);
	fntMonth=fntTime=NULL;
	for (int i=0;i<HOTKEY_COUNT;i++) UnregisterHotKey(hWnd,hotkeys[i].id);

	ptrayIcon->FDelete();
	delete ptrayIcon;
	ptrayIcon=NULL;
	UnregisterClass(szWindowClass,hInstance);
	DestroyWindow(hWnd);
	return true;
}

//Рисуем линии месяца по количеству столбцов
bool DrawLns(HDC hDC)
{
	RECT tm;
	tm.left=rcDays.left+S(5); //горизонтальные
	tm.top=rcDays.top+iCell;
	tm.right=rcDays.right-S(5);
	tm.bottom=tm.top+iGap;
	for(int i=1;i<7;i++) {
		FillRect(hDC,&tm,brLn);
		tm.top+=iStep;
		tm.bottom+=iStep;
	}
	
	tm.left=rcDays.left+iCell; //вертикальные
	tm.top=rcDays.top+S(5);
	tm.right=tm.left+iGap;
	tm.bottom=rcDays.bottom-S(5);
	for(int i=1;i<Screen.wColumns;i++) {
		FillRect(hDC,&tm,brLn);
		tm.left+=iStep;
		tm.right+=iStep;
	}

	return true;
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
		GetTimeZoneInformation(&timezone);
		iHourZone=abs(timezone.Bias+timezone.DaylightBias)/60;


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
				CleanForRestart(hWnd,hInstance);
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
	wcex.hbrBackground	= (HBRUSH)(COLOR_WINDOW+1);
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
	
	//Очистим структуры
	ZeroMemory(&Day,sizeof(Day));
	ZeroMemory(&Screen,sizeof(Screen));

	config.HintDelayTime=1000;
	config.HintHideTime=5000;
	config.RedrawTimer=50;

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
   hIcon=LoadIcon(hInstance, MAKEINTRESOURCE(IDI_TRAY2));
   ptrayIcon=new SystemTrayIcon();
   ptrayIcon->FAdd(hWnd,TRAYICON,hIcon,L"Календарь",WM_TRAY);
   RedrawWindow(hWnd, NULL, NULL, NULL);

   //Регистрируем горячую клавишу
   LoadHotkeys(hWnd);

   //Создаем браши и все остальное
   brBg=CreateSolidBrush(BG_COLOR);
   brBgD=CreateSolidBrush(BG_COLOR_DARK);
   brW=CreateSolidBrush(W_COLOR);
   brCDayBg=CreateSolidBrush(DAYBG_COLOR);
   brCDay=CreateSolidBrush(DAY_COLOR);
   brDay=CreateSolidBrush(TEXT_COLOR);
   brDayD=CreateSolidBrush(TEXT_COLOR_DARK);
   brLn=CreateSolidBrush(LINES_COLOR);
   brBlack=CreateSolidBrush(BLACK);
   brRed=CreateSolidBrush(RED);
   brMonth=CreateSolidBrush(MONTH_COLOR);
   brSelected=CreateSolidBrush(SELECTED_DAY_COLOR);
   //Создадим шрифт
   sysFont=(HFONT)GetStockObject(SYSTEM_FIXED_FONT);

   //Month
   wcscpy_s(month[0],25,L"Декабрь/Грудень");
   wcscpy_s(month[1],25,L"Январь/Сiчень");
   wcscpy_s(month[2],25,L"Февраль/Лютий");
   wcscpy_s(month[3],25,L"Март/Березень");
   wcscpy_s(month[4],25,L"Апрель/Квiтень");
   wcscpy_s(month[5],25,L"Май/Травень");
   wcscpy_s(month[6],25,L"Июнь/Червень");
   wcscpy_s(month[7],25,L"Июль/Липень");
   wcscpy_s(month[8],25,L"Август/Серпень");
   wcscpy_s(month[9],25,L"Сентябрь/Вересень");
   wcscpy_s(month[10],25,L"Октябрь/Жовтень");
   wcscpy_s(month[11],25,L"Ноябрь/Листопад");
   wcscpy_s(month[12],25,L"Декабрь/Грудень");
   wcscpy_s(month[13],25,L"Январь/Сiчень");
   wcscpy_s(month[14],25,L"Февраль/Лютий");

   //Регионы вывода
   SetRects(hWnd);

   //Очистим переменные коотдинат мыши
   xPos=yPos=0;
   msTrack=false; //a restart creates a new window

   //Очистим переменные подсказки
   ZeroMemory(&hint,sizeof(stHINT));
   ZeroMemory(&dtHint,sizeof(stHINT));

   //After a restart the calendar comes back on screen
   bwinState=false;
   if (bRestart) ShowCalendar(hWnd,true);


   return TRUE;
}
//Small square in the corner of a holiday, so it is seen on weekends and today as well
void DrawHolidayMark(HDC hDC,const stDAY& d,bool bSelected)
{
	if (!d.bHoliday) return;
	bool bToday=time.wDay==d.iDay && time.wMonth==d.iMonth;
	RECT rc={d.rcDay.right-S(4),d.rcDay.top,d.rcDay.right,d.rcDay.top+S(4)};
	FillRect(hDC,&rc,bToday && !bSelected ? brCDay : brRed); //light on the dark cell of today
}

bool DrawMonths(HDC hDC)
{
	HGDIOBJ oldBrush, oldFnt;
	COLORREF oldBkCol,oldTextCol;
	
	//Заливаем Фон
	FillRect(hDC,&rcClient,brBg);
	FillRect(hDC,&rcWeekLeft,brW);
	FillRect(hDC,&rcWeekRight,brW);
	FillRect(hDC,&rcMonth,brMonth);
	FillRect(hDC,&rcTime,brBgD);


	//Сохраняем старые значения
	oldBrush=SelectObject(hDC,brCDay);
	oldFnt=SelectObject(hDC,fntMonth);
	oldBkCol=SetBkColor(hDC,MONTH_COLOR);
	oldTextCol=SetTextColor(hDC,TMONTH_COLOR);

	//Разделительные линии
	DrawLns(hDC);
	//Рисуем названия дней недели
	SetBkColor(hDC,W_COLOR);
	SetTextColor(hDC,BLACK);
	RECT wL,wR;
	memcpy(&wL,&rcWeekLeft,sizeof(RECT));
	memcpy(&wR,&rcWeekRight,sizeof(RECT));
	wL.bottom=wL.top+iCell;
	wR.bottom=wR.top+iCell;
	for(int i=0;i<7;i++) {
		if (i==5) SetTextColor(hDC,RED);
		DrawText(hDC,wNames[i],(int)wcslen(wNames[i]),&wL,DT_CENTER | DT_VCENTER | DT_SINGLELINE);
		DrawText(hDC,wNames[i],(int)wcslen(wNames[i]),&wR,DT_CENTER | DT_VCENTER | DT_SINGLELINE);
		wL.top+=iStep;wL.bottom+=iStep;
		wR.top+=iStep;wR.bottom+=iStep;
	}
	
	//Рисуем карту дней
	RECT rcCurDay;
	int iCurDay = pDayMap->iDay;
	int iCurMonth = pDayMap->iMonth;
	int iCurWeekDay = pDayMap->iWeekDay;
	if (iCurMonth%2>0) {
		SetBkColor(hDC,BG_COLOR);
		SetTextColor(hDC,TEXT_COLOR_DARK);
	}
	else {
		SetBkColor(hDC,BG_COLOR_DARK);
		SetTextColor(hDC,TEXT_COLOR_DARK);
	}
	rcCurDay.top=rcDays.top;
	rcCurDay.left=rcDays.left;
	rcCurDay.bottom=rcCurDay.top+iCell;
	rcCurDay.right=rcCurDay.left+iCell;

	for (int j=0;j<Screen.wColumns;j++) {
		iCurWeekDay=0;
		do {
			int tmp=j*7+iCurWeekDay; //индекс обрабатываемого дня в карте
			//Рисуем день
			if (pDayMap[tmp].iMonth%2>0) { //нечетный месяц
				SetBkColor(hDC,BG_COLOR);
				SetTextColor(hDC,TEXT_COLOR_DARK);
				FillRect(hDC,&rcCurDay,brBg);
				pDayMap[tmp].DayBrush=brBg; //Запомним браш
			}
			else { //четный месяц
				SetBkColor(hDC,MONTH_COLOR);
				SetTextColor(hDC,TEXT_COLOR_DARK);
				FillRect(hDC,&rcCurDay,brMonth);
				pDayMap[tmp].DayBrush=brMonth; //Запомним браш
			}
			if ((iCurWeekDay==5) || (iCurWeekDay==6) || pDayMap[tmp].bHoliday) SetTextColor(hDC,RED_DARK);

			if (pDayMap[tmp].iMonth==time.wMonth) {
				SetTextColor(hDC,TEXT_COLOR);
				if ((iCurWeekDay==5) || (iCurWeekDay==6) || pDayMap[tmp].bHoliday) SetTextColor(hDC,RED);
			}
			//Также запомним цвета, использованные для рисования этого дня
			pDayMap[tmp].bkColor=GetBkColor(hDC);
			pDayMap[tmp].textColor=GetTextColor(hDC);

			if ((time.wDay==pDayMap[tmp].iDay) && (time.wMonth==pDayMap[tmp].iMonth)) {
				SetBkColor(hDC,DAYBG_COLOR);
				SetTextColor(hDC,DAY_COLOR);
				FillRect(hDC,&rcCurDay,brCDayBg);
				DrawText(hDC,pDayMap[tmp].strDay,(int)wcslen(pDayMap[tmp].strDay),&rcCurDay,DT_CENTER | DT_VCENTER | DT_SINGLELINE);
			}
			else {
				DrawText(hDC,pDayMap[tmp].strDay,(int)wcslen(pDayMap[tmp].strDay),&rcCurDay,DT_CENTER | DT_VCENTER | DT_SINGLELINE);
			}
			//Запомним рамку соответствующего дня в карте дней
			memcpy(&pDayMap[tmp].rcDay,&rcCurDay,sizeof(RECT)); 
			DrawHolidayMark(hDC,pDayMap[tmp],false);
			//Перейдем к следующему дню в столбце
			rcCurDay.top+=iStep;
			rcCurDay.bottom=rcCurDay.top+iCell;

			//Следующий день недели
			iCurWeekDay++;
		} while (iCurWeekDay<7);
		//Следующий столбец
		rcCurDay.top=rcDays.top;
		rcCurDay.left+=iStep;
		rcCurDay.bottom=rcCurDay.top+iCell;
		rcCurDay.right=rcCurDay.left+iCell;
	}
	
	//Рисуем названия месяцев
	int i=time.wMonth-Screen.wMonth/2;
	if (i<1) i+=12;
	rcMonth.bottom=iCell;
	FillRect(hDC,&rcMonth,brMonth);
	rcMonth.bottom=2*iCell;
	rcMonth.top=iCell;
	FillRect(hDC,&rcMonth,brBg);
	rcMonth.top=0;
	for (WORD j=0;j<Screen.wMonth;j++) {
		if ((i%2)>0) { //нечетный месяц
			FillRect(hDC,pRcMonth+j,brBg);
			SetBkColor(hDC,BG_COLOR);
			SetTextColor(hDC,TMONTH_COLOR);
			DrawText(hDC,month[i],(int)wcslen(month[i]),pRcMonth+j,DT_CENTER | DT_VCENTER | DT_SINGLELINE);
		}
		else { //четный
			FillRect(hDC,pRcMonth+j,brMonth);
			SetBkColor(hDC,MONTH_COLOR);
			SetTextColor(hDC,TMONTH_COLOR);
			DrawText(hDC,month[i],(int)wcslen(month[i]),pRcMonth+j,DT_CENTER | DT_VCENTER | DT_SINGLELINE);
		}
		i++;
		if (i>12) i%=12;
	}

	//Востанавливаем старые значения
	SelectObject(hDC,oldBrush);
	SelectObject(hDC,oldFnt);
	SetBkColor(hDC,oldBkCol);
	SetTextColor(hDC,oldTextCol);

	//All is Ok!
	return true;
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
	int wmId, wmEvent,i;
	PAINTSTRUCT ps;
	HDC hdc;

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
		xPos = (short)LOWORD(lParam);
		yPos = (short)HIWORD(lParam);

		if ((xPos>rcExit.left) && (xPos<rcExit.right))
			if ((yPos>rcExit.top) && (yPos<rcExit.bottom))  {
				KillTimer(hWnd,TM_CLOCK);
				KillTimer(hWnd,TM_REDRAW);
				CleanUp(hWnd);
				PostQuitMessage(0);
				bQuit=true;
		}
		if ((xPos>rcMini.left) && (xPos<rcMini.right))
			if ((yPos>rcMini.top) && (yPos<rcMini.bottom))  {
				ShowCalendar(hWnd,false);
		}
		break;
	case WM_MOUSEMOVE:
		xPos = (short)LOWORD(lParam);
		yPos = (short)HIWORD(lParam);
		COLORREF oldText, oldBk;
		HGDIOBJ oldFont;
		POINT ptMouse;

		ptMouse.x = xPos;
		ptMouse.y = yPos;

		hdc=GetDC(hWnd);
		oldText=SetTextColor(hdc,DAYBG_COLOR);
		oldBk=SetBkColor(hdc,BG_COLOR);
		oldFont=SelectObject(hdc,fntMonth);
		//Ask for WM_MOUSELEAVE, whatever size the window is
		if (!msTrack) {
			TRACKMOUSEEVENT tme;
			ZeroMemory(&tme,sizeof(tme));
			tme.cbSize=sizeof(tme);
			tme.dwFlags=TME_LEAVE;
			tme.hwndTrack=hWnd;
			msTrack=(TrackMouseEvent(&tme)!=FALSE);
		}
		if ((xPos>rcExit.left) && (xPos<rcExit.right))
			if ((yPos>rcExit.top) && (yPos<rcExit.bottom))  {
				wchar_t str[2]=L"X";
				DrawText(hdc,str,1,&rcExit,DT_CENTER | DT_VCENTER | DT_SINGLELINE);
			}
			else FillRect(hdc,&rcExit,brBg);
		else FillRect(hdc,&rcExit,brBg);

		if ((xPos>rcMini.left) && (xPos<rcMini.right))
			if ((yPos>rcMini.top) && (yPos<rcMini.bottom))  {
				wchar_t str[2]=L"C";
				DrawText(hdc,str,1,&rcMini,DT_CENTER | DT_VCENTER | DT_SINGLELINE);
			}
			else FillRect(hdc,&rcMini,brBg);
		else FillRect(hdc,&rcMini,brBg);

		SetTextColor(hdc,oldText);
		SetBkColor(hdc,oldBk);
		SelectObject(hdc,oldFont);

		//Проверка на прохождение мышки по карте дней
		DayMapMouseCheck();

		//Обрабатываем подсказки
		hint.bShow=GetMonthText(ptMouse,strMonth,2048);

		ReleaseDC(hWnd,hdc);

		break;
	case WM_MOUSELEAVE:
		msTrack=false;
		xPos=yPos=-1;
		hint.bShow=false;
		DayMapMouseCheck(); //clears the selected day and its tooltip
		InvalidateRect(hWnd,&rcExit,FALSE);
		InvalidateRect(hWnd,&rcMini,FALSE);
		break;
	case WM_KEYUP:
		i=(int)(lParam>>16)&0x000000ff;
		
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
	case WM_CHAR:
//		i=(int)(lParam>>16)&0x000000ff;
		break;
	case WM_HOTKEY:
		switch (wParam) {
			case HK_MINIMIZE:
				ShowCalendar(hWnd,!bwinState);
				break;
			case HK_RESTART:
				KillTimer(hWnd,TM_CLOCK);
				KillTimer(hWnd,TM_REDRAW);
				bRestart=true;
				break;
			case HK_QUIT:
				KillTimer(hWnd,TM_CLOCK);
				KillTimer(hWnd,TM_REDRAW);
				CleanUp(hWnd);
				PostQuitMessage(0);
				bQuit=true;
				break;
		}
		break;
	case WM_COMMAND:
		wmId    = LOWORD(wParam); 
		wmEvent = HIWORD(wParam); 
		// Parse the menu selections:
		switch (wmId)
		{
		case IDM_CCMINIMIZE:
			break;
		case IDM_ABOUT:
			DialogBox(hInst, (LPCTSTR)IDD_ABOUTBOX, hWnd, (DLGPROC)About);
			break;
		case IDM_EXIT:
			KillTimer(hWnd,TM_CLOCK);
			KillTimer(hWnd,TM_REDRAW);
			CleanUp(hWnd);
			DestroyWindow(hWnd);
			break;
		default:
			return DefWindowProc(hWnd, message, wParam, lParam);
		}
		break;
	case WM_PAINT:
		hdc = BeginPaint(hWnd, &ps);
		//Собственно календарь
		DrawMonths(hdc);
		
		EndPaint(hWnd, &ps);
		bRepainted=true;
		break;
	case WM_TIMER:
		//Обработка таймера
		switch (wParam) {
			case TM_CLOCK:
				if (bwinState) {
					GetLocalTime(&time);
					//A new day: rebuild the calendar around it
					if (time.wDay!=Day.iDay || time.wMonth!=Day.iMonth || time.wYear!=wLayoutYear)
						RefreshLayout(hWnd);
					hdc=GetDC(hWnd);
					wchar_t strTime[10];
					wchar_t strHour[3], strMin[3], strSec[3];
					int l;
					_itow_s(time.wHour,strHour,3,10);
					_itow_s(time.wMinute,strMin,3,10);
					_itow_s(time.wSecond,strSec,3,10);

					if ((int)wcslen(strMin)==1) {
						strMin[1]=strMin[0];
						strMin[0]='0';
						strMin[2]=0;
					}
					if ((int)wcslen(strSec)==1) {
						strSec[1]=strSec[0];
						strSec[0]='0';
						strSec[2]=0;
					}
					wcscpy_s(strTime,10,strHour);
					l=(int)wcslen(strTime);
					strTime[l++]=':';strTime[l]=0;
					wcscpy_s(strTime+l,10-l,strMin);
					l=(int)wcslen(strTime);
					strTime[l++]=':';strTime[l]=0;
					wcscpy_s(strTime+l,10-l,strSec);

					wchar_t str[128];
					wchar_t strDate[30];
					_itow_s(time.wDay,strDate,30,10);
					wcscpy_s(strDate+wcslen(strDate),30-wcslen(strDate),sMonth[time.wMonth-1]);
					_itow_s(time.wYear,strDate+wcslen(strDate),30-wcslen(strDate),10);
					wcscpy_s(strDate+wcslen(strDate),30-wcslen(strDate),L" года,");
					wcscpy_s(str,30,strDate);
					wcscpy_s(str+wcslen(str),128-wcslen(str),wNamesBig[weekDay[time.wDayOfWeek]]);
					int u=(int)wcslen(str);
					str[u]=',';
					str[u+1]=' ';
					str[u+2]=0;
					wcscat_s(str,128,strTime);
					SelectObject(hdc,fntTime);
					SetBkColor(hdc,W_COLOR);
					SetTextColor(hdc,BLACK);
					FillRect(hdc,&rcTime,brW);
					DrawText(hdc,str,(int)wcslen(str),&rcTime,DT_CENTER | DT_VCENTER | DT_SINGLELINE);

						//Нарисуем цифру которая соответствует количеству месяцев
					_itow_s(Screen.wMonth,str,128,10);
					SetBkColor(hdc,BG_COLOR);
					SetTextColor(hdc,BLACK);
					SelectObject(hdc,fntMonth);
					RECT rcMonthNum;
					rcMonthNum.top=iCell;
					rcMonthNum.bottom=2*iCell;
					rcMonthNum.left=Screen.wSizeX-iCell;
					rcMonthNum.right=Screen.wSizeX;
					DrawText(hdc,str,(int)wcslen(str),&rcMonthNum,DT_CENTER | DT_VCENTER | DT_SINGLELINE);

					//Отладочная информация
/*
					_itow_s(dtHint.iDelay,str,128,10);
					DrawText(hdc,str,(int)wcslen(str),&rcTime,DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
*/
					ReleaseDC(hWnd,hdc);
				}
				break;
			case TM_REDRAW:
				hdc=GetDC(hWnd);
				//Обновляем дни по флагам в карте дней
				DayMapUpdate(hdc);
				
				//Подсказки о праздниках, а также другие...
				DrawHint(hdc,xPos+S(15),yPos+S(10),BG_COLOR,BLACK,strMonth);
				DrawHintHolyday(hdc,BG_COLOR,RED,strHoliday);

				//Считаем время
				if (hint.bShow && hint.iDelay<=config.HintHideTime) 
					hint.iDelay+=config.RedrawTimer;
				if (dtHint.bShow && dtHint.iDelay<=config.HintHideTime) 
					dtHint.iDelay+=config.RedrawTimer;

				ReleaseDC(hWnd,hdc);
				break;
		}
		break;
	case WM_DESTROY:
		if (!bRestart) {
			CleanUp(hWnd);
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

//Set the length of the February that can be on screen. At most four months
//either side of today are used, so from August on it is next year's.
void SetFebruary(int year,int month)
{
	if (month>=8) year++;
	bool bLeap=(year%4==0 && year%100!=0) || year%400==0;
	colMonth[2]=colMonth[14]=bLeap ? 29 : 28;
}

//Build the day map around the current date
void CalculateLayout()
{
	Day.iDay=time.wDay;
	Day.iMonth=time.wMonth;
	Day.iWeekDay=time.wDayOfWeek;
	wLayoutYear=time.wYear;
	SetFebruary(time.wYear,time.wMonth);
	CalculateMonth(Screen.wMonth);
	for (int i=0;i<Screen.wColumns*7;i++)
		pDayMap[i].bHoliday=GetHolidayText(pDayMap[i].iDay,pDayMap[i].iMonth,strHoliday,1024);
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
		SetTimer(hWnd,TM_CLOCK,300,NULL);
		SetTimer(hWnd,TM_REDRAW,config.RedrawTimer,NULL);
	}
	else {
		ShowWindow(hWnd, SW_HIDE);
		KillTimer(hWnd,TM_CLOCK);
		KillTimer(hWnd,TM_REDRAW);
	}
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
	RegOpenKeyEx(HKEY_CURRENT_USER,L"Software\\TrayCalendar",0,KEY_QUERY_VALUE | KEY_SET_VALUE,&hkRegKey);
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
	h->iDay=_wtoi(part[0]);
	h->iMonth=_wtoi(part[1]);
	if (h->iDay<1 || h->iDay>31 || h->iMonth<1 || h->iMonth>12) return false;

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

//Text of all the holidays on this day. False if there are none.
bool GetHolidayText(int day,int month,wchar_t* out,size_t size)
{
	out[0]=0;
	for (int i=0;i<iHolidays;i++) {
		if (holidays[i].iDay!=day || holidays[i].iMonth!=month) continue;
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
	int month=Day.iMonth-Screen.wMonth/2;
	if (month<1) month+=12;
	for (int k=0;k<Screen.wMonth;k++,month=month%12+1) {
		if (!PtInRect(&pRcMonth[k],pt)) continue;
		for (int day=1;day<=31;day++)
			for (int i=0;i<iHolidays;i++) {
				if (holidays[i].iDay!=day || holidays[i].iMonth!=month) continue;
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
	iSelectedDay=-1;
	hint.bShow=dtHint.bShow=false;
	SetWindowPos(hWnd,HWND_TOPMOST,
		pDt.right-Screen.wSizeX-Screen.wBorderX, pDt.bottom-Screen.wSizeY-Screen.wBorderY,
		Screen.wSizeX, Screen.wSizeY, SWP_NOACTIVATE);
	SetRects(hWnd);
	InvalidateRect(hWnd,NULL,FALSE);
}

void CalculateMonth(WORD num)
{
	int ii,jj,kk;
	int mm[12]; //Массив с количеством дней в месяцах на текущей карте дней :-)

	kk=(int)num/2; //Количество месяцев в каждую сторону (влево и вправо)
	ii=(Day.iMonth-kk)-1;
	if (ii<1) ii+=12;
	iStartMonth=ii; //Первый месяц на карте дней
	for(jj=0;jj<=(num+1);jj++) {
		mm[jj]=colMonth[ii++];
		if (ii>12) ii-=12;
	}
	//Текущий месяц из общего количества - прошлый от текущего
	kk=(int)(num/2); //3 -> 1; 5 -> 2; 7 -> 3;

//Вычислим количество недель/столбцов
	//Перемещаемся в начало карты
	ii=Day.iDay-weekDay[Day.iWeekDay]; //День который был в начале недели
	do {
		do ii-=7; while (ii>1); //Вычитаем пока число больше 1, т.е. перемещаемся в начало месяца
		ii=mm[kk--]+ii;
	} while (kk>=0);

	//Сохраним значение начала первого месяца на карте. Позже будем заполнять карту дней.
	iStartDay=ii;
	jj=1;
	//В начале. Тек. месяц 0-й из num. Считаем столбцы.
	kk=0;
	do {
		ii+=7;
		if (ii>mm[kk]) ii-=mm[kk++];
		if (kk>num) break; //Если мы добрались до последнего месяца, выход
		else jj++;
	} while (jj<64); //Это фальшивка, чтобы из цыкла не выскакивало

	Screen.wColumns=jj; //Запоминаем количество столбцов
	Screen.wSizeX=2*iCell+(jj*iStep-iGap);

//Заполняем карту дней в соответствии с количеством посчитанных столбцов
	//Создаем карту дней
	ZeroMemory(pDayMap,sizeof(pDayMap));
	//Стартовый день.
	ii=iStartDay;
	int curMonth=iStartMonth;
	for (jj=0;jj<Screen.wColumns;jj++) {
		kk=0;
		do {
			if (ii>colMonth[curMonth]) {
				ii-=colMonth[curMonth++];
				if (curMonth>12) curMonth-=12;
			}
			if (ii>0) {
				pDayMap[jj*7+kk].iDay=ii;
				_itow_s(ii,pDayMap[jj*7+kk].strDay,3,10);
				pDayMap[jj*7+kk].iMonth=curMonth;
				pDayMap[jj*7+kk].bHoliday=false;
				pDayMap[jj*7+kk].iWeekDay=kk+1;
			}
			else {
				pDayMap[jj*7+kk].iDay=0;
			}
			kk++;ii++;
		} while (kk<7);
	}
	//Теперь по количеству столбцов и карте дней вычислим где надо рисовать названия месяцев
	ZeroMemory(pRcMonth,sizeof(RECT)*12);
	kk=(WORD)Day.iMonth-(WORD)Screen.wMonth/2;
	if (kk<1) kk+=12;
	for (ii=0;ii<Screen.wMonth;ii++) {
		if (kk%2>0) {
			pRcMonth[ii].top=0;
			pRcMonth[ii].bottom=iCell;
		}
		else {
			pRcMonth[ii].top=iCell;
			pRcMonth[ii].bottom=2*iCell;
		}
		kk++;
		if (kk>12) kk-=12;
	}
	kk=0;
	for (ii=0;ii<(Screen.wColumns*7);ii++) {
		int tmp = (int)(ii/7)*iStep; //Координата текущего столбца
		if ((pDayMap[ii].iDay==1) && (((ii/7)>0) && ((ii/7)<Screen.wColumns))) {
			if ((ii%7)>0) pRcMonth[kk++].right=iCell+tmp+iCell;
			else pRcMonth[kk++].right=iCell+tmp;
			pRcMonth[kk].left=iCell+tmp;
		}
		if (ii==0) pRcMonth[kk].left=iCell;
		if (ii==Screen.wColumns*7-1) pRcMonth[kk].right=iCell+tmp+iCell;
	}

}

//Обработка значений в реестре, создание, обновление и т.д.
bool RegistryTrack()
{
	long err_code;
	unsigned long lRegSubKeyType,lRegSubKeyLenght,dwDisp;
	DWORD dwData=0;
	wchar_t strRegSubKeyName[] = {(L"MonthNumberToDisplay")};
	wchar_t strRegKeyName[] = {(L"Software\\TrayCalendar\\")};
	HKEY hkRegKey;

	//Сначала проверяем есть ли такой ключ в реестре,
	//потом если нету - создаем со значением по умолчанию,
	//если есть читаем значение и заносим в переменную программы

	//Проверяем
	if (RegOpenKeyEx(HKEY_CURRENT_USER, strRegKeyName, 0, KEY_QUERY_VALUE | KEY_READ, &hkRegKey)) {
		//Ключика в реестре нету
		//Готовим данные для реестра
		Screen.wMonth=MONTHS_MIN; //Всего 3 месяца на экране по умолчанию
		dwData = Screen.wMonth;
		//Создаем, записываем значение и выходим из функции
		err_code=RegCreateKeyEx(
			HKEY_CURRENT_USER,
			strRegKeyName,
			0,
			0,
			REG_OPTION_NON_VOLATILE,
			KEY_ALL_ACCESS | KEY_WRITE,
			NULL,
			&hkRegKey,
			&dwDisp
		);
		
		if (err_code) {
			char* message = GetErrorText(err_code);
			return false;
		}
		
		err_code=RegSetValueEx(
			hkRegKey,
			strRegSubKeyName,
			0,
			REG_DWORD,
			(const BYTE *)&dwData,
			sizeof(dwData)
		);
		
		RegCloseKey(hkRegKey);
		if (err_code) {
			return false;
		}
		else 
			return true;
	}
	else {
		//Есть, читаем и заносим
		lRegSubKeyLenght=sizeof(dwData);
		err_code=RegQueryValueEx(hkRegKey,strRegSubKeyName,0,&lRegSubKeyType,(LPBYTE)&dwData,&lRegSubKeyLenght);
		RegCloseKey(hkRegKey);
		//Missing, wrong type or out of range: use the default
		if (err_code || lRegSubKeyType!=REG_DWORD || dwData<MONTHS_MIN || dwData>MONTHS_MAX)
			dwData=MONTHS_MIN;
		Screen.wMonth=(WORD)dwData;
	}

	return true;

}

//Сохраняем значение в реестр
bool RegistryUpdate()
{
	long err_code;
	DWORD dwData=0;
	wchar_t strRegSubKeyName[] = {(L"MonthNumberToDisplay")};
	wchar_t strRegKeyName[] = {(L"Software\\TrayCalendar\\")};
	HKEY hkRegKey;

	//Сначала проверяем есть ли такой ключ в реестре,
	//потом если нету - выходим с ошибкой,
	//если есть заносим туда последнее значение

	//Проверяем
	err_code = RegOpenKeyEx(HKEY_CURRENT_USER, strRegKeyName, 0, KEY_QUERY_VALUE | KEY_WRITE, &hkRegKey);
	if (err_code) {
		char* message = GetErrorText(err_code);
		return false;
	}
	else {
		//Есть, заносим
		//Готовим данные для реестра
		dwData = Screen.wMonth;
		err_code=RegSetValueEx(hkRegKey,strRegSubKeyName,0,REG_DWORD,(const BYTE *)&dwData,sizeof(dwData));
		RegCloseKey(hkRegKey);
	}

	return true;
}

//Выводит в окне программы строку с текстом
void DrawHint(HDC hDC,WORD xPos,WORD yPos,COLORREF bgColor, COLORREF textColor,const wchar_t* text)
{
	int Border=S(3);
	HBRUSH bgBrush,frBrush;
	COLORREF oldBgColor,oldTxColor;

	if (hint.bShow) {
		//Координаты не изменились, ничего рисовать не надо
		if (xPos!=hint.xPos || yPos!=hint.yPos) {
			//Мышка двинулась, очищаем старое и пока не остановиться ничего рисовать не будем
			if (!hint.bInvalidated) InvalidateRect(hWnd, &hint.rcHint, FALSE);
			hint.xPos=xPos;
			hint.yPos=yPos;
			hint.bInvalidated=true;
			hint.iDelay=0;
			return;
		}
		else {
			//Если прошла секунда с момента остановки мыши - можно рисовать
			if (hint.iDelay<config.HintDelayTime || hint.iDelay>config.HintHideTime) {
				if (!hint.bInvalidated) InvalidateRect(hWnd, &hint.rcHint, FALSE);
				hint.bInvalidated=true;
				return;
			}

			//Координаты старые и новые равны - мышка не двигается, рисуем
			bgBrush=CreateSolidBrush(bgColor);
			frBrush=CreateSolidBrush(textColor);

			//Длинна строки символов
			HGDIOBJ oldFont=SelectObject(hDC,fntMonth);
			const UINT format=DT_LEFT | DT_WORDBREAK | DT_NOPREFIX;
			RECT rcText={0,0,rcDays.right-rcDays.left-4*Border,0};
			DrawText(hDC,text,-1,&rcText,format | DT_CALCRECT);

			//Регион вывода подсказки
			SetRect(&hint.rcHint,xPos,yPos,xPos+rcText.right+4*Border,yPos+rcText.bottom+2*Border);
			//Keep it inside the window
			if (hint.rcHint.right>rcDays.right) OffsetRect(&hint.rcHint,rcDays.right-hint.rcHint.right,0);
			if (hint.rcHint.bottom>rcDays.bottom) hint.rcHint.bottom=rcDays.bottom;

			//Запоминаем старое
			oldBgColor=SetBkColor(hDC,bgColor);
			oldTxColor=SetTextColor(hDC,textColor);
			
			//Рисуем подсказку
			FillRect(hDC,&hint.rcHint,bgBrush);
			rcText=hint.rcHint;
			InflateRect(&rcText,-2*Border,-Border);
			DrawText(hDC,text,-1,&rcText,format);
			FrameRect(hDC,&hint.rcHint,frBrush);
			
			//Сохраним координату подсказки, чтобы потом можно было узнать двигалась она или нет
			hint.bInvalidated=false;
			hint.xPos=xPos;
			hint.yPos=yPos;

			//Восстанавливаем старое
			SetBkColor(hDC,oldBgColor);
			SetTextColor(hDC,oldTxColor);
			SelectObject(hDC,oldFont);
			DeleteObject(bgBrush);
			DeleteObject(frBrush);
		}
	}
	else if (!hint.bInvalidated) {
		//Erase the tooltip once after it is switched off
		InvalidateRect(hWnd, &hint.rcHint, FALSE);
		hint.bInvalidated=true;
		hint.iDelay=0;
	}

	return;
}

//Выводит подсказку о празднике в клиентское окно
void DrawHintHolyday(HDC hDC,COLORREF bgColor, COLORREF textColor,const wchar_t* text)
{
	int Border=S(3);
	HBRUSH bgBrush,frBrush;
	COLORREF oldBgColor,oldTxColor;
	
	if (dtHint.bShow) {
		//Координаты не изменились, ничего рисовать не надо
		if (xPos!=dtHint.xPos || yPos!=dtHint.yPos) {
			//Мышка двинулась, очищаем старое и пока не остановиться ничего рисовать не будем
			if (!dtHint.bInvalidated) InvalidateRect(hWnd, &dtHint.rcHint, FALSE);
			dtHint.xPos=xPos;
			dtHint.yPos=yPos;
			dtHint.bInvalidated=true;
			dtHint.iDelay=0;
			return;
		}
		else {
			//Если прошла секунда с момента остановки мыши - можно рисовать
			if (dtHint.iDelay<config.HintDelayTime || dtHint.iDelay>config.HintHideTime) {
				if (!dtHint.bInvalidated) InvalidateRect(hWnd, &dtHint.rcHint, FALSE);
				dtHint.bInvalidated=true;
				return;
			}

			//Координаты старые и новые равны - мышка не двигается, рисуем
			bgBrush=CreateSolidBrush(bgColor);
			frBrush=CreateSolidBrush(textColor);

			//Длинна строки символов
			HGDIOBJ oldFont=SelectObject(hDC,fntMonth);
			//Long text goes on several lines
			const UINT format=DT_CENTER | DT_WORDBREAK | DT_NOPREFIX;
			RECT rcText={0,0,rcDays.right-rcDays.left-4*Border,0};
			DrawText(hDC,text,-1,&rcText,format | DT_CALCRECT);
			int iHeight=rcText.bottom+2*Border;
			if (iHeight>rcDays.bottom-rcDays.top) iHeight=rcDays.bottom-rcDays.top;

			//Регион вывода подсказки
			//Если текущий день понедельник-среда, то подсказка внизу
			//четверг-воскресенье - вверху
			dtHint.rcHint.right=rcDays.right;
			dtHint.rcHint.left=rcDays.left;
			
			if (iSelectedDay%7>2) {
				dtHint.rcHint.top=rcDays.top;
				dtHint.rcHint.bottom=dtHint.rcHint.top+iHeight;
			}
			else {
				dtHint.rcHint.bottom=rcDays.bottom;
				dtHint.rcHint.top=dtHint.rcHint.bottom-iHeight;
			}

			//Запоминаем старое
			oldBgColor=SetBkColor(hDC,bgColor);
			oldTxColor=SetTextColor(hDC,textColor);
			
			//Рисуем подсказку
			FillRect(hDC,&dtHint.rcHint,bgBrush);
			rcText=dtHint.rcHint;
			InflateRect(&rcText,-2*Border,-Border);
			DrawText(hDC,text,-1,&rcText,format);
			FrameRect(hDC,&dtHint.rcHint,frBrush);
			
			//Сохраним координату подсказки, чтобы потом можно было узнать двигалась она или нет
			dtHint.bInvalidated=false;
			dtHint.xPos=xPos;
			dtHint.yPos=yPos;

			//Восстанавливаем старое
			SetBkColor(hDC,oldBgColor);
			SetTextColor(hDC,oldTxColor);
			SelectObject(hDC,oldFont);
			DeleteObject(bgBrush);
			DeleteObject(frBrush);
		}
	}
	else if (!dtHint.bInvalidated) {
		//Erase the tooltip once after it is switched off
		InvalidateRect(hWnd, &dtHint.rcHint, FALSE);
		dtHint.bInvalidated=true;
		dtHint.iDelay=0;
	}

	return;
}


//Обновляет карту дней на экране
void DayMapUpdate(HDC hDC)
{
	
	HGDIOBJ oldFnt = SelectObject(hDC,fntMonth);
	//Рисуем карту дней
	int iCurDay = pDayMap->iDay;
	int iCurMonth = pDayMap->iMonth;
	int iCurWeekDay = pDayMap->iWeekDay;
	if (iCurMonth%2>0) {
		SetBkColor(hDC,BG_COLOR);
		SetTextColor(hDC,TEXT_COLOR_DARK);
	}
	else {
		SetBkColor(hDC,BG_COLOR_DARK);
		SetTextColor(hDC,TEXT_COLOR_DARK);
	}

	for (int j=0;j<Screen.wColumns;j++) {
		iCurWeekDay=0;
		do {
			int tmp=j*7+iCurWeekDay; //индекс обрабатываемого дня в карте
			
			if (!pDayMap[tmp].bUpdate) {
				iCurWeekDay++;
				continue;
			}
			else pDayMap[tmp].bUpdate=false;

			if (pDayMap[tmp].bSelected) {

				if ((time.wDay==pDayMap[tmp].iDay) && (time.wMonth==pDayMap[tmp].iMonth)) {
					SetBkColor(hDC,DAY_COLOR);
					SetTextColor(hDC,DAYBG_COLOR);
					FillRect(hDC,&pDayMap[tmp].rcDay,brCDay);
					DrawText(hDC,pDayMap[tmp].strDay,(int)wcslen(pDayMap[tmp].strDay),&pDayMap[tmp].rcDay,DT_CENTER | DT_VCENTER | DT_SINGLELINE);
				}
				else {
					SetBkColor(hDC,SELECTED_DAY_COLOR);
					SetTextColor(hDC,BG_COLOR);
					FillRect(hDC,&pDayMap[tmp].rcDay,brSelected);
					DrawText(hDC,pDayMap[tmp].strDay,(int)wcslen(pDayMap[tmp].strDay),&pDayMap[tmp].rcDay,DT_CENTER | DT_VCENTER | DT_SINGLELINE);
				}
			}
			else {
				FillRect(hDC,&pDayMap[tmp].rcDay,pDayMap[tmp].DayBrush);

				if ((time.wDay==pDayMap[tmp].iDay) && (time.wMonth==pDayMap[tmp].iMonth)) {
					SetBkColor(hDC,DAYBG_COLOR);
					SetTextColor(hDC,DAY_COLOR);
					FillRect(hDC,&pDayMap[tmp].rcDay,brCDayBg);
					DrawText(hDC,pDayMap[tmp].strDay,(int)wcslen(pDayMap[tmp].strDay),&pDayMap[tmp].rcDay,DT_CENTER | DT_VCENTER | DT_SINGLELINE);
				}
				else {
					SetBkColor(hDC,pDayMap[tmp].bkColor);
					SetTextColor(hDC,pDayMap[tmp].textColor);
					FillRect(hDC,&pDayMap[tmp].rcDay,pDayMap[tmp].DayBrush);
					DrawText(hDC,pDayMap[tmp].strDay,(int)wcslen(pDayMap[tmp].strDay),&pDayMap[tmp].rcDay,DT_CENTER | DT_VCENTER | DT_SINGLELINE);
				}
			}
			DrawHolidayMark(hDC,pDayMap[tmp],pDayMap[tmp].bSelected);
			//Следующий день недели
			iCurWeekDay++;
		} while (iCurWeekDay<7);
	}

	SelectObject(hDC,oldFnt);
	return;
}

//Проверка координат мышки и обновление карты соответствующим образом
void DayMapMouseCheck()
{
	POINT ptMouse = {xPos,yPos};
	//Мышь покинула пределы дня или нет?
	if (iSelectedDay!=-1 && !PtInRect(&pDayMap[iSelectedDay].rcDay,ptMouse)) {
		pDayMap[iSelectedDay].bSelected=false;
		pDayMap[iSelectedDay].bUpdate=true;
		iSelectedDay=-1;
		dtHint.bShow=false;
	}

	for(int j=0;j<Screen.wColumns*7;j++) {
		if (PtInRect(&pDayMap[j].rcDay,ptMouse)) {
			//Отмечаем новое положение мышки
			if (!pDayMap[j].bSelected) {
				pDayMap[j].bUpdate=true;
				pDayMap[j].bSelected=true;
				iSelectedDay=j;

				//Подсказка о празднике
				dtHint.bShow=GetHolidayText(pDayMap[j].iDay,pDayMap[j].iMonth,strHoliday,1024);
			}
		}
	}
	return;
}
