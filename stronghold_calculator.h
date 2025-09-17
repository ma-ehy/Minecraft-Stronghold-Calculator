#pragma once
#define NOMINMAX
#include "common.h"

void generateStrongholdCells();

void calculateStrongholdLocationWithDistance(double playerX, double playerZ, double eyeAngle, double targetDistance = -1);