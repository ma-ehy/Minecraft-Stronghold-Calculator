#pragma once
#define NOMINMAX
#include "common.h"

extern int currentTabHotkey;
extern int currentF4Hotkey;
extern bool waitingForTabHotkey;
extern bool waitingForF4Hotkey;

std::wstring GetKeyName(int vkCode);
void RegisterHotkeys(HWND hWnd);

extern WCHAR szOverlayClass[];

extern HWND hOverlayWnd;
extern bool overlayVisible;

ATOM MyRegisterOverlayClass(HINSTANCE hInstance);
BOOL InitOverlay(HINSTANCE hInstance);
LRESULT CALLBACK OverlayProc(HWND, UINT, WPARAM, LPARAM);

void UpdateOverlay();
void ShowOverlay();
void HideOverlay();