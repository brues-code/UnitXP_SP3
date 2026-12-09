#define _USE_MATH_DEFINES

#include <cmath>
#include <string>
#include <map>
#include <random>

#include "inSight.h"
#include "distanceBetween.h"
#include "performanceProfiling.h"
#include "editCamera.h"

using namespace std;

float behind_threshold = static_cast<float>(M_PI_2);

// Line-of-sight results, kept so that CWorld_Intersect runs less (issue #10). According to
// https://bionumbers.hms.harvard.edu/bionumber.aspx?s=n&v=4&id=110800 visual reaction times are 180-200 ms,
// so a result lives 100 ms plus a dither of up to 60 ms, which spreads the expiries out.
template<typename Key>
class SightCache {
public:
    // True with the result when key has a fresh one
    bool find(const Key& key, int& result) const {
        auto it = entries.find(key);
        if (it == entries.end() || now() - it->second.first >= ttl()) {
            return false;
        }
        result = it->second.second;
        return true;
    }

    void store(const Key& key, int result) {
        static uniform_int_distribution<int> ditherMs(0, 60);
        entries[key] = make_pair(now() + getPerformanceCounterFrequency().QuadPart / 1000 * ditherMs(rnd), result);

        // Every 2000 stores, drop the results that expired
        if (++stores < 2000) {
            return;
        }
        stores = 0;
        const int64_t t = now();
        for (auto it = entries.begin(); it != entries.end();) {
            it = t - it->second.first > ttl() ? entries.erase(it) : next(it);
        }
    }

private:
    static int64_t now() {
        LARGE_INTEGER t = {};
        QueryPerformanceCounter(&t);
        return t.QuadPart;
    }

    static int64_t ttl() {
        return getPerformanceCounterFrequency().QuadPart / 10;
    }

    // The time each result was stored, plus its dither, and the result
    map<Key, pair<int64_t, int>> entries{};
    int stores = 0;
};

static SightCache<uint64_t> cameraSightCache{};
static SightCache<pair<uint64_t, uint64_t>> unitSightCache{};

// Return true if position is in camera viewing frustum without checking line of sight. When checkCone is 2.0f, the cone is same as game FoV
// This implementation is not perfectly fit the actual viewing frustum, as it does not take clip or aspect ratio into consideration.
// However it's simple. I think it would be better not to fix things which are not broken.
bool inViewingFrustum(const C3Vector& posObject, float checkCone) {
    C3Vector posCamera = editCamera_translatedPosition();
    C3Vector vecCameraForward = editCamera_rotatedForword();

    C3Vector vecObject = {};
    vecObject.x = posObject.x - posCamera.x;
    vecObject.y = posObject.y - posCamera.y;
    vecObject.z = posObject.z - posCamera.z;

    // I tested in game and find out that even Vanilla Tweaks change this value, the screen border of objects still follow original FoV somehow
    // I suspect game has additional transformation before Direct X FoV
    //float fov = vanilla1121_getCameraFoV();
    const float fov = 1.5708f;

    float angle = angleBetweenVectors(vecObject, vecCameraForward);

    if (angle > fov / checkCone) {
        return false;
    }
    else {
        return true;
    }
}

int UnitXP_behind(const void* mevoid, const void* mobvoid) {
    if (!mevoid || !mobvoid) {
        return -1;
    }

    uint32_t unitMe = reinterpret_cast<uint32_t>(mevoid);
    uint32_t unitMob = reinterpret_cast<uint32_t>(mobvoid);

    if (unitMe == unitMob) {
        return -1;
    }

    if ((unitMe & 1) != 0 || (unitMob & 1) != 0) {
        return -1;
    }

    if (vanilla1121_isUnit(unitMe) == false) {
        return -1;
    }
    if (vanilla1121_isUnit(unitMob) == false) {
        return -1;
    }

    C3Vector posMe = vanilla1121_unitPosition(unitMe);
    C3Vector posMob = vanilla1121_unitPosition(unitMob);

    float facing = vanilla1121_unitFacing(unitMob);

    C3Vector vecLeft = {};
    vecLeft.x = -std::sin(facing);
    vecLeft.y = std::cos(facing);

    C3Vector vecForward = {};
    vecForward.x = vecLeft.x * std::cos(static_cast<float>(-M_PI_2)) - vecLeft.y * std::sin(static_cast<float>(-M_PI_2));
    vecForward.y = vecLeft.x * std::sin(static_cast<float>(-M_PI_2)) + vecLeft.y * std::cos(static_cast<float>(-M_PI_2));

    // As https://github.com/allfoxwy/UnitXP_SP3/issues/16
    // It seems during melee combat, server won't update NPC facing value unless certain event happens (movement/certain spells)
    // We check the vector of NPC and its target, when they are in line of sight (else NPC should be routing around map, in such case we fallback to facing value)
    if (vanilla1121_objectType(unitMob) == OBJECT_TYPE_Unit && vanilla1121_unitInCombat(unitMob) && vanilla1121_unitIsMoving(unitMob) == false) {
        uint64_t mobTargetGUID = vanilla1121_unitTargetGUID(unitMob);
        if (mobTargetGUID > 0) {
            uint32_t unitMobTarget = vanilla1121_getVisiableObject(mobTargetGUID);
            if (unitMobTarget > 0 && (unitMobTarget & 1) == 0) {
                if (vanilla1121_isUnit(unitMobTarget)) {
                    C3Vector posMobTarget = vanilla1121_unitPosition(unitMobTarget);
                    if (UnitXP_inSight(reinterpret_cast<void*>(unitMob), reinterpret_cast<void*>(unitMobTarget)) > 0) {
                        vecForward.x = posMobTarget.x - posMob.x;
                        vecForward.y = posMobTarget.y - posMob.y;
                    }
                }
            }
        }
    }

    C3Vector vecCheck = {};
    vecCheck.x = posMe.x - posMob.x;
    vecCheck.y = posMe.y - posMob.y;

    float angle = angleBetweenVectors(vecForward, vecCheck);

    if (angle > 2 * M_PI) {
        return -1;
    }

    if (angle < behind_threshold) {
        return 0;
    }
    else {
        return 1;
    }
}

int UnitXP_behind(const uint64_t guidMe, const uint64_t guidMob) {
    if (guidMe == 0 || guidMob == 0) {
        return -1;
    }
    if (guidMe == guidMob) {
        return -1;
    }
    return UnitXP_behind(
        reinterpret_cast<void*>(vanilla1121_getVisiableObject(guidMe)),
        reinterpret_cast<void*>(vanilla1121_getVisiableObject(guidMob)));
}

// return 0 for "not in sight"; 1 for "in sight"; -1 for error
int UnitXP_behind(const string unit0, const string unit1) {
    return UnitXP_behind(vanilla1121_unitGUID(unit0), vanilla1121_unitGUID(unit1));
}


static int test_camera_inSight(const uint32_t unit) {
    C3Vector pos0 = editCamera_translatedPosition();
    C3Vector pos1 = vanilla1121_unitPosition(unit);

    if (inViewingFrustum(pos1, 2.0f) == false) {
        return 0;
    }
    
    // While we have vanilla1121_unitCollisionBoxHeight(), camera sight should not use real height,
    // because some mobs in the game is so tall that they are bigger than camera sight.
    // Their top (higher than head) are almost always out of camera sight.
    // Example could be ogres in LBRS.
    pos1.z += 2.1f;

    C3Vector intersectPoint = {};
    float distance = 1.0f;

    bool result = CWorld_Intersect(&pos0, &pos1, &intersectPoint, &distance);

    if (result) {
        if (distance <= 1 && distance >= 0) {
            // intersect between points, loss sight
            return 0;
        }
        else {
            // intersect after points, still in sight
            return 1;
        }
    }
    else {
        // no intersect, in sight
        return 1;
    }
}

// return 0 for "not in sight"; 1 for "in sight"; -1 for error
// This function is using void* to prevent implicit conversion from uint32_t to uint64_t
int camera_inSight(const void* unitvoid) {
    if (!unitvoid) {
        return -1;
    }

    uint32_t unit = reinterpret_cast<uint32_t>(unitvoid);

    if ((unit & 1) != 0) {
        return -1;
    }

    if (vanilla1121_isUnit(unit) == false) {
        return -1;
    }

    uint64_t guid = vanilla1121_unitGUID(unit);
    if (guid == vanilla1121_playerGUID()) {
        return 1;
    }

    int result = 0;
    if (cameraSightCache.find(guid, result) == false) {
        result = test_camera_inSight(unit);
        cameraSightCache.store(guid, result);
    }
    return result;
}

int camera_inSight(uint64_t guid) {
    if (guid == 0) {
        return -1;
    }
    return camera_inSight(reinterpret_cast<void*>(vanilla1121_getVisiableObject(guid)));
}

// return 0 for "not in sight"; 1 for "in sight"; -1 for error
// This function is using void* to prevent implicit conversion from uint32_t to uint64_t
int UnitXP_inSight(const void* unit0void, const void* unit1void) {
    if (!unit0void || !unit1void) {
        return -1;
    }

    uint32_t unit0 = reinterpret_cast<uint32_t>(unit0void);
    uint32_t unit1 = reinterpret_cast<uint32_t>(unit1void);

    if ((unit0 & 1) != 0 || (unit1 & 1) != 0) {
        return -1;
    }

    if (vanilla1121_isUnit(unit0) == false) {
        return -1;
    }
    if (vanilla1121_isUnit(unit1) == false) {
        return -1;
    }

    uint64_t guid0 = vanilla1121_unitGUID(unit0);
    uint64_t guid1 = vanilla1121_unitGUID(unit1);
    if (guid0 == guid1) {
        return 1;
    }

    int result = 0;
    if (unitSightCache.find(make_pair(guid0, guid1), result) == false) {
        result = vanilla1121_unitInLineOfSight(unit0, unit1);
        unitSightCache.store(make_pair(guid0, guid1), result);
        unitSightCache.store(make_pair(guid1, guid0), result);
    }
    return result;
}

// return 0 for "not in sight"; 1 for "in sight"; -1 for error
int UnitXP_inSight(const uint64_t guid0, const uint64_t guid1) {
    if (guid0 == 0 || guid1 == 0) {
        return -1;
    }
    if (guid0 == guid1) {
        return true;
    }
    return UnitXP_inSight(
        reinterpret_cast<void*>(vanilla1121_getVisiableObject(guid0)),
        reinterpret_cast<void*>(vanilla1121_getVisiableObject(guid1)));
}

// return 0 for "not in sight"; 1 for "in sight"; -1 for error
int UnitXP_inSight(const string unit0, const string unit1) {
    if (unit0.find(u8"camera") != unit0.npos) {
        return camera_inSight(vanilla1121_unitGUID(unit1));
    }
    return UnitXP_inSight(vanilla1121_unitGUID(unit0), vanilla1121_unitGUID(unit1));
}
