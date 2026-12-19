--[[
    UnitXP Service Pack 3 Lua Addon

    By allfox, and the thankful community
]] --
UnitXP_SP3_Addon = nil; -- The SavedVariable of versions before the UXP_ CVars, read once to move its settings into them
UnitXP_SP3_Icon = nil; -- The minimap button's hide flag and position, a SavedVariable

local function UnitXP_SP3_Print(msg)
    if not DEFAULT_CHAT_FRAME then
        return;
    end
    DEFAULT_CHAT_FRAME:AddMessage(tostring(msg));
end

local T = UnitXP_SP3_GetTranslation();

-- Bindings
BINDING_HEADER_UNITXPSP3TARGETING = T["UnitXP SP3 Targeting Functions"];
BINDING_NAME_UNITXPSP3NEARESTENEMY = T["Nearest Enemy"];
BINDING_NAME_UNITXPSP3FARTHESTINCOMBAT = T["Farthest Enemy In Combat"];
BINDING_NAME_UNITXPSP3TARGETMOSTHP = T["The enemy with most HP"];
BINDING_NAME_UNITXPSP3WORLDBOSS = T["World Boss"];
BINDING_NAME_UNITXPSP3LOOSEENEMY = T["Loose Enemy"];
BINDING_NAME_UNITXPSP3NEXTMARKER = T["Next Target Marker"];
BINDING_NAME_UNITXPSP3PREVIOUSMARKER = T["Previous Target Marker"];
BINDING_NAME_UNITXPSP3NEXTENEMY = T["Next Enemy"];
BINDING_NAME_UNITXPSP3PREVIOUSENEMY = T["Previous Enemy"];
BINDING_NAME_UNITXPSP3NEXTMELEE = T["Next Enemy Prioritizing Melee"];
BINDING_NAME_UNITXPSP3PREVIOUSMELEE = T["Previous Enemy Prioritizing Melee"];
BINDING_HEADER_UNITXPSP3UTILITIES = T["UnitXP SP3 Utilities"];
BINDING_NAME_UNITXPSP3RAISECAMERA = T["Raise Camera"];
BINDING_NAME_UNITXPSP3LOWERCAMERA = T["Lower Camera"];
BINDING_NAME_UNITXPSP3LEFTCAMERA = T["Left Camera"];
BINDING_NAME_UNITXPSP3RIGHTCAMERA = T["Right Camera"];
BINDING_NAME_UNITXPSP3RESETCAMERA = T["Reset Camera"];
BINDING_NAME_UNITXPSP3TOGGLEMODERNNAMEPLATEDISTANCE = T["Toggle Proper Nameplates Behavior"];
BINDING_NAME_UNITXPSP3TOGGLEPRIORITIZETARGETNAMEPLATE = T["Toggle Prioritize Target Nameplate"];
BINDING_NAME_UNITXPSP3TOGGLEPRIORITIZEMARKEDNAMEPLATE = T["Toggle Prioritize Marked Nameplate"];

local UNITXPSP3TOOLTIP = T["UnitXP SP3 is running"];

local original_CombatText_AddMessage = nil;

local function cvarOn(name)
    return GetCVar(name) == "1";
end

local function setCVarOn(name, on)
    if on then
        SetCVar(name, "1");
    else
        SetCVar(name, "0");
    end
end

-- The switches each combat text and each notification event reads, kept from their CVars by readSwitches
local combatTextOn = false;
local notifyFlashOn = false;
local notifySoundOn = false;

local function UnitXP_SP3_flashTaskbarIcon()
    return UnitXP("notify", "taskbarIcon");
end

local function UnitXP_SP3_playSystemDefaultSound()
    return UnitXP("notify", "systemSound", "SystemDefault");
end

function UnitXP_SP3_detoured_CombatText_AddMessage(message, scrollFunction, r, g, b, displayType, isStaggered)
    if combatTextOn then
        -- Reported by Heallios
        -- Super WoW/API is also hooking CombatText_AddMessage to process the message doing a GUID to name conversion.
        -- However as UnitXP_SP3 would not call underlying function when using its own combat text facility, this conversion would be skipped.
        -- For now, we copy pasTA Super WoW/API conversion code.
        if SUPERWOW_VERSION then
            message = gsub(message, "(%s%[)(0x%x%x%x%x%x%x%x%x%x%x%x%x%x%x%x%x)(%])", function(bracket1, hex, bracket2)
                if UnitIsUnit(hex, "player") then
                    return nil;
                else
                    return " [" .. UnitName(hex) .. "]";
                end
            end);
        end

        if displayType == "crit" then
            UnitXP("addCombatText", "crit", message, r, g, b);
        else
            if COMBAT_TEXT_FLOAT_MODE == "1" then
                UnitXP("addCombatText", "normal", message, r, g, b);
            elseif COMBAT_TEXT_FLOAT_MODE == "2" then
                UnitXP("addCombatText", "downward", message, r, g, b);
            else
                UnitXP("addCombatText", "arc", message, r, g, b);
            end
        end
        return nil;
    else
        if original_CombatText_AddMessage ~= nil then
            return original_CombatText_AddMessage(message, scrollFunction, r, g, b, displayType, isStaggered);
        end
    end
end

local function UnitXP_SP3_combatTextSP3_debugText()
    local result, scene_isEnabled = UnitXP("combatTextSP3", "debugText");
    UnitXP_SP3_Print(string.format(T["UnitXP_SP3 floating combat text debug: %s"], result));
end

-- The events the taskbar flash and the sound notify on
local notifyEvents = {"PLAYER_REGEN_DISABLED", "CHAT_MSG_WHISPER", "CHAT_MSG_RAID_WARNING", "TRADE_SHOW",
                      "PARTY_INVITE_REQUEST", "READY_CHECK", "GUILD_INVITE_REQUEST", "UPDATE_BATTLEFIELD_STATUS",
                      "PARTY_MEMBERS_CHANGED", "CHAT_MSG_ADDON" -- For LFT
};
local isNotifyEvent = {};
for _, ev in ipairs(notifyEvents) do
    isNotifyEvent[ev] = true;
end

-- Receives the addon's events; the settings window is a frame of its own
local eventFrame = CreateFrame("Frame");

local function UnitXP_SP3_readSwitches()
    combatTextOn = cvarOn("UXP_CombatText");
    notifyFlashOn = cvarOn("UXP_NotifyFlash");
    notifySoundOn = cvarOn("UXP_NotifySound");

    local notify = notifyFlashOn or notifySoundOn;
    for _, ev in ipairs(notifyEvents) do
        if notify then
            eventFrame:RegisterEvent(ev);
        else
            eventFrame:UnregisterEvent(ev);
        end
    end
end

-- Moves the settings of versions before the UXP_ CVars into the CVars, once, and forgets them
local function UnitXP_SP3_migrateSettings()
    local old = UnitXP_SP3_Addon;
    if type(old) ~= "table" then
        return;
    end

    local switches = {
        modernNameplateDistance = "UXP_ModernNameplateDistance",
        prioritizeTargetNameplate = "UXP_PrioritizeTargetNameplate",
        prioritizeMarkedNameplate = "UXP_PrioritizeMarkedNameplate",
        nameplateCombatFilter = "UXP_NameplateCombatFilter",
        hideCritterNameplate = "UXP_HideCritterNameplate",
        showInCombatNameplatesNearPlayer = "UXP_ShowInCombatNameplatesNearPlayer",
        cameraPinHeight = "UXP_CameraPinHeight",
        cameraOrganicSmooth = "UXP_CameraOrganicSmooth",
        weatherAlwaysClear = "UXP_WeatherNoRain",
        hideEXPtext = "UXP_HideEXPText",
        perfectScreenshot = "UXP_PerfectScreenshot",
        combatTextSP3 = "UXP_CombatText",
        combatTextSP3_wowStyleCrit = "UXP_WowStyleCrit"
    };
    for key, cvar in pairs(switches) do
        if type(old[key]) == "boolean" then
            setCVarOn(cvar, old[key]);
        end
    end

    local values = {
        FPScap = "UXP_FPSCap",
        backgroundFPScap = "UXP_BackgroundFPSCap",
        targetingRangeConeFactor = "UXP_TargetRangeCone",
        cameraHeight = "UXP_CameraVerticalDisplacement",
        cameraHorizontalDisplacement = "UXP_CameraHorizontalDisplacement",
        cameraPitch = "UXP_CameraPitch",
        combatTextSP3_fontSize = "UXP_CombatTextFontSize",
        combatTextSP3_nameplateHeight = "UXP_CombatTextHeight",
        combatTextSP3_fontName = "UXP_CombatTextFont"
    };
    for key, cvar in pairs(values) do
        if type(old[key]) == "number" or type(old[key]) == "string" then
            SetCVar(cvar, tostring(old[key]));
        end
    end

    -- Each notification kept a switch per event; any one on turns it on
    local notifications = {
        notify_flashTaskbarIcon = "UXP_NotifyFlash",
        notify_playSystemDefaultSound = "UXP_NotifySound"
    };
    for key, cvar in pairs(notifications) do
        if type(old[key]) == "table" then
            local on = false;
            for _, v in pairs(old[key]) do
                on = on or v == true;
            end
            setCVarOn(cvar, on);
        end
    end

    UnitXP_SP3_Addon = nil;
end

--[[ The settings window

    A scrolling list of sections, each a table of rows placed one under the other. A check row switches its CVar, or
    calls its own get and set. A slider row sets its number CVar as it is dragged, and its value box sets it when
    Enter is pressed; a value outside the setting's range is refused. A text row sets its CVar when Enter is pressed.
    A row with shown shows only while shown() is true, and the rows under it move up.
]]

local function combatTextShown()
    return combatTextOn;
end

local function wowStyleCritShown()
    return combatTextOn and cvarOn("UXP_WowStyleCrit");
end

local sections = {{
    title = T["General"],
    rows = {{
        kind = "check", key = "minimapButton",
        label = T["Show Minimap Button"],
        tip = T["Show the minimap button, which opens this window"],
        get = function()
            return not UnitXP_SP3_Icon.hide;
        end,
        set = function(on)
            UnitXP_SP3_Icon.hide = not on;
            UnitXP_SP3_RefreshMinimapButton();
        end
    }, {
        kind = "slider", key = "FPScap", cvar = "UXP_FPSCap", min = 0, max = 500, decimals = 0,
        label = T["FPS Cap"],
        tip = T["Limit the frame rate while the game is in the foreground"],
        detail = T["0 is no limit"]
    }, {
        kind = "slider", key = "backgroundFPScap", cvar = "UXP_BackgroundFPSCap", min = 0, max = 500, decimals = 0,
        label = T["Background FPS Cap"],
        tip = T["Limit the frame rate while the game is in the background"],
        detail = T["0 is no limit"]
    }, {
        kind = "check", key = "perfectScreenshot", cvar = "UXP_PerfectScreenshot",
        label = T["Perfect Screenshot"],
        tip = T["Save screenshots as PNG files"],
        detail = T["They are larger than the JPEG files, but lose no quality"]
    }, {
        kind = "check", key = "hideEXPtext", cvar = "UXP_HideEXPText",
        label = T["Hide EXP Text"],
        tip = T["Hide the purple text that shows when you get experience"]
    }, {
        kind = "check", key = "notify_flashTaskbarIcon", cvar = "UXP_NotifyFlash",
        label = T["Taskbar Notification"],
        tip = T["Flash the taskbar icon when the game needs your attention"],
        detail = T["While the game is in the background"]
    }, {
        kind = "check", key = "notify_playSystemDefaultSound", cvar = "UXP_NotifySound",
        label = T["System Sound Notification"],
        tip = T["Play the Windows default sound when the game needs your attention"],
        detail = T["While the game is in the background"]
    }}
}, {
    title = T["Nameplates"],
    rows = {{
        kind = "check", key = "modernNameplate", cvar = "UXP_ModernNameplateDistance",
        label = T["Proper Nameplates Occlusion"],
        tip = T["A nameplate also needs a line of sight from the camera"]
    }, {
        kind = "check", key = "prioritizeTargetNameplate", cvar = "UXP_PrioritizeTargetNameplate",
        label = T["Prioritize Target Nameplate"],
        tip = T["When you have a target, only its nameplate shows"]
    }, {
        kind = "check", key = "prioritizeMarkedNameplate", cvar = "UXP_PrioritizeMarkedNameplate",
        label = T["Prioritize Marked Nameplate"],
        tip = T["When some enemies have raid marks, only their nameplates show"]
    }, {
        kind = "check", key = "nameplateCombatFilter", cvar = "UXP_NameplateCombatFilter",
        label = T["Hide Healthy Nameplates"],
        tip = T["Only the nameplates of units in combat, damaged or flagged for PvP show"]
    }, {
        kind = "check", key = "hideCritterNameplate", cvar = "UXP_HideCritterNameplate",
        label = T["Hide Critter Nameplates"],
        tip = T["A critter shows a nameplate only while it is in combat"]
    }, {
        kind = "check", key = "showInCombatNameplatesNearPlayer", cvar = "UXP_ShowInCombatNameplatesNearPlayer",
        label = T["Show In-combat Nameplates Nearby"],
        tip = T["Nameplates of units in combat near you show, also through walls"]
    }}
}, {
    title = T["Camera"],
    rows = {{
        kind = "check", key = "cameraOrganicSmooth", cvar = "UXP_CameraOrganicSmooth",
        label = T["Smooth Camera"],
        tip = T["The camera eases into zoom, height and turns"],
        detail = T["Unchecked, the camera moves to them at once"]
    }, {
        kind = "check", key = "cameraPinHeight", cvar = "UXP_CameraPinHeight",
        label = T["Pin Camera Height"],
        tip = T["The camera keeps its height when you shapeshift"]
    }, {
        kind = "check", key = "cameraFollowTarget", cvar = "UXP_CameraFollowTarget",
        label = T["Follow Target"],
        tip = T["The camera turns to your target"],
        detail = T["While the target is in sight and less than 50 yards away"]
    }, {
        kind = "slider", key = "cameraHeight", cvar = "UXP_CameraVerticalDisplacement", min = -1, max = 4, decimals = 2,
        label = T["Height"],
        tip = T["Raise or lower the camera"]
    }, {
        kind = "slider", key = "cameraHorizontalDisplacement", cvar = "UXP_CameraHorizontalDisplacement", min = -4,
        max = 4, decimals = 2,
        label = T["Side"],
        tip = T["Move the camera to the left or the right of your character"]
    }, {
        kind = "slider", key = "cameraPitch", cvar = "UXP_CameraPitch", min = 0, max = 0.3, decimals = 3, step = 0.005,
        label = T["Pitch"],
        tip = T["Tilt the camera down"]
    }, {
        kind = "button", key = "resetCamera",
        label = T["Reset Camera"],
        click = function()
            UnitXP_SP3_resetCamera();
        end
    }}
}, {
    title = T["Weather"],
    rows = {{
        kind = "check", key = "weatherAlwaysClear", cvar = "UXP_WeatherNoRain",
        label = T["Disable Rain"],
        tip = T["Stop rain and its sound"],
        detail = T["Rain can decrease the frame rate a lot"]
    }, {
        kind = "check", key = "weatherNoSnow", cvar = "UXP_WeatherNoSnow",
        label = T["Disable Snow"],
        tip = T["Stop snow"]
    }, {
        kind = "check", key = "weatherNoSandstorm", cvar = "UXP_WeatherNoSandstorm",
        label = T["Disable Sandstorm"],
        tip = T["Stop sandstorms and their sound"]
    }}
}, {
    title = T["Combat Text"],
    rows = {{
        kind = "check", key = "combatTextSP3", cvar = "UXP_CombatText",
        label = T["Anti-aliased Combat Text"],
        tip = T["Draw the floating combat text with a Windows font"],
        detail = T["It needs d3dx9_43.dll from the DirectX End-User Runtime"],
        set = function(on)
            setCVarOn("UXP_CombatText", on);
            local _, sceneEnabled = UnitXP("combatTextSP3", "debugText");
            if on and sceneEnabled == false then
                UnitXP_SP3_combatTextSP3_debugText();
            end
        end
    }, {
        kind = "slider", key = "combatTextSP3_fontSize", cvar = "UXP_CombatTextFontSize", min = 10, max = 100,
        decimals = 0, shown = combatTextShown,
        label = T["Size"],
        tip = T["The size of the combat text"]
    }, {
        kind = "slider", key = "combatTextSP3_nameplateHeight", cvar = "UXP_CombatTextHeight", min = 0, max = 256,
        decimals = 0, shown = combatTextShown,
        label = T["Elevation"],
        tip = T["Raise or lower the combat text on enemies"]
    }, {
        kind = "text", key = "combatTextSP3_fontName", cvar = "UXP_CombatTextFont", letters = 64,
        shown = combatTextShown,
        label = T["Font"],
        tip = T["The name of a Windows font"],
        detail = T["Press Enter to set it"]
    }, {
        kind = "check", key = "spellIcons", cvar = "UXP_CombatTextSpellIcons", shown = combatTextShown,
        label = T["Spell Icons"],
        tip = T["Show the icon of the spell left of its damage"]
    }, {
        kind = "check", key = "wowStyleCrit", cvar = "UXP_WowStyleCrit", shown = combatTextShown,
        label = T["WoW-style Crits"],
        tip = T["Crits grow, settle, and then float away"],
        detail = T["Unchecked, they fade in and shake"]
    }, {
        kind = "slider", key = "critPeakScale", cvar = "UXP_CritPeakScale", min = 100, max = 500, decimals = 0,
        step = 5, shown = wowStyleCritShown,
        label = T["Crit Peak Size (%)"],
        tip = T["How large a crit grows"]
    }, {
        kind = "slider", key = "critEndScale", cvar = "UXP_CritEndScale", min = 50, max = 300, decimals = 0, step = 5,
        shown = wowStyleCritShown,
        label = T["Crit End Size (%)"],
        tip = T["The size a crit settles at"]
    }, {
        kind = "slider", key = "critPopUpTime", cvar = "UXP_CritPopUpTime", min = 10, max = 1000, decimals = 0,
        step = 10, shown = wowStyleCritShown,
        label = T["Crit Grow Time (ms)"],
        tip = T["How long a crit takes to grow"]
    }, {
        kind = "check", key = "schoolColors", cvar = "UXP_CombatTextSchoolColors",
        label = T["Spell School Colors"],
        tip = T["Color the damage of a spell by its school, for example orange for fire"],
        detail = T["Physical damage keeps its color"]
    }}
}, {
    title = T["Targeting"],
    rows = {{
        kind = "check", key = "targetInCombatFilter", cvar = "UXP_TargetInCombatFilter",
        label = T["In-combat Filter"],
        tip = T["While you are in combat, target a creature only when it is in combat too"]
    }, {
        kind = "slider", key = "targetFarRange", cvar = "UXP_TargetFarRange", min = 25, max = 61, decimals = 0,
        label = T["Far Range (yards)"],
        tip = T["How far the targeting key bindings reach"]
    }, {
        kind = "slider", key = "targetRangeCone", cvar = "UXP_TargetRangeCone", min = 2, max = 100, decimals = 1,
        label = T["Range Cone"],
        tip = T["The width of the cone in front of the camera that targeting picks from"],
        detail = T["2 is the field of view of the camera. A larger value makes the cone narrower"]
    }, {
        kind = "slider", key = "behindThreshold", cvar = "UXP_BehindThreshold", min = 0, max = 3.14159, decimals = 2,
        label = T["Behind Angle (radians)"],
        tip = T["How far behind a unit you must be for UnitXP(\"behind\") to be true"],
        detail = T["1.57 is anywhere in the back half"]
    }, {
        kind = "note",
        label = T["The targeting key bindings are in the Key Bindings menu."]
    }}
}};

-- The height of each kind of row
local rowHeights = {
    header = 30,
    check = 26,
    slider = 38,
    text = 30,
    button = 32,
    note = 24
};

-- The window, made when the addon loads, as skins such as pfUI's expect xpsp3Frame by ADDON_LOADED
local window = nil;
local scrollFrame = nil;
local content = nil;
-- Each row in the order the window lists it, with its frame
local rows = {};
-- True while the window shows the settings, so that a slider it moves does not set its CVar
local refreshing = false;

local function UnitXP_SP3_showTooltip(widget, option)
    GameTooltip:SetOwner(widget, "ANCHOR_RIGHT");
    GameTooltip:SetText(option.tip);
    if option.detail then
        GameTooltip:AddLine(option.detail, 1, 1, 1, 1);
    end
    GameTooltip:Show();
end

local function UnitXP_SP3_addTooltip(widget, option)
    if option.tip == nil then
        return;
    end
    widget:SetScript("OnEnter", function()
        UnitXP_SP3_showTooltip(this, option);
    end);
    widget:SetScript("OnLeave", function()
        GameTooltip:Hide();
    end);
end

-- A slider's value as its CVar's text, at the row's decimals
local function UnitXP_SP3_numberText(value, decimals)
    local n = tonumber(string.format("%." .. decimals .. "f", value));
    if n == 0 then
        n = 0; -- not -0
    end
    return tostring(n);
end

-- Places the rows one under the other, without those that are not shown
local function UnitXP_SP3_layout()
    local y = 0;
    for _, row in ipairs(rows) do
        if row.shown == nil or row.shown() then
            row.frame:SetPoint("TOPLEFT", content, "TOPLEFT", 0, -y);
            row.frame:Show();
            y = y + rowHeights[row.kind];
        else
            row.frame:Hide();
        end
    end
    content:SetHeight(y + 8);
    scrollFrame:UpdateScrollChildRect();
end

-- Shows every setting in the window as it holds now
local function UnitXP_SP3_refreshWindow()
    refreshing = true;
    for _, row in ipairs(rows) do
        if row.kind == "check" then
            row.widget:SetChecked(row.get());
        elseif row.kind == "slider" then
            local value = GetCVar(row.cvar);
            row.widget:SetValue(tonumber(value) or row.min);
            row.valueBox:SetText(value);
        elseif row.kind == "text" then
            row.widget:SetText(GetCVar(row.cvar));
        end
    end
    refreshing = false;
    UnitXP_SP3_layout();
end

-- Reads the switches again after a setting changed, and shows it
local function UnitXP_SP3_settingChanged()
    UnitXP_SP3_readSwitches();
    if window:IsShown() then
        UnitXP_SP3_refreshWindow();
    end
end

-- Steps a camera offset through its command, which keeps it in its range
local function UnitXP_SP3_stepCamera(command, cvar, step)
    UnitXP(command, "set", tonumber(GetCVar(cvar)) + step);
    UnitXP_SP3_settingChanged();
end

function UnitXP_SP3_resetCamera()
    UnitXP("cameraHorizontalDisplacement", "set", 0);
    UnitXP("cameraVerticalDisplacement", "set", 0);
    UnitXP("cameraPitch", "set", 0);
    UnitXP_SP3_settingChanged();
end

function UnitXP_SP3_leftPlayer()
    UnitXP_SP3_stepCamera("cameraHorizontalDisplacement", "UXP_CameraHorizontalDisplacement", 0.11);
end

function UnitXP_SP3_rightPlayer()
    UnitXP_SP3_stepCamera("cameraHorizontalDisplacement", "UXP_CameraHorizontalDisplacement", -0.11);
end

function UnitXP_SP3_raiseCameraHeight()
    UnitXP_SP3_stepCamera("cameraVerticalDisplacement", "UXP_CameraVerticalDisplacement", 0.11);
end

function UnitXP_SP3_lowerCameraHeight()
    UnitXP_SP3_stepCamera("cameraVerticalDisplacement", "UXP_CameraVerticalDisplacement", -0.11);
end

-- A label on the left of a row, wrapped to stay clear of the widget that starts 160 to the right
local function UnitXP_SP3_rowLabel(frame, text)
    local label = frame:CreateFontString(nil, "ARTWORK", "GameFontHighlightSmall");
    label:SetWidth(150);
    label:SetJustifyH("LEFT");
    label:SetText(text);
    label:SetPoint("LEFT", frame, "LEFT", 6, 0);
    return label;
end

-- An edit box that sets its row's CVar when Enter is pressed, and shows the setting again when it loses focus
local function UnitXP_SP3_valueBox(name, frame, row, width, letters)
    local box = CreateFrame("EditBox", name, frame, "InputBoxTemplate");
    box:SetWidth(width);
    box:SetHeight(20);
    box:SetAutoFocus(false);
    box:SetMaxLetters(letters);
    box:SetScript("OnEnterPressed", function()
        PlaySound("igMainMenuContinue");
        SetCVar(row.cvar, this:GetText());
        this:ClearFocus();
        UnitXP_SP3_settingChanged();
    end);
    box:SetScript("OnEditFocusLost", function()
        this:HighlightText(0, 0);
        UnitXP_SP3_settingChanged();
    end);
    UnitXP_SP3_addTooltip(box, row);
    return box;
end

local rowBuilders = {
    header = function(frame, row)
        local title = frame:CreateFontString(nil, "ARTWORK", "GameFontNormal");
        title:SetText(row.label);
        title:SetPoint("BOTTOMLEFT", frame, "BOTTOMLEFT", 0, 6);
    end,
    check = function(frame, row)
        if row.get == nil then
            row.get = function()
                return cvarOn(row.cvar);
            end;
        end
        if row.set == nil then
            row.set = function(on)
                setCVarOn(row.cvar, on);
            end;
        end
        local name = "xpsp3_checkButton_" .. row.key;
        local checkbox = CreateFrame("CheckButton", name, frame, "UICheckButtonTemplate");
        checkbox:SetWidth(26);
        checkbox:SetHeight(26);
        checkbox:SetPoint("LEFT", frame, "LEFT", 0, 0);
        local text = getglobal(name .. "Text");
        text:SetFontObject(GameFontHighlightSmall);
        text:SetText(row.label);
        checkbox:SetScript("OnClick", function()
            if this:GetChecked() then
                PlaySound("igMainMenuOptionCheckBoxOn");
            else
                PlaySound("igMainMenuOptionCheckBoxOff");
            end
            row.set(this:GetChecked() ~= nil);
            UnitXP_SP3_settingChanged();
        end);
        UnitXP_SP3_addTooltip(checkbox, row);
        row.widget = checkbox;
    end,
    slider = function(frame, row)
        UnitXP_SP3_rowLabel(frame, row.label);
        local name = "xpsp3_slider_" .. row.key;
        local slider = CreateFrame("Slider", name, frame, "OptionsSliderTemplate");
        slider:SetWidth(150);
        slider:SetHeight(17);
        slider:SetPoint("TOPLEFT", frame, "TOPLEFT", 160, -4);
        slider:SetMinMaxValues(row.min, row.max);
        local step = row.step;
        if step == nil then
            step = 1;
            for _ = 1, row.decimals do
                step = step / 10;
            end
        end
        slider:SetValueStep(step);
        getglobal(name .. "Text"):SetText("");
        getglobal(name .. "Low"):SetText(row.min);
        getglobal(name .. "High"):SetText(row.max);
        slider:SetScript("OnValueChanged", function()
            if refreshing then
                return;
            end
            local text = UnitXP_SP3_numberText(this:GetValue(), row.decimals);
            row.valueBox:SetText(text);
            if text ~= GetCVar(row.cvar) then
                SetCVar(row.cvar, text);
            end
        end);
        UnitXP_SP3_addTooltip(slider, row);
        row.widget = slider;
        row.valueBox = UnitXP_SP3_valueBox("xpsp3_editBox_" .. row.key, frame, row, 50, 8);
        row.valueBox:SetPoint("TOPLEFT", frame, "TOPLEFT", 325, 0);
    end,
    text = function(frame, row)
        UnitXP_SP3_rowLabel(frame, row.label);
        row.widget = UnitXP_SP3_valueBox("xpsp3_editBox_" .. row.key, frame, row, 150, row.letters);
        row.widget:SetPoint("LEFT", frame, "LEFT", 165, 0);
    end,
    button = function(frame, row)
        local button = CreateFrame("Button", "xpsp3_button_" .. row.key, frame, "GameMenuButtonTemplate");
        button:SetWidth(120);
        button:SetHeight(22);
        button:SetText(row.label);
        button:SetPoint("LEFT", frame, "LEFT", 4, 0);
        button:SetScript("OnClick", function()
            PlaySound("igMainMenuContinue");
            row.click();
        end);
    end,
    note = function(frame, row)
        local note = frame:CreateFontString(nil, "ARTWORK", "GameFontDisableSmall");
        note:SetText(row.label);
        note:SetPoint("LEFT", frame, "LEFT", 6, 0);
    end
};

local function UnitXP_SP3_buildWindow()
    window = CreateFrame("Frame", "xpsp3Frame", UIParent);
    window:SetWidth(440);
    window:SetHeight(500);
    window:SetPoint("CENTER", UIParent, "CENTER", 0, 0);
    window:SetFrameStrata("DIALOG");
    window:SetBackdrop({
        bgFile = "Interface\\DialogFrame\\UI-DialogBox-Background",
        edgeFile = "Interface\\DialogFrame\\UI-DialogBox-Border",
        tile = true,
        tileSize = 32,
        edgeSize = 32,
        insets = {left = 11, right = 12, top = 12, bottom = 11}
    });
    window:EnableMouse(true);
    window:SetMovable(true);
    window:RegisterForDrag("LeftButton");
    window:SetScript("OnDragStart", function()
        this:StartMoving();
    end);
    window:SetScript("OnDragStop", function()
        this:StopMovingOrSizing();
    end);
    -- Escape closes it
    table.insert(UISpecialFrames, "xpsp3Frame");

    local header = window:CreateTexture(nil, "ARTWORK");
    header:SetTexture("Interface\\DialogFrame\\UI-DialogBox-Header");
    header:SetWidth(320);
    header:SetHeight(64);
    header:SetPoint("TOP", window, "TOP", 0, 12);
    local title = window:CreateFontString(nil, "ARTWORK", "GameFontNormal");
    title:SetText("UnitXP Service Pack 3");
    title:SetPoint("TOP", header, "TOP", 0, -14);

    scrollFrame = CreateFrame("ScrollFrame", "xpsp3_scrollFrame", window, "UIPanelScrollFrameTemplate");
    scrollFrame:SetPoint("TOPLEFT", window, "TOPLEFT", 20, -32);
    scrollFrame:SetPoint("BOTTOMRIGHT", window, "BOTTOMRIGHT", -40, 48);
    scrollFrame:EnableMouseWheel(true);
    scrollFrame:SetScript("OnMouseWheel", function()
        local bar = getglobal(this:GetName() .. "ScrollBar");
        bar:SetValue(bar:GetValue() - arg1 * 40);
    end);

    content = CreateFrame("Frame", "xpsp3_content", scrollFrame);
    content:SetWidth(380);
    content:SetHeight(1);
    scrollFrame:SetScrollChild(content);

    for _, section in ipairs(sections) do
        table.insert(rows, {kind = "header", label = section.title});
        for _, row in ipairs(section.rows) do
            table.insert(rows, row);
        end
    end
    for _, row in ipairs(rows) do
        row.frame = CreateFrame("Frame", nil, content);
        row.frame:SetWidth(380);
        row.frame:SetHeight(rowHeights[row.kind]);
        rowBuilders[row.kind](row.frame, row);
    end

    local close = CreateFrame("Button", "xpsp3_buttonCancel_close", window, "GameMenuButtonTemplate");
    close:SetWidth(100);
    close:SetHeight(24);
    close:SetText(T["Close"]);
    close:SetPoint("BOTTOMRIGHT", window, "BOTTOMRIGHT", -16, 16);
    close:SetScript("OnClick", function()
        PlaySound("gsTitleOptionExit");
        window:Hide();
    end);

    window:Hide();
end

local function UnitXP_SP3_toggleFrame()
    if window:IsShown() then
        PlaySound("igMainMenuContinue");
        window:Hide();
    else
        PlaySound("igMainMenuOpen");
        UnitXP_SP3_refreshWindow();
        window:Show();
    end
end

local function UnitXP_SP3_toggleSetting(cvar)
    setCVarOn(cvar, not cvarOn(cvar));
    UnitXP_SP3_settingChanged();
end

function UnitXP_SP3_toggleModernNameplateDistance()
    UnitXP_SP3_toggleSetting("UXP_ModernNameplateDistance");
end

function UnitXP_SP3_togglePrioritizeTargetNameplate()
    UnitXP_SP3_toggleSetting("UXP_PrioritizeTargetNameplate");
end

function UnitXP_SP3_togglePrioritizeMarkedNameplate()
    UnitXP_SP3_toggleSetting("UXP_PrioritizeMarkedNameplate");
end

-- Recording party members from previous PARTY_MEMBERS_CHANGED events so that we can verify if the party just became full
local lastRecordedPartyMembers = 0

local function checkEvent(actionFunction)
    if event == "PARTY_MEMBERS_CHANGED" then
        -- Party full
        if GetNumRaidMembers() == 0 and GetNumPartyMembers() == 4 and lastRecordedPartyMembers ~= 4 then
            actionFunction();
        end
    elseif event == "UPDATE_BATTLEFIELD_STATUS" then
        for i = 1, MAX_BATTLEFIELD_QUEUES do
            local s = GetBattlefieldStatus(i);
            -- Battlefield is ready
            if s == "confirm" then
                actionFunction();
                break
            end
        end
    elseif event == "CHAT_MSG_ADDON" then
        if string.find(arg2, "S2C_OFFER_NEW") or string.find(arg2, "S2C_ROLECHECK_START") or
            string.find(arg2, "S2C_QUEUE_LEFT") then
            -- LFT found group or role check start or somehow player left queue
            actionFunction();
        end
    else
        actionFunction();
    end
end

local function UnitXP_SP3_OnEvent()
    if event == "ADDON_LOADED" and arg1 == "UnitXP_SP3_Addon" then
        UnitXP_SP3_migrateSettings();
        if UnitXP_SP3_Icon == nil then
            UnitXP_SP3_Icon = {
                hide = false
            };
        end
        eventFrame:UnregisterEvent("ADDON_LOADED");
        eventFrame:RegisterEvent("PLAYER_LOGIN");
        return;
    elseif event == "PLAYER_LOGIN" then
        UnitXP_SP3_readSwitches();
        original_CombatText_AddMessage = CombatText_AddMessage;
        CombatText_AddMessage = UnitXP_SP3_detoured_CombatText_AddMessage;

        UnitXP_SP3_Print(string.format(T["UnitXP Service Pack 3 %s is loaded. It was built on %s."],
            UnitXP("version", "tag"), date("%d %b %Y", UnitXP("version", "coffTimeDateStamp"))));

        -- Chat Command
        SLASH_UNITXP1 = "/unitxp";
        SlashCmdList["UNITXP"] = UnitXP_SP3_toggleFrame;

        if UnitAffectingCombat("player") then
            if notifyFlashOn then
                UnitXP_SP3_flashTaskbarIcon();
            end
            if notifySoundOn then
                UnitXP_SP3_playSystemDefaultSound();
            end
        end

        UnitXP_SP3_CreateMinimapButton(UnitXP_SP3_Icon, UnitXP_SP3_toggleFrame, UNITXPSP3TOOLTIP);

        return;
    end

    if isNotifyEvent[event] then
        -- Other addons' messages, many a second in a raid, are not the Looking For Group tool's
        if event == "CHAT_MSG_ADDON" and arg1 ~= (LFT_ADDON_PREFIX or "TW_LFG") then
            return;
        end
        if notifyFlashOn then
            checkEvent(UnitXP_SP3_flashTaskbarIcon);
        end
        if notifySoundOn then
            checkEvent(UnitXP_SP3_playSystemDefaultSound);
        end
        if event == "PARTY_MEMBERS_CHANGED" then
            lastRecordedPartyMembers = GetNumPartyMembers();
        end
    end
end

UnitXP_SP3_buildWindow();
eventFrame:SetScript("OnEvent", UnitXP_SP3_OnEvent);
eventFrame:RegisterEvent("ADDON_LOADED");
