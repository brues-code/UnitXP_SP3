# UnitXP Service Pack 3

UnitXP_SP3 is a DLL for the World of Warcraft 1.12.1 client. It adds better nameplates, camera controls, anti-aliased combat text, smarter targeting, a frame rate cap, and Lua functions for addons.

The DLL carries its settings addon, UnitXP_SP3_Addon. You do not install the addon. It shows in the AddOns list, where you can disable it like any other addon.

## Install

1. Get `UnitXP_SP3.dll` from the [latest release](https://github.com/brues-code/UnitXP_SP3/releases).
2. Put `UnitXP_SP3.dll` in the game folder, next to `WoW.exe`.
3. Load the DLL with a DLL loader. For example, with [VanillaFixes](https://github.com/hannesmann/vanillafixes), add the line `UnitXP_SP3.dll` to `dlls.txt`.
4. If you want the anti-aliased combat text, install the DirectX End-User Runtime. The combat text needs `d3dx9_43.dll` from it.

If an old `UnitXP_SP3_Addon` folder is in `Interface\AddOns`, you can delete it. The game does not load it.

## Settings

Click the minimap button, or type `/unitxp`, to open the settings window. The window lists every setting, by feature. Press Escape to close it.

Each setting is a CVar with a name that starts with `UXP_`. The game saves the settings in `WTF\Config.wtf`, with its own settings. Because of this, the settings apply when the game starts, before you log in.

You can also change a setting with a console command or a macro:

```
/console UXP_FPSCap 120
/run SetCVar("UXP_WeatherNoRain", "1")
```

For each setting, the [settings table](#all-settings) gives the default and the range.

## Features

### Nameplates

The client shows a nameplate through walls. With **Proper Nameplates Occlusion**, a nameplate also needs a line of sight from the camera.

These settings show fewer nameplates:

- **Prioritize Target Nameplate**: when you have a target, only its nameplate shows.
- **Prioritize Marked Nameplate**: when some enemies have raid marks, only their nameplates show.
- **Hide Healthy Nameplates**: only the nameplates of units that are in combat, damaged, or flagged for PvP show.
- **Hide Critter Nameplates**: critters show a nameplate only when they are in combat.
- **Show In-combat Nameplates Nearby**: nameplates of units in combat near you show, also through walls.

### Camera

- **Smooth Camera**: the camera eases into zoom, height and turns. When this setting is off, the camera moves to them at once.
- **Pin Camera Height**: the camera keeps its height when you shapeshift.
- The key bindings move the camera up, down, left and right, and back to the default position.
- **Follow Target**: the camera turns to your target. This occurs only when the target is less than 50 yards away and in sight.
- **Height**, **Side** and **Pitch** move and tilt the camera.

The camera also stops a small distance before a wall, so that it does not look through the wall.

### Combat text

**Anti-aliased Combat Text** replaces the floating combat text of the client. It draws the text with a Windows font. You can set the font, the size and the height above the enemy. Honor gains show the rank badge of the killed player.

**Spell Icons** shows the icon of a spell to the left of its damage. Miss words of a spell, such as Resist, also show the icon. Melee swings and damage shields have no icon. Spell Icons works only with Anti-aliased Combat Text.

**Spell School Colors** gives the damage of a spell the color of its school: holy, fire, nature, frost, shadow or arcane. Physical damage keeps its color. This setting also works without Anti-aliased Combat Text.

Crits have two styles:

- **WoW-style Crits**: the crit grows, settles, and then floats away. **Crit Peak Size**, **Crit End Size** and **Crit Grow Time** set the size and the speed.
- Classic: the crit fades in and shakes. This is the style when **WoW-style Crits** is off.

**Hide EXP Text** removes the purple text that shows when you get experience.

### Weather

**Disable Rain** stops rain and its sound. Rain can decrease the frame rate a lot. **Disable Snow** and **Disable Sandstorm** do the same for snow and sandstorms.

### Targeting

UnitXP_SP3 adds key bindings for targeting. Each one picks an enemy that you can attack and that is alive. The enemy must be in front of the camera, within **Far Range**, and in your line of sight. An enemy in melee range does not need line of sight.

| Key binding | Target |
|---|---|
| Nearest Enemy | The nearest enemy. |
| Farthest Enemy In Combat | The farthest enemy in combat. It works only when you are in combat. |
| The enemy with most HP | The enemy with the most health. |
| World Boss | The nearest world boss. Press again to go to the next world boss. |
| Loose Enemy | The nearest creature in combat that attacks a unit that is not you. Use it to find a creature to taunt. Press again to go to the next one. |
| Next / Previous Target Marker | The next or previous enemy with a raid mark. |
| Next / Previous Enemy | The next or previous enemy. |
| Next / Previous Enemy Prioritizing Melee | The next or previous enemy in melee range. If there is no enemy in melee range, the enemies in charge range, then the enemies in far range. |

When you are in combat, the key bindings pick a creature only when it is also in combat. Players are not filtered. **In-combat Filter** turns this filter on and off.

**Far Range** sets the far range in yards. **Range Cone** sets the width of the cone in front of the camera. At `2`, the cone is the field of view of the camera. A larger value makes the cone narrower.

### Frame rate cap

**FPS Cap** limits the frame rate when the game is in the foreground. **Background FPS Cap** limits it when the game is in the background. `0` means no limit.

### Notifications

When the game is in the background, UnitXP_SP3 can flash the taskbar icon (**Taskbar Notification**) or play the Windows default sound (**System Sound Notification**). This occurs when:

- you enter combat
- you get a whisper, a raid warning, or a ready check
- a player opens a trade window with you
- you get a party or guild invitation
- a battleground queue changes
- your party changes
- the looking-for-group queue sends an update

### Screenshots

**Perfect Screenshot** saves screenshots as PNG files instead of JPEG files. The PNG files are larger, but they lose no quality.

### Network

On each connection to the server, UnitXP_SP3 makes the client acknowledge each packet at once and sets the packet size (MTU) to 1400 bytes. This decreases latency. Wine does not support these socket options, so on Wine they have no effect.

## All settings

| CVar | Default | Range |
|---|---|---|
| `UXP_ModernNameplateDistance` | 1 | 0 or 1 |
| `UXP_HideCritterNameplate` | 1 | 0 or 1 |
| `UXP_PrioritizeTargetNameplate` | 0 | 0 or 1 |
| `UXP_PrioritizeMarkedNameplate` | 0 | 0 or 1 |
| `UXP_NameplateCombatFilter` | 0 | 0 or 1 |
| `UXP_ShowInCombatNameplatesNearPlayer` | 0 | 0 or 1 |
| `UXP_CameraFollowTarget` | 0 | 0 or 1 |
| `UXP_CameraOrganicSmooth` | 1 | 0 or 1 |
| `UXP_CameraPinHeight` | 0 | 0 or 1 |
| `UXP_CameraVerticalDisplacement` | 0 | -1 to 4 |
| `UXP_CameraHorizontalDisplacement` | 0 | -4 to 4 |
| `UXP_CameraPitch` | 0 | 0 to 0.3 |
| `UXP_FPSCap` | 0 | 0 to 500; 0 is no cap |
| `UXP_BackgroundFPSCap` | 60 | 0 to 500; 0 is no cap |
| `UXP_WeatherNoRain` | 0 | 0 or 1 |
| `UXP_WeatherNoSnow` | 0 | 0 or 1 |
| `UXP_WeatherNoSandstorm` | 0 | 0 or 1 |
| `UXP_HideEXPText` | 0 | 0 or 1 |
| `UXP_CombatText` | 0 | 0 or 1 |
| `UXP_CombatTextFontSize` | 40 | 10 to 100 |
| `UXP_CombatTextFont` | Cambria | the name of a Windows font |
| `UXP_CombatTextHeight` | 55 | 0 to 256 |
| `UXP_CombatTextSpellIcons` | 0 | 0 or 1 |
| `UXP_CombatTextSchoolColors` | 0 | 0 or 1 |
| `UXP_WowStyleCrit` | 0 | 0 or 1 |
| `UXP_CritPeakScale` | 250 | 100 to 500 (percent) |
| `UXP_CritEndScale` | 130 | 50 to 300 (percent) |
| `UXP_CritPopUpTime` | 70 | 10 to 1000 (ms) |
| `UXP_TargetRangeCone` | 2.2 | 2 to 100 |
| `UXP_TargetFarRange` | 41 | 25 to 61 (yards) |
| `UXP_TargetInCombatFilter` | 1 | 0 or 1 |
| `UXP_BehindThreshold` | 1.5708 | 0 to 3.14159 (radians) |
| `UXP_PerfectScreenshot` | 0 | 0 or 1 |
| `UXP_NotifyFlash` | 1 | 0 or 1 |
| `UXP_NotifySound` | 0 | 0 or 1 |

`SetCVar` refuses a value outside the range. When the game reads a value outside the range from `Config.wtf`, it moves the value into the range.

## For addon authors

UnitXP_SP3 adds commands to the `UnitXP` function of the client. Each command takes at least two arguments. If a command only reads a value, the second argument can be any string.

To find out if UnitXP_SP3 is loaded:

```lua
local hasUnitXP = pcall(UnitXP, "nop", "nop")
```

### Units

- `UnitXP("distanceBetween", unit1, unit2 [, meter])` gives the distance in yards, or `nil`. A unit is a unit token, such as `"player"` or `"target"`, or a GUID in hex. The meter is one of these:
  - `"ranged"` (default): the range for targeted spells. It includes the combat reach of the two units.
  - `"meleeAutoAttack"`: the range for melee auto attacks. It ignores height.
  - `"AoE"`: the range for area spells, such as novas.
  - `"chains"`: the range for spells that jump from one unit to the next, such as Multi-Shot.
  - `"Gaussian"`: the straight distance between the two positions.
- `UnitXP("inSight", unit1, unit2)` gives `true` when the two units see each other, and `false` when they do not. `"camera"` as `unit1` asks about the camera.
- `UnitXP("behind", unit1, unit2)` gives `true` when `unit1` is behind `unit2`, and `false` when it is not. `UXP_BehindThreshold` sets the angle.
- `UnitXP("enemiesAround", unit, yards [, meter])` gives the number of enemies within `yards` of the unit, in all directions. An enemy is a player or a creature that you can attack, and that is alive. A creature that a player controls, such as a pet or a totem, is not an enemy, and a critter is an enemy only in combat. If the unit is an enemy, it is in the count. The meter is one of the meters of `distanceBetween`. The default is `"AoE"`. For example, `UnitXP("enemiesAround", "player", 10)` counts the enemies that Arcane Explosion hits, and `UnitXP("enemiesAround", "target", 8)` counts the enemies near your target.

These commands give `nil` when a unit does not exist.

### Targeting

`UnitXP("target", command [, range])` gives `true` when it found a target. The commands are `"nearestEnemy"`, `"farthestInCombat"`, `"mostHP"`, `"worldBoss"`, `"looseEnemy"`, `"nextEnemyInCycle"`, `"previousEnemyInCycle"`, `"nextEnemyConsideringDistance"`, `"previousEnemyConsideringDistance"`, `"nextMarkedEnemyInCycle"` and `"previousMarkedEnemyInCycle"`.

Each command selects from the same enemies. An enemy must be in the targeting cone, within the range, and in your line of sight. An enemy in melee range does not need line of sight. The range is in yards and the default is `UXP_TargetFarRange`. For example, `UnitXP("target", "nearestEnemy", 8)` targets the nearest enemy within 8 yards.

- `"farthestInCombat"` selects only creatures that are in combat, and only when you are in combat.
- `"looseEnemy"` selects the nearest creature that is in combat and attacks a unit that is not you. Use it to find a creature to taunt. If your target is such a creature, the command selects the next one.
- The two marked-enemy commands take an order of raid marks as the third argument and the range as the fourth argument. For example, `UnitXP("target", "nextMarkedEnemyInCycle", "87", 30)` selects skull, then cross, within 30 yards. If the order is `""` or missing, the order is skull to star.

### Combat text

`UnitXP("addCombatText", style, text, r, g, b)` shows your own text with the anti-aliased combat text. The style is `"crit"`, `"downward"`, `"arc"`, or any other string for text that floats up. The colors are from 0 to 1.

### Timers

- `UnitXP("timer", "arm", delay, period, "handler")` calls the global function `handler` with the timer ID after `delay` ms. Then it calls the function again each `period` ms. If `period` is `0`, the timer runs once. The command gives the timer ID. An error in `handler` shows like an error in any other addon.
- `UnitXP("timer", "disarm", id)` stops a timer.
- `UnitXP("timer", "size")` gives the number of timers.

### Other commands

- `UnitXP("notify", "taskbarIcon")` flashes the taskbar icon when the game is in the background.
- `UnitXP("notify", "systemSound", name)` plays a Windows sound, for example `"SystemDefault"`.
- `UnitXP("version", "tag")` gives the release, for example `"v92"`. A build that is not a release gives `"dev"`.
- `UnitXP("version", "coffTimeDateStamp")` gives the build time of the DLL.
- `UnitXP("gameLocale", "")` gives the client locale: 0 enUS, 1 koKR, 2 frFR, 3 deDE, 4 zhCN, 5 zhTW, 6 esES.
- `UnitXP("performanceProfile", "")` gives the time UnitXP_SP3 used in its slowest parts. `"reset"` as the second argument starts the count again.

### Commands for settings

The older commands also change the settings. They change the CVar, so the game saves the change. A number outside the range moves into the range.

| Command | Setting |
|---|---|
| `UnitXP(name, "enable" or "disable")` with a name from `modernNameplateDistance`, `hideCritterNameplate`, `prioritizeTargetNameplate`, `prioritizeMarkedNameplate`, `nameplateCombatFilter`, `showInCombatNameplatesNearPlayer`, `cameraFollowTarget`, `cameraOrganicSmooth`, `cameraPinHeight`, `hideEXPtext` | The switch with the same name |
| `UnitXP(name, "set", value)` with a name from `cameraHeight`, `cameraVerticalDisplacement`, `cameraHorizontalDisplacement`, `cameraPitch` | The camera position |
| `UnitXP("FPScap", value)`, `UnitXP("backgroundFPScap", value)` | `UXP_FPSCap`, `UXP_BackgroundFPSCap` |
| `UnitXP("weatherAlwaysClear", command)`: `"enable"`, `"disable"`, `"enableRain"`, `"disableRain"`, `"enableSnow"`, `"disableSnow"`, `"enableSandstorm"`, `"disableSandstorm"` | The weather settings. The command gives three values: rain, snow and sandstorm show. |
| `UnitXP("combatTextSP3", command [, value])`: `"enable"`, `"disable"`, `"setFontSize"`, `"setNameplateHeight"`, `"setFontName"`, `"setCritStyle"` (`"wow"` or `"classic"`), `"setCritPeakScale"`, `"setCritEndScale"`, `"setCritPopUpTime"` | The combat text settings |
| `UnitXP("target", command [, value])`: `"rangeCone"`, `"farRange"`, `"enableInCombatFilter"`, `"disableInCombatFilter"` | The targeting settings |
| `UnitXP("behindThreshold", "set", value)` | `UXP_BehindThreshold` |
| `UnitXP("screenshot", "perfect" or "jpg")` | `UXP_PerfectScreenshot` |

Each command gives the new value of its setting.

## Build

You need Visual Studio 2022 or newer, with the C++ x86 build tools, and CMake 3.25 or newer.

```
git submodule update --init
cmake --preset release
cmake --build --preset release
```

The build writes the DLL to `build/Release/UnitXP_SP3.dll`. CI builds a release from a `vN` tag, and `UnitXP("version", "tag")` gives that tag.

To work on the settings addon from disk, put the addon folder in `Interface\AddOns` and create an empty `.unitxp-dev` file in it. Then the game loads the addon from disk, not from the DLL.

### Source layout

| Folder | Contents |
|---|---|
| `src` | The C++ source of the DLL |
| `src/UnitXP_SP3_Addon` | The settings addon. The build puts it into the DLL. |
| `cmake` | The CMake function that puts the addon into the DLL |
| `external` | Submodules: [MinHook](https://github.com/TsudaKageyu/minhook) for the hooks, the [D3DX9 headers](https://github.com/misyltoad/mingw-directx-headers), and [stb](https://github.com/nothings/stb) for the screenshot files |
