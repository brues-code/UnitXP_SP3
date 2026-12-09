#pragma once

#include <cstdint>

#include "Vanilla1121_functions.h"

typedef bool(__fastcall* CWORLD__INTERSECT)(const C3Vector* p1, const C3Vector* p2, int ignored, C3Vector* intersectPoint, float* distance, uint32_t queryFlags);
// TraceWorldSegment 0x672170, which UnitXP hooks to keep the camera off walls
extern const CWORLD__INTERSECT p_CWorld_Intersect;
