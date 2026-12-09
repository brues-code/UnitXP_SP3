#include "edit_CWorld_Intersect.h"
#include "hooks.h"

const CWORLD__INTERSECT p_CWorld_Intersect = reinterpret_cast<CWORLD__INTERSECT>(0x672170);
static CWORLD__INTERSECT p_original_CWorld_Intersect = NULL;

static bool __fastcall detoured_CWorld_Intersect(const C3Vector* p1, const C3Vector* p2, int ignored, C3Vector* intersectPoint, float* distance, uint32_t queryFlags) {
    bool intersect = p_original_CWorld_Intersect(p1, p2, ignored, intersectPoint, distance, queryFlags);

    // These two flags are unique to camera collision detection
    if (queryFlags == 0x1F0171 || queryFlags == 0x100171) {
        if (intersect) {
            if (*distance >= 0 && *distance <= 1) {
                if (*distance > cameraIntersectBlur) {
                    *distance -= cameraIntersectBlur;

                    C3Vector vec = {};
                    vec.x = p2->x - p1->x;
                    vec.y = p2->y - p1->y;
                    vec.z = p2->z - p1->z;

                    intersectPoint->x = p1->x + vec.x * *distance;
                    intersectPoint->y = p1->y + vec.y * *distance;
                    intersectPoint->z = p1->z + vec.z * *distance;
                }
            }
        }
    }

    return intersect;
}

static const HookRegistration hooks[] = {
    { "TraceWorldSegment", 0x672170, &detoured_CWorld_Intersect, &p_original_CWorld_Intersect },
};
