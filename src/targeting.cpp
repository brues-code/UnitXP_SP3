#include <vector>
#include <algorithm>
#include <limits>
#include <string>

using namespace std;

#include "Vanilla1121_functions.h"
#include "distanceBetween.h"
#include "inSight.h"
#include "targeting.h"

float targetingRangeCone = 2.2f;
bool targetingInCombatFilter = true;
// The farthest the targeting commands reach, measured as spells measure range: between the units' combat reach
float targetingFarRange = 41.0f;

// ClntObjMgrEnumObjects 0x468380: uint32_t __fastcall (callback, context), which calls the callback
// with the context and each live object's GUID, in list order, until it returns 0
typedef int(__fastcall* ENUMOBJECTSCALLBACK)(void* context, void* edx, uint64_t guid);
typedef uint32_t(__fastcall* CLNTOBJMGRENUMOBJECTS)(ENUMOBJECTSCALLBACK callback, void* context);
static const auto p_enumObjects = reinterpret_cast<CLNTOBJMGRENUMOBJECTS>(0x468380);

struct EnemyScan {
    bool playerInCombat = false;
    vector<uint32_t> enemies{};
};

// An enemy: a player, or a creature no player controls, that the player can attack, alive and not a critter
// out of combat
static bool isEnemy(uint32_t unit) {
    return (vanilla1121_objectType(unit) == OBJECT_TYPE_Player || vanilla1121_unitIsControlledByPlayer(unit) == 0)
        && vanilla1121_unitCanBeAttacked(unit) == 1
        && vanilla1121_unitIsDead(unit) == 0
        && (vanilla1121_unitInCombat(unit) || vanilla1121_unitCreatureType(unit) != 8);
}

// Keeps an enemy the targeting commands may pick: one inside the targeting cone and, while the player fights
// with the in-combat filter on, a creature only when it fights too.
static int __fastcall collectEnemy(void* context, void* edx, uint64_t guid) {
    auto& scan = *static_cast<EnemyScan*>(context);
    // Only units and players, which have a position (issue #5: other objects on battlegrounds have none)
    const uint32_t unit = vanilla1121_unitObject(guid);
    if (unit != 0
        && isEnemy(unit)
        && inViewingFrustum(vanilla1121_unitPosition(unit), targetingRangeCone)
        && (targetingInCombatFilter == false || vanilla1121_objectType(unit) != OBJECT_TYPE_Unit || scan.playerInCombat == false || vanilla1121_unitInCombat(unit))) {
        scan.enemies.push_back(unit);
    }
    return 1;
}

struct NearbyScan {
    uint32_t center = 0;
    float range = 0.0f;
    distanceMeters meter = METER_AOE;
    int count = 0;
};

static int __fastcall countNearbyEnemy(void* context, void* edx, uint64_t guid) {
    auto& scan = *static_cast<NearbyScan*>(context);
    const uint32_t unit = vanilla1121_unitObject(guid);
    if (unit != 0 && isEnemy(unit) && unitDistance(scan.center, unit, scan.meter) <= scan.range) {
        ++scan.count;
    }
    return 1;
}

int countEnemiesAround(uint32_t center, float range, distanceMeters meter) {
    if (vanilla1121_isUnit(center) == false) {
        return -1;
    }
    NearbyScan scan{ center, range, meter };
    p_enumObjects(&countNearbyEnemy, &scan);
    return scan.count;
}

static uint32_t playerUnit() {
    return vanilla1121_unitObject(vanilla1121_playerGUID());
}

static vector<uint32_t> enemiesInCone() {
    EnemyScan scan{};
    scan.playerInCombat = vanilla1121_unitInCombat(playerUnit());
    p_enumObjects(&collectEnemy, &scan);
    return scan.enemies;
}

static mob_entity mob(uint32_t unit, float distance) {
    mob_entity result{};
    result.GUID = vanilla1121_unitGUID(unit);
    result.distance = distance;
    return result;
}

static bool closerThan(const mob_entity& a, const mob_entity& b) {
    return a.distance < b.distance;
}

bool targetNearestEnemy(float distanceLimit) {
    const uint32_t player = playerUnit();

    vector<mob_entity> mobs{};
    for (uint32_t unit : enemiesInCone()) {
        float distance = unitDistance(player, unit, METER_RANGED);
        if (distance <= distanceLimit && unitInSight(player, unit) == 1) {
            mobs.push_back(mob(unit, distance));
        }
    }

    if (mobs.empty()) {
        return false;
    }
    vanilla1121_target(min_element(mobs.begin(), mobs.end(), closerThan)->GUID);
    return true;
}

bool targetFarthestInCombatEnemy(float distanceLimit) {
    const uint32_t player = playerUnit();
    if (vanilla1121_unitInCombat(player) == false) {
        return false;
    }

    vector<mob_entity> mobs{};
    for (uint32_t unit : enemiesInCone()) {
        if (vanilla1121_objectType(unit) != OBJECT_TYPE_Unit || vanilla1121_unitInCombat(unit) == false) {
            continue;
        }
        float distance = unitDistance(player, unit, METER_RANGED);
        if (distance <= distanceLimit && unitInSight(player, unit) == 1) {
            mobs.push_back(mob(unit, distance));
        }
    }

    if (mobs.empty()) {
        return false;
    }
    const uint64_t farthest = max_element(mobs.begin(), mobs.end(), closerThan)->GUID;
    if (farthest != vanilla1121_targetGUID()) {
        vanilla1121_target(farthest);
    }
    return true;
}

bool targetEnemyWithMostHP(float distanceLimit) {
    const uint32_t player = playerUnit();

    vector<mob_entity> mobs{};
    for (uint32_t unit : enemiesInCone()) {
        float distance = unitDistance(player, unit, METER_RANGED);
        if (distance <= distanceLimit && unitInSight(player, unit) == 1) {
            mob_entity m = mob(unit, distance);
            m.currentHP = vanilla1121_unitCurrentHP(unit);
            mobs.push_back(m);
        }
    }

    if (mobs.empty()) {
        return false;
    }
    auto lessHP = [](const mob_entity& a, const mob_entity& b) {
        return a.currentHP < b.currentHP;
        };
    vanilla1121_target(max_element(mobs.begin(), mobs.end(), lessHP)->GUID);
    return true;
}

bool targetWorldBoss(float distanceLimit) {
    const uint32_t player = playerUnit();

    vector<mob_entity> mobs{};
    for (uint32_t unit : enemiesInCone()) {
        float distance = unitDistance(player, unit, METER_RANGED);
        if (distance <= distanceLimit && vanilla1121_unitClassification(unit) == CLASSIFICATION_WORLDBOSS) {
            mobs.push_back(mob(unit, distance));
        }
    }

    if (mobs.empty()) {
        return false;
    }

    uint64_t lastTarget = vanilla1121_targetGUID();
    bool lastTargetIsBoss = any_of(mobs.begin(), mobs.end(), [lastTarget](const mob_entity& m) {
        return m.GUID == lastTarget;
        });

    if (lastTarget == 0 || lastTargetIsBoss == false) {
        vanilla1121_target(min_element(mobs.begin(), mobs.end(), closerThan)->GUID);
    }
    else {
        vanilla1121_target(selectNext(lastTarget, mobs));
    }
    return true;
}

// Return the mark's order in list
static unsigned int markInList(const int mark, const vector<int>& list) {
    for (unsigned int i = 0; i < list.size(); ++i) {
        if (list[i] == mark) {
            return i;
        }
    }
    return UINT_MAX;
}

// The mob after current in a sorted list, or the first one when current is the last or absent
static uint64_t selectAfter(uint64_t current, const vector<mob_entity>& list) {
    if (list.size() == 0) {
        return 0;
    }

    for (auto i = list.begin(); i < list.end() - 1; ++i) {
        if (i->GUID == current) {
            return (i + 1)->GUID;
        }
    }

    return list.front().GUID;
}

uint64_t selectNext(uint64_t current, vector<mob_entity>& list) {
    sort(list.begin(), list.end(), [](const mob_entity& a, const mob_entity& b) {
        return a.GUID < b.GUID;
        });
    return selectAfter(current, list);
}

uint64_t selectPrevious(uint64_t current, vector<mob_entity>& list) {
    sort(list.begin(), list.end(), [](const mob_entity& a, const mob_entity& b) {
        return a.GUID > b.GUID;
        });
    return selectAfter(current, list);
}

uint64_t selectNextMark(const uint64_t current, vector<mob_entity>& list, const vector<int>& priority) {
    sort(list.begin(), list.end(), [&priority](const mob_entity& a, const mob_entity& b) {
        return markInList(a.targetMark, priority) < markInList(b.targetMark, priority);
        });
    return selectAfter(current, list);
}

uint64_t selectPreviousMark(const uint64_t current, vector<mob_entity>& list, const vector<int>& priority) {
    sort(list.begin(), list.end(), [&priority](const mob_entity& a, const mob_entity& b) {
        return markInList(a.targetMark, priority) > markInList(b.targetMark, priority);
        });
    return selectAfter(current, list);
}

bool targetEnemyInCycle(MOB_SELECTFUNCTION selectFunction) {
    if (!selectFunction) {
        return false;
    }

    uint64_t lastTarget = vanilla1121_targetGUID();
    if (lastTarget == 0) {
        return targetNearestEnemy(targetingFarRange);
    }

    const uint32_t player = playerUnit();

    vector<mob_entity> list{};
    for (uint32_t unit : enemiesInCone()) {
        float distance = unitDistance(player, unit, METER_RANGED);
        if (distance <= targetingFarRange && unitInSight(player, unit) == 1) {
            list.push_back(mob(unit, distance));
        }
    }

    if (list.empty()) {
        return false;
    }
    vanilla1121_target(selectFunction(lastTarget, list));
    return true;
}

bool targetMarkedEnemyInCycle(MOB_SELECTFUNCTION_WITH_MARK selectFunction, string priority) {
    if (!selectFunction) {
        return false;
    }

    vector<int> priorityList{};
    for (unsigned int i = 0; i < min(8u, priority.length()); ++i) {
        if (priority[i] >= '1' && priority[i] <= '8') {
            priorityList.push_back(priority[i] - '0');
        }
    }
    if (priorityList.empty()) {
        for (int i = 8; i >= 1; --i) {
            priorityList.push_back(i);
        }
    }

    const uint32_t player = playerUnit();

    vector<mob_entity> list{};
    for (uint32_t unit : enemiesInCone()) {
        mob_entity m = mob(unit, unitDistance(player, unit, METER_RANGED));
        m.targetMark = vanilla1121_getTargetMark(m.GUID);
        if (m.targetMark > 0 && markInList(m.targetMark, priorityList) < priorityList.size()) {
            list.push_back(m);
        }
    }

    if (list.empty()) {
        return false;
    }
    vanilla1121_target(selectFunction(vanilla1121_targetGUID(), list, priorityList));
    return true;
}

// Keeps the closest limit mobs of a list
static void keepClosest(vector<mob_entity>& list, size_t limit) {
    if (list.size() > limit) {
        sort(list.begin(), list.end(), closerThan);
        list.erase(list.begin() + limit, list.end());
    }
}

bool targetEnemyConsideringDistance(MOB_SELECTFUNCTION selectFunction) {
    if (!selectFunction) {
        return false;
    }

    uint64_t lastTarget = vanilla1121_targetGUID();
    if (lastTarget == 0) {
        return targetNearestEnemy(targetingFarRange);
    }

    const uint32_t player = playerUnit();

    vector<mob_entity> meleeRange{};
    vector<mob_entity> chargeRange{};
    vector<mob_entity> farRange{};
    for (uint32_t unit : enemiesInCone()) {
        float distance = unitDistance(player, unit, METER_RANGED);
        if (distance > targetingFarRange) {
            continue;
        }

        bool inSight = unitInSight(player, unit) == 1;
        if (distance <= 8.0f) {
            if (inSight || unitDistance(player, unit, METER_MELEE_AUTOATTACK) < 5.0f) {
                meleeRange.push_back(mob(unit, distance));
            }
        }
        else if (distance <= 25.0f) {
            if (inSight) {
                chargeRange.push_back(mob(unit, distance));
            }
        }
        else if (distance < targetingFarRange && inSight) {
            farRange.push_back(mob(unit, distance));
        }
    }

    keepClosest(chargeRange, 3);
    keepClosest(farRange, 5);

    for (vector<mob_entity>* range : { &meleeRange, &chargeRange, &farRange }) {
        if (range->empty() == false) {
            vanilla1121_target(selectFunction(lastTarget, *range));
            return true;
        }
    }
    return false;
}
