#pragma once

#include <vector>

#include "distanceBetween.h"


struct mob_entity {
    uint32_t unit = 0;
    uint64_t GUID = 0;
    float distance = -1.0f;
    int targetMark = -1;
};

typedef uint64_t(*MOB_SELECTFUNCTION)(uint64_t current, std::vector<mob_entity>& list);
typedef uint64_t(*MOB_SELECTFUNCTION_WITH_MARK)(uint64_t current, std::vector<mob_entity>& list, const std::vector<int>& markPriority);

// Factor which define targeting range cone in front of camera. Minimum 2 is exactly same as FoV. Default is 2.2. Bigger value narrows the cone.
extern float targetingRangeCone;

// Whether to use in-combat filter when the player is in-combat
extern bool targetingInCombatFilter;

// The far range of some of targeting functions
extern float targetingFarRange;

// How many enemies, as the targeting commands take them but in every direction, are within range of center by the
// meter, center too when it is one; -1 when center is not a unit or a player
int countEnemiesAround(uint32_t center, float range, distanceMeters meter);

// Each command picks from the enemies in the targeting cone within range yards of the player, as ranged spells
// measure, and in sight or in melee reach; each returns true when it found a target
bool targetNearestEnemy(float range);
// The farthest creature that fights, picked only while the player fights; the target stays when there is none
bool targetFarthestInCombatEnemy(float range);
bool targetEnemyWithMostHP(float range);
bool targetWorldBoss(float range);
bool targetLooseEnemy(float range);
bool targetEnemyConsideringDistance(MOB_SELECTFUNCTION selectFunction, float range);
bool targetEnemyInCycle(MOB_SELECTFUNCTION selectFunction, float range);
bool targetMarkedEnemyInCycle(MOB_SELECTFUNCTION_WITH_MARK selectFunction, std::string priority, float range);

// Select mobs sorted by GUID
uint64_t selectNext(uint64_t current, std::vector<struct mob_entity>& list);
uint64_t selectPrevious(uint64_t current, std::vector<struct mob_entity>& list);

// Select mobs with mark;
uint64_t selectNextMark(const uint64_t current, std::vector<struct mob_entity>& list, const std::vector<int>& priority);
uint64_t selectPreviousMark(const uint64_t current, std::vector<struct mob_entity>& list, const std::vector<int>& priority);
