--[[
    UnitXP Service Pack 3 Lua Addon

    By allfox, and the thankful community
]] --
UnitXP_SP3_Addon = nil; -- The SavedVariable of versions before the UXP_ CVars, read once to move its settings into them
UnitXP_SP3_Icon = nil; -- The minimap button's LibDBIcon state, a SavedVariable

local function UnitXP_SP3_Print(msg)
    if not DEFAULT_CHAT_FRAME then
        return;
    end
    DEFAULT_CHAT_FRAME:AddMessage(tostring(msg));
end

-- Bindings
BINDING_HEADER_UNITXPSP3TARGETING = "UnitXP SP3 Targeting Functions";
BINDING_NAME_UNITXPSP3NEARESTENEMY = "Nearest Enemy";
BINDING_NAME_UNITXPSP3FARTHESTINCOMBAT = "Farthest Enemy In Combat";
BINDING_NAME_UNITXPSP3TARGETMOSTHP = "The enemy with most HP";
BINDING_NAME_UNITXPSP3WORLDBOSS = "World Boss";
BINDING_NAME_UNITXPSP3NEXTMARKER = "Next Target Marker";
BINDING_NAME_UNITXPSP3PREVIOUSMARKER = "Previous Target Marker";
BINDING_NAME_UNITXPSP3NEXTENEMY = "Next Enemy";
BINDING_NAME_UNITXPSP3PREVIOUSENEMY = "Previous Enemy";
BINDING_NAME_UNITXPSP3NEXTMELEE = "Next Enemy Prioritizing Melee";
BINDING_NAME_UNITXPSP3PREVIOUSMELEE = "Previous Enemy Prioritizing Melee";
BINDING_HEADER_UNITXPSP3UTILITIES = "UnitXP SP3 Utilities";
BINDING_NAME_UNITXPSP3RAISECAMERA = "Raise Camera";
BINDING_NAME_UNITXPSP3LOWERCAMERA = "Lower Camera";
BINDING_NAME_UNITXPSP3LEFTCAMERA = "Left Camera";
BINDING_NAME_UNITXPSP3RIGHTCAMERA = "Right Camera";
BINDING_NAME_UNITXPSP3RESETCAMERA = "Reset Camera";
BINDING_NAME_UNITXPSP3TOGGLEMODERNNAMEPLATEDISTANCE = "Toggle Proper Nameplates Behavior";
BINDING_NAME_UNITXPSP3TOGGLEPRIORITIZETARGETNAMEPLATE = "Toggle Prioritize Target Nameplate";
BINDING_NAME_UNITXPSP3TOGGLEPRIORITIZEMARKEDNAMEPLATE = "Toggle Prioritize Marked Nameplate";

local UNITXPSP3TOOLTIP = "UnitXP SP3 is running";

local libIcon = LibStub("LibDBIcon-1.0");
local libData = LibStub("LibDataBroker-1.1");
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
    UnitXP_SP3_Print("UnitXP_SP3 floating combat text debug: " .. result);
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

-- Steps a camera offset through its command, which keeps it in its range
local function UnitXP_SP3_stepCamera(command, cvar, step)
    return UnitXP(command, "set", tonumber(GetCVar(cvar)) + step);
end

function UnitXP_SP3_resetCamera()
    UnitXP("cameraHorizontalDisplacement", "set", 0);
    UnitXP("cameraVerticalDisplacement", "set", 0);
    UnitXP("cameraPitch", "set", 0);
    return 0;
end

function UnitXP_SP3_leftPlayer()
    return UnitXP_SP3_stepCamera("cameraHorizontalDisplacement", "UXP_CameraHorizontalDisplacement", 0.11);
end

function UnitXP_SP3_rightPlayer()
    return UnitXP_SP3_stepCamera("cameraHorizontalDisplacement", "UXP_CameraHorizontalDisplacement", -0.11);
end

function UnitXP_SP3_raiseCameraHeight()
    return UnitXP_SP3_stepCamera("cameraVerticalDisplacement", "UXP_CameraVerticalDisplacement", 0.11);
end

function UnitXP_SP3_lowerCameraHeight()
    return UnitXP_SP3_stepCamera("cameraVerticalDisplacement", "UXP_CameraVerticalDisplacement", -0.11);
end

function UnitXP_SP3_cameraPitchUp()
    return UnitXP_SP3_stepCamera("cameraPitch", "UXP_CameraPitch", 0.011);
end

function UnitXP_SP3_cameraPitchDown()
    return UnitXP_SP3_stepCamera("cameraPitch", "UXP_CameraPitch", -0.011);
end

--[[ The settings window

    Each option is a row of a table below, placed at its offset from the window's top left. A checkbox switches its
    CVar, or calls its own get and set; an edit box sets its CVar when Enter is pressed, and a value outside the
    setting's range is refused; a button runs its function. The options marked combatText show only while
    Anti-aliased Combat Text is on.
]]

local checkboxes = {{
    key = "minimapButton", x = 24, y = -30,
    label = "Show Minimap Button",
    tip = "Toggle visibility of the minimap button",
    get = function()
        return not UnitXP_SP3_Icon.hide;
    end,
    set = function(on)
        UnitXP_SP3_Icon.hide = not on;
        libIcon:Refresh("UnitXP SP3 icon", UnitXP_SP3_Icon);
    end
}, {
    key = "modernNameplate", x = 24, y = -70, cvar = "UXP_ModernNameplateDistance",
    label = "Proper Nameplates Occlusion",
    tip = "Nameplates would also check camera's line of sight in addition to distance"
}, {
    key = "prioritizeTargetNameplate", x = 24, y = -100, cvar = "UXP_PrioritizeTargetNameplate",
    label = "Prioritize Target Nameplate",
    tip = "Other nameplates would disappear when a target is selected"
}, {
    key = "prioritizeMarkedNameplate", x = 24, y = -130, cvar = "UXP_PrioritizeMarkedNameplate",
    label = "Prioritize Marked Nameplate",
    tip = "Other nameplates would disappear when some nameplates are raid-marked"
}, {
    key = "nameplateCombatFilter", x = 24, y = -160, cvar = "UXP_NameplateCombatFilter",
    label = "Hide Healthy Nameplates",
    tip = "Aside from prioritized nameplates, only those in-combat/damaged/PvP-flagged nameplates would be shown"
}, {
    key = "hideCritterNameplate", x = 24, y = -190, cvar = "UXP_HideCritterNameplate",
    label = "Hide Critter Nameplates",
    tip = "Aside from prioritized nameplates, only those in-combat critters would have nameplates"
}, {
    key = "showInCombatNameplatesNearPlayer", x = 24, y = -220, cvar = "UXP_ShowInCombatNameplatesNearPlayer",
    label = "Show In-combat Nameplates Nearby",
    tip = "In-combat nameplates in small range would be shown regardless of occlusion"
}, {
    key = "notify_flashTaskbarIcon", x = 24, y = -260, cvar = "UXP_NotifyFlash",
    label = "Taskbar Notification",
    tip = "Flash operating system's taskbar icon when the game requires attention",
    detail = "When the game is in background/minimized"
}, {
    key = "notify_playSystemDefaultSound", x = 24, y = -290, cvar = "UXP_NotifySound",
    label = "System Sound Notification",
    tip = "Play operating system's default sound when the game requires attention",
    detail = "When the game is in background/minimized"
}, {
    key = "perfectScreenshot", x = 24, y = -320, cvar = "UXP_PerfectScreenshot",
    label = "Perfect Screenshot",
    tip = "Generate PNG screenshot",
    detail = "In-game screenshots would be in larger PNG files instead of JPEG files"
}, {
    key = "cameraPinHeight", x = 274, y = -160, cvar = "UXP_CameraPinHeight",
    label = "Pin Camera Height",
    tip = "Camera would keep its height during shapeshifting"
}, {
    key = "cameraOrganicSmooth", x = 274, y = -190, cvar = "UXP_CameraOrganicSmooth",
    label = "Smooth Camera",
    tip = "Camera eases into zoom, height and turns",
    detail = "Unchecked, the camera jumps to them at once"
}, {
    key = "weatherAlwaysClear", x = 274, y = -220, cvar = "UXP_WeatherNoRain",
    label = "Disable Rain",
    tip = "This would fix FPS-drop at the cost of losing raining particles"
}, {
    key = "hideEXPtext", x = 274, y = -250, cvar = "UXP_HideEXPText",
    label = "Hide EXP Text",
    tip = "Don't show that purple message when gaining experience point",
    detail = "Some people don't like it..."
}, {
    key = "combatTextSP3", x = 274, y = -290, cvar = "UXP_CombatText",
    label = "Anti-aliased Combat Text",
    tip = "Alternative style for floating combat text",
    detail = "It requires d3dx9_43.dll which is from DirectX End-User Runtimes",
    set = function(on)
        setCVarOn("UXP_CombatText", on);
        local _, sceneEnabled = UnitXP("combatTextSP3", "debugText");
        if on and sceneEnabled == false then
            UnitXP_SP3_combatTextSP3_debugText();
        end
    end
}, {
    key = "wowStyleCrit", x = 274, y = -385, cvar = "UXP_WowStyleCrit", combatText = true,
    label = "WoW-style Crits",
    tip = "Crits pop up and settle, then float away",
    detail = "Unchecked, they fade in and shake"
}};

local editBoxes = {{
    key = "FPScap", x = 343, y = -30, width = 50, letters = 3, numeric = true, cvar = "UXP_FPSCap",
    tip = "Limit frames-per-second to the specific value",
    detail = "Zero means no limit. Press Enter to confirm"
}, {
    key = "backgroundFPScap", x = 490, y = -30, width = 50, letters = 3, numeric = true, cvar = "UXP_BackgroundFPSCap",
    tip = "Limit background-frames-per-second to the specific value",
    detail = "Zero means no limit. Press Enter to confirm"
}, {
    key = "combatTextSP3_fontSize", x = 343, y = -320, width = 50, letters = 3, numeric = true,
    cvar = "UXP_CombatTextFontSize", combatText = true,
    tip = "Adjust combat text font size",
    detail = "Range from 10 to 100. Press Enter to confirm"
}, {
    key = "combatTextSP3_nameplateHeight", x = 490, y = -320, width = 50, letters = 3, numeric = true,
    cvar = "UXP_CombatTextHeight", combatText = true,
    tip = "Raise or lower combat text on enemies",
    detail = "Range from 0 to 256. Press Enter to confirm"
}, {
    key = "combatTextSP3_fontName", x = 336, y = -355, width = 150, letters = 64, cvar = "UXP_CombatTextFont",
    combatText = true,
    tip = "Change the font of combat text",
    detail = "Input a font name in operating system. Press Enter to confirm"
}};

local labels = {{
    text = "FPS Cap:", x = 274, y = -40
}, {
    text = "Background:", x = 399, y = -40
}, {
    text = "Size:", x = 295, y = -330, combatText = true
}, {
    text = "Elevation:", x = 413, y = -330, combatText = true
}, {
    text = "Font:", x = 295, y = -365, combatText = true
}};

local buttons = {{
    key = "cameraHeight_raise", x = 274, y = -75, text = "Raise Camera", click = UnitXP_SP3_raiseCameraHeight
}, {
    key = "cameraHeight_lower", x = 390, y = -75, text = "Lower Camera", click = UnitXP_SP3_lowerCameraHeight
}, {
    key = "cameraPitch_up", x = 274, y = -105, text = "CamPitch Up", click = UnitXP_SP3_cameraPitchUp
}, {
    key = "cameraPitch_down", x = 390, y = -105, text = "CamPitch Down", click = UnitXP_SP3_cameraPitchDown
}, {
    key = "cameraHorizontalDisplacement_leftPlayer", x = 274, y = -135, text = "Left Player",
    click = UnitXP_SP3_leftPlayer
}, {
    key = "cameraHorizontalDisplacement_rightPlayer", x = 390, y = -135, text = "Right Player",
    click = UnitXP_SP3_rightPlayer
}};

-- The window, made when the addon loads, as skins such as pfUI's expect xpsp3Frame by ADDON_LOADED
local window = nil;
-- The widgets that show only while Anti-aliased Combat Text is on
local combatTextWidgets = {};

local function UnitXP_SP3_showTooltip(widget, anchor, option)
    GameTooltip:SetOwner(widget, anchor);
    GameTooltip:SetText(option.tip);
    if option.detail then
        GameTooltip:AddLine(option.detail, 1, 1, 1);
    end
    GameTooltip:Show();
end

-- Shows every setting in the window as it holds now
local function UnitXP_SP3_refreshWindow()
    for _, option in ipairs(checkboxes) do
        option.widget:SetChecked(option.get());
    end
    for _, option in ipairs(editBoxes) do
        option.widget:SetText(GetCVar(option.cvar));
    end
    for _, widget in ipairs(combatTextWidgets) do
        if combatTextOn then
            widget:Show();
        else
            widget:Hide();
        end
    end
end

-- Reads the switches again after a setting changed, and shows it
local function UnitXP_SP3_settingChanged()
    UnitXP_SP3_readSwitches();
    UnitXP_SP3_refreshWindow();
end

local function UnitXP_SP3_place(widget, x, y, option)
    widget:SetPoint("TOPLEFT", window, "TOPLEFT", x, y);
    if option.combatText then
        table.insert(combatTextWidgets, widget);
    end
end

local function UnitXP_SP3_buildWindow()
    window = CreateFrame("Frame", "xpsp3Frame", UIParent);
    window:SetWidth(550);
    window:SetHeight(490);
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

    local footer = window:CreateFontString(nil, "ARTWORK", "GameFontNormal");
    footer:SetText("Targeting functions could be accessed via Key Bindings Menu");
    footer:SetPoint("TOP", window, "TOP", 0, -430);

    for _, option in ipairs(labels) do
        local label = window:CreateFontString(nil, "ARTWORK", "GameFontNormal");
        label:SetText(option.text);
        UnitXP_SP3_place(label, option.x, option.y, option);
    end

    for _, option in ipairs(checkboxes) do
        local opt = option;
        if opt.get == nil then
            opt.get = function()
                return cvarOn(opt.cvar);
            end;
        end
        if opt.set == nil then
            opt.set = function(on)
                setCVarOn(opt.cvar, on);
            end;
        end
        local name = "xpsp3_checkButton_" .. opt.key;
        local checkbox = CreateFrame("CheckButton", name, window, "UICheckButtonTemplate");
        getglobal(name .. "Text"):SetText(opt.label);
        checkbox:SetScript("OnClick", function()
            if this:GetChecked() then
                PlaySound("igMainMenuOptionCheckBoxOn");
            else
                PlaySound("igMainMenuOptionCheckBoxOff");
            end
            opt.set(this:GetChecked());
            UnitXP_SP3_settingChanged();
        end);
        checkbox:SetScript("OnEnter", function()
            UnitXP_SP3_showTooltip(this, "ANCHOR_RIGHT", opt);
        end);
        checkbox:SetScript("OnLeave", function()
            GameTooltip:Hide();
        end);
        opt.widget = checkbox;
        UnitXP_SP3_place(checkbox, opt.x, opt.y, opt);
    end

    for _, option in ipairs(editBoxes) do
        local opt = option;
        local editBox = CreateFrame("EditBox", "xpsp3_editBox_" .. opt.key, window, "InputBoxTemplate");
        editBox:SetWidth(opt.width);
        editBox:SetHeight(32);
        editBox:SetAutoFocus(false);
        editBox:SetMaxLetters(opt.letters);
        editBox:SetNumeric(opt.numeric == true);
        editBox:SetScript("OnEnterPressed", function()
            PlaySound("igMainMenuContinue");
            SetCVar(opt.cvar, this:GetText());
            this:ClearFocus();
            UnitXP_SP3_settingChanged();
        end);
        editBox:SetScript("OnEditFocusGained", function()
            UnitXP_SP3_showTooltip(this, "ANCHOR_LEFT", opt);
        end);
        editBox:SetScript("OnEditFocusLost", function()
            this:HighlightText(0, 0);
            GameTooltip:Hide();
        end);
        opt.widget = editBox;
        UnitXP_SP3_place(editBox, opt.x, opt.y, opt);
    end

    for _, option in ipairs(buttons) do
        local opt = option;
        local button = CreateFrame("Button", "xpsp3_button_" .. opt.key, window, "GameMenuButtonTemplate");
        button:SetWidth(110);
        button:SetHeight(24);
        button:SetText(opt.text);
        button:SetScript("OnClick", function()
            PlaySound("igMainMenuContinue");
            opt.click();
        end);
        UnitXP_SP3_place(button, opt.x, opt.y, opt);
    end

    local close = CreateFrame("Button", "xpsp3_buttonCancel_close", window, "GameMenuButtonTemplate");
    close:SetWidth(100);
    close:SetHeight(24);
    close:SetText("Close");
    close:SetPoint("BOTTOMRIGHT", window, "BOTTOMRIGHT", -15, 15);
    close:SetScript("OnClick", function()
        PlaySound("gsTitleOptionExit");
        window:Hide();
    end);

    local reset = CreateFrame("Button", "xpsp3_buttonCancel_resetCamera", window, "GameMenuButtonTemplate");
    reset:SetWidth(100);
    reset:SetHeight(24);
    reset:SetText("Reset Camera");
    reset:SetPoint("BOTTOMRIGHT", window, "BOTTOMRIGHT", -115, 15);
    reset:SetScript("OnClick", function()
        PlaySound("gsTitleOptionExit");
        UnitXP_SP3_resetCamera();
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

        UnitXP_SP3_Print("UnitXP Service Pack 3 " .. UnitXP("version", "tag") .. " is loaded. It was built on " .. date("%d %b %Y", UnitXP("version", "coffTimeDateStamp")) .. ".");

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

        local iconData = libData:NewDataObject("UnitXP SP3 icon data", {
            OnClick = UnitXP_SP3_toggleFrame,
            OnTooltipShow = function(tooltip)
                tooltip:SetText(UNITXPSP3TOOLTIP);
            end,
            icon = "Interface\\Icons\\INV_Misc_Gem_Pearl_05"
        });

        libIcon:Register("UnitXP SP3 icon", iconData, UnitXP_SP3_Icon);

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
