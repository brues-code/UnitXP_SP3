#pragma once

#include <string>

// UnitXP's settings, each a CVar of the client's named UXP_<setting>. The client saves a changed one in Config.wtf
// and gives it back when UnitXP registers it, and Lua's GetCVar and SetCVar, the console and the commands below all
// go through it; its change callback keeps the global the setting drives in step.

// Sets a setting through its CVar, so the change applies and is saved. False for a name that is no setting.
bool settings_set(const char* name, const std::string& value);
