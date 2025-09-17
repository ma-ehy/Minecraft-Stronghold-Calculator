#pragma once
#define NOMINMAX
#include "common.h"

std::unique_ptr<Bitmap> BitmapFromHWND(HWND hwnd);

int GetShownCoordinates(HWND hwnd, Vec3* coordinates);

double angleBetween(double x1, double y1, double x2, double y2); 
