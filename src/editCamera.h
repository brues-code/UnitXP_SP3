#pragma once

#include <cstdint>

#include "Vanilla1121_functions.h"

extern float cameraHorizontalAddend;
extern float cameraVerticalAddend;
extern float cameraPitchAddend;
extern bool cameraFollowTarget;
extern bool cameraOrganicSmooth;
extern bool cameraPinHeight;

// Get camera position after editing.
C3Vector editCamera_translatedPosition();
C3Vector editCamera_rotatedForword();

void editCamera_init();

