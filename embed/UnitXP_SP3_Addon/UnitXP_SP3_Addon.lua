--[[
    UnitXP Service Pack 3 Lua Addon

    By allfox, and the thankful community
]] --
UnitXP_SP3_Addon = nil; -- The SavedVariable of versions before the UXP_ CVars, read once to move its settings into them
UnitXP_SP3_Icon = nil; -- It's a SavedVariable, not local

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

-- The switches each combat text and each notification event reads, kept from their CVars whenever the window
-- shows them again (UnitXP_SP3_refreshWindow)
local combatTextOn = false;
local notifyFlashOn = false;
local notifySoundOn = false;

local function UnitXP_SP3_toggleFrame()
    if xpsp3Frame:IsShown() then
        PlaySound("igMainMenuContinue");
        xpsp3Frame:Hide();
    else
        PlaySound("igMainMenuOpen");
        xpsp3Frame:Show();
    end
end

function UnitXP_SP3_OnLoad()
    xpsp3Frame:RegisterEvent("ADDON_LOADED");
end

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

-- Each checkbox, by its name after xpsp3_checkButton_, and the CVar it switches
local checkboxSettings = {
    modernNameplate = "UXP_ModernNameplateDistance",
    prioritizeTargetNameplate = "UXP_PrioritizeTargetNameplate",
    prioritizeMarkedNameplate = "UXP_PrioritizeMarkedNameplate",
    nameplateCombatFilter = "UXP_NameplateCombatFilter",
    hideCritterNameplate = "UXP_HideCritterNameplate",
    showInCombatNameplatesNearPlayer = "UXP_ShowInCombatNameplatesNearPlayer",
    notify_flashTaskbarIcon = "UXP_NotifyFlash",
    notify_playSystemDefaultSound = "UXP_NotifySound",
    perfectScreenshot = "UXP_PerfectScreenshot",
    cameraPinHeight = "UXP_CameraPinHeight",
    cameraOrganicSmooth = "UXP_CameraOrganicSmooth",
    weatherAlwaysClear = "UXP_WeatherNoRain",
    hideEXPtext = "UXP_HideEXPText",
    combatTextSP3 = "UXP_CombatText",
    wowStyleCrit = "UXP_WowStyleCrit"
};

-- Each edit box, by its name after xpsp3_editBox_, and the CVar it sets
local editBoxSettings = {
    FPScap = "UXP_FPSCap",
    backgroundFPScap = "UXP_BackgroundFPSCap",
    combatTextSP3_fontSize = "UXP_CombatTextFontSize",
    combatTextSP3_nameplateHeight = "UXP_CombatTextHeight",
    combatTextSP3_fontName = "UXP_CombatTextFont"
};

-- The options shown only while Anti-aliased Combat Text is on
local combatTextWidgets = {"xpsp3_editBox_combatTextSP3_fontSize", "xpsp3_editBox_combatTextSP3_nameplateHeight",
                           "xpsp3_editBox_combatTextSP3_fontName", "xpsp3_fontString_combatTextSP3_fontSize",
                           "xpsp3_fontString_combatTextSP3_nameplateHeight", "xpsp3_fontString_combatTextSP3_fontName",
                           "xpsp3_checkButton_wowStyleCrit"};

-- The events the taskbar flash and the sound notify on
local notifyEvents = {"PLAYER_REGEN_DISABLED", "CHAT_MSG_WHISPER", "CHAT_MSG_RAID_WARNING", "TRADE_SHOW",
                      "PARTY_INVITE_REQUEST", "READY_CHECK", "GUILD_INVITE_REQUEST", "UPDATE_BATTLEFIELD_STATUS",
                      "PARTY_MEMBERS_CHANGED", "CHAT_MSG_ADDON" -- For LFT
};
local isNotifyEvent = {};
for _, ev in ipairs(notifyEvents) do
    isNotifyEvent[ev] = true;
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

local function UnitXP_SP3_registerNotifyEvents()
    local on = notifyFlashOn or notifySoundOn;
    for _, ev in ipairs(notifyEvents) do
        if on then
            xpsp3Frame:RegisterEvent(ev);
        else
            xpsp3Frame:UnregisterEvent(ev);
        end
    end
end

-- Shows every setting in the window as its CVar holds it
local function UnitXP_SP3_refreshWindow()
    combatTextOn = cvarOn("UXP_CombatText");
    notifyFlashOn = cvarOn("UXP_NotifyFlash");
    notifySoundOn = cvarOn("UXP_NotifySound");

    xpsp3_checkButton_minimapButton:SetChecked(not UnitXP_SP3_Icon.hide);

    for key, cvar in pairs(checkboxSettings) do
        getglobal("xpsp3_checkButton_" .. key):SetChecked(cvarOn(cvar));
    end
    for key, cvar in pairs(editBoxSettings) do
        getglobal("xpsp3_editBox_" .. key):SetText(GetCVar(cvar));
    end

    for _, name in ipairs(combatTextWidgets) do
        if combatTextOn then
            getglobal(name):Show();
        else
            getglobal(name):Hide();
        end
    end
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

function UnitXP_SP3_UI_OnClick(widget)
    if widget == nil or string.find(widget:GetName(), "xpsp3") == nil then
        return
    end
    local name = widget:GetName();

    for key in pairs(editBoxSettings) do
        getglobal("xpsp3_editBox_" .. key):ClearFocus();
    end

    -- A value outside its setting's range is refused, and the box shows the setting again
    local _, _, editBox = string.find(name, "^xpsp3_editBox_(.+)$");
    if editBox and editBoxSettings[editBox] then
        PlaySound("igMainMenuContinue");
        if editBox == "combatTextSP3_fontName" then
            SetCVar(editBoxSettings[editBox], widget:GetText());
        else
            SetCVar(editBoxSettings[editBox], tostring(widget:GetNumber()));
        end
    end

    if string.find(name, "_button_") then
        PlaySound("igMainMenuContinue");
        if string.find(name, "_cameraHeight_raise") then
            UnitXP_SP3_raiseCameraHeight();
        end
        if string.find(name, "_cameraHeight_lower") then
            UnitXP_SP3_lowerCameraHeight();
        end
        if string.find(name, "_cameraPitch_up") then
            UnitXP_SP3_cameraPitchUp();
        end
        if string.find(name, "_cameraPitch_down") then
            UnitXP_SP3_cameraPitchDown();
        end
        if string.find(name, "_cameraHorizontalDisplacement_leftPlayer") then
            UnitXP_SP3_leftPlayer();
        end
        if string.find(name, "_cameraHorizontalDisplacement_rightPlayer") then
            UnitXP_SP3_rightPlayer();
        end
    end

    if string.find(name, "_buttonCancel_") then
        PlaySound("gsTitleOptionExit");
        if string.find(name, "_close") then
            xpsp3Frame:Hide();
        end
        if string.find(name, "_resetCamera") then
            UnitXP_SP3_resetCamera();
        end
    end

    local _, _, checkbox = string.find(name, "^xpsp3_checkButton_(.+)$");
    if checkbox then
        if widget:GetChecked() then
            PlaySound("igMainMenuOptionCheckBoxOn");
        else
            PlaySound("igMainMenuOptionCheckBoxOff");
        end

        if checkbox == "minimapButton" then
            UnitXP_SP3_Icon.hide = not widget:GetChecked();
            libIcon:Refresh("UnitXP SP3 icon", UnitXP_SP3_Icon);
        elseif checkboxSettings[checkbox] then
            setCVarOn(checkboxSettings[checkbox], widget:GetChecked());
        end

        if checkbox == "combatTextSP3" and widget:GetChecked() then
            local _, sceneEnabled = UnitXP("combatTextSP3", "debugText");
            if sceneEnabled == false then
                UnitXP_SP3_combatTextSP3_debugText();
            end
        end
    end

    UnitXP_SP3_refreshWindow();
    UnitXP_SP3_registerNotifyEvents();
end

local function UnitXP_SP3_toggleSetting(cvar)
    setCVarOn(cvar, not cvarOn(cvar));
    UnitXP_SP3_refreshWindow();
    UnitXP_SP3_registerNotifyEvents();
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
        if arg1 == (LFT_ADDON_PREFIX or "TW_LFG") then
            if string.find(arg2, "S2C_OFFER_NEW") or string.find(arg2, "S2C_ROLECHECK_START") or
                string.find(arg2, "S2C_QUEUE_LEFT") then
                -- LFT found group or role check start or somehow player left queue
                actionFunction();
            end
        end
    else
        actionFunction();
    end
end

function UnitXP_SP3_OnEvent(event)
    if event == "ADDON_LOADED" and arg1 == "UnitXP_SP3_Addon" then
        UnitXP_SP3_migrateSettings();
        if UnitXP_SP3_Icon == nil then
            UnitXP_SP3_Icon = {
                hide = false
            };
        end
        xpsp3Frame:UnregisterEvent("ADDON_LOADED");
        xpsp3Frame:RegisterEvent("PLAYER_LOGIN");
        return;
    elseif event == "PLAYER_LOGIN" then
        UnitXP_SP3_refreshWindow();
        UnitXP_SP3_registerNotifyEvents();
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
