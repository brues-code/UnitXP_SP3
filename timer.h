#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

// Arms a timer that calls the global Lua function handler with the timer's id after delay ms, and again
// every period ms when period is not 0. Returns the id, 0 for an empty handler.
uint32_t timer_arm(uint32_t delay, const std::string& handler, uint32_t period);

// Disarms a timer; false when no armed timer has the id.
bool timer_disarm(uint32_t id);

// The number of armed timers.
size_t timer_count();
