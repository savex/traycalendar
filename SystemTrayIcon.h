#include <shellapi.h>
#pragma once

class SystemTrayIcon
{
BOOL fIsPlaced;
NOTIFYICONDATA nid;
void SetTip (LPCTSTR lpszTip);

public:

SystemTrayIcon (): fIsPlaced (FALSE) {}
~SystemTrayIcon ()
{
	if (fIsPlaced) FDelete ();
}

BOOL FAdd (HWND hwnd, UINT uID, HICON hicon, LPCTSTR lpszTip, UINT msg);
BOOL FChangeIcon (HICON hicon);
BOOL FChangeTip (LPCTSTR lpszTip);
BOOL FDelete ();
BOOL FRestore ();

};
