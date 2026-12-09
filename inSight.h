#pragma once

#include <string>
#include <cstdint>

#include "Vanilla1121_functions.h"

// Whether two units see each other: 1 in sight, 0 not, -1 when either is not a unit or a player
int unitInSight(uint32_t unit0, uint32_t unit1);
// The same between the units two unit tokens or hex GUIDs name; "camera" as the first asks the camera
int UnitXP_inSight(const std::string unit0, const std::string unit1);

// Whether the camera sees a unit: 1 in sight, 0 not, -1 when it is not a unit or a player
int camera_inSight(uint32_t unit);

// Return true if position is in camera viewing frustum without checking line of sight. When checkCone is 2.0f, the cone is same as game FoV
bool inViewingFrustum(const C3Vector& posObject, float checkCone);

// Whether I am behind a mob: 1 behind, 0 not, -1 when either is not a unit or a player or both are one
int unitBehind(uint32_t me, uint32_t mob);
// The same between the units two unit tokens or hex GUIDs name
int UnitXP_behind(const std::string me, const std::string mob);

extern float behind_threshold;
