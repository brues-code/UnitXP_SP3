#pragma once

#include <string>
#include <cstdint>

#include "Vanilla1121_functions.h"

enum distanceMeters {
    METER_GAUSSIAN,			// Raw distance. Calculations like camera frustum should be using this meter
    METER_RANGED,			// Ranged, Targeted spells. Like bolts, heals and charge.
    METER_MELEE_AUTOATTACK,	// Melee auto attack. Note this meter isn`t exactly fit into melee spells because of ignoring Z-axis. We could find a spot where mobs could melee us but we out of taunt range
    METER_AOE,				// AoE spells. Like novas and whirlwind.
    METER_CHAINS,			// To tell if spell would chain from one to another. Like cleave, multishot. Vmangos CHAIN_SPELL_JUMP_RADIUS is 10
};

float UnitXP_distanceBetween(const C3Vector& pos0, const C3Vector& pos1);
// The distance between two units by a meter; -1 when either is not a unit or a player
float unitDistance(uint32_t unit0, uint32_t unit1, distanceMeters meter = METER_GAUSSIAN);
// The same between the units two unit tokens or hex GUIDs name
float UnitXP_distanceBetween(const std::string unit0, const std::string unit1, distanceMeters meter = METER_GAUSSIAN);
