#pragma once

#include <cstdint>

#include "worldText.h"

// The spell of the damage number or miss word the client is making over a unit. CGUnit_C::ShowDamageNumber and
// CGUnit_C::ShowMissWord have the spell's record, but PLAYERNAMEDESC::AddWorldText, which they call to make the text,
// does not get it.

// The spell record of the text the client is making now; 0 for none, as for a melee swing, a damage shield,
// experience or honor
uint32_t worldTextSpell_current();

// The colour, 0xAARRGGBB, of a spell's magic school; false for a physical spell or none
bool worldTextSpell_schoolColor(uint32_t spell, uint32_t& argb);

// A spell's icon, its texture loaded on first use and kept; no texture for none
worldText::Icon worldTextSpell_icon(uint32_t spell);
