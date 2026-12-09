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
// Get camera position before editing.
C3Vector editCamera_originalPosition();
C3Vector editCamera_originalForword();

void editCamera_init();

