#pragma once
#define NOMINMAX
#include "common.h"

extern int currentTabHotkey;
extern int currentF4Hotkey;
extern bool waitingForTabHotkey;
extern bool waitingForF4Hotkey;

std::wstring GetKeyName(int vkCode);
void RegisterHotkeys(HWND hWnd);

LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);

void CopyStrongholdResultsToClipboard();