#include "StdAfx.h"
#include "SystemTrayIcon.h"

void SystemTrayIcon::SetTip (LPCTSTR lpszTip)
{
if (lpszTip)
	lstrcpyn (nid.szTip, lpszTip, ARRAYSIZE (nid.szTip));
else
	nid.szTip[0] = TEXT('\0');
}

BOOL SystemTrayIcon::FAdd (HWND hwnd, UINT uID, HICON hicon, LPCTSTR lpszTip, UINT msg)
{
if (fIsPlaced) return FALSE;

if (msg) {
	ZeroMemory (&nid, sizeof (nid));
	nid.cbSize = sizeof (NOTIFYICONDATA);
	nid.hWnd = hwnd;
	nid.uID = uID;
	nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
	nid.uCallbackMessage = msg;
	nid.hIcon = hicon;
	SetTip (lpszTip);

	fIsPlaced = Shell_NotifyIcon (NIM_ADD, &nid);
}
else
	fIsPlaced = FALSE;
return fIsPlaced;
}

BOOL SystemTrayIcon::FChangeIcon (HICON icon)
{
if (!fIsPlaced) return FALSE;

HICON oldIcon = nid.hIcon;

nid.hIcon = icon;
nid.uFlags = NIF_ICON;

BOOL res = Shell_NotifyIcon(NIM_MODIFY, &nid);

if (!res)
nid.hIcon = oldIcon;

return res;
}

BOOL SystemTrayIcon::FChangeTip (LPCTSTR lpszTip)
{
if (!fIsPlaced)
return FALSE;

TCHAR oldTip[ARRAYSIZE (nid.szTip)];
if (nid.szTip)
lstrcpyn (oldTip, nid.szTip, ARRAYSIZE (nid.szTip));
else
oldTip[0] = TEXT('\0');

SetTip (lpszTip);
nid.uFlags = NIF_TIP;

BOOL res = Shell_NotifyIcon(NIM_MODIFY, &nid);

if (!res)
SetTip (oldTip);

return res;
}

BOOL SystemTrayIcon::FDelete ()
{
if (!fIsPlaced)
return FALSE;
fIsPlaced =!Shell_NotifyIcon(NIM_DELETE, &nid);

return fIsPlaced;
}

//Put the icon back after Explorer has restarted and lost it
BOOL SystemTrayIcon::FRestore ()
{
if (!fIsPlaced)
return FALSE;

nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
return Shell_NotifyIcon(NIM_ADD, &nid);
}
