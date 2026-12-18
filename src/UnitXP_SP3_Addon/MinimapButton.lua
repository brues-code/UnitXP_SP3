--[[
    The minimap button that opens the settings window

    UnitXP_SP3_CreateMinimapButton(state, onClick, tooltipText) makes the button. state is a SavedVariable table:
    state.hide hides the button, and state.minimapPos is its angle around the minimap, in degrees. Dragging the
    button writes minimapPos. UnitXP_SP3_RefreshMinimapButton() shows or hides the button after state.hide changes.
]] --
local button = nil;
local state = nil;

local DEFAULT_POSITION = 225;
local RADIUS = 5; -- How far the button's center is outside the minimap's edge

-- For a minimap shape an addon reports through GetMinimapShape, whether each quadrant (right-bottom, left-bottom,
-- right-top, left-top) is round. In a round quadrant the button follows the circle; in a square one it stops at the
-- corner.
local minimapShapes = {
    ["ROUND"] = {true, true, true, true},
    ["SQUARE"] = {false, false, false, false},
    ["CORNER-TOPLEFT"] = {false, false, false, true},
    ["CORNER-TOPRIGHT"] = {false, false, true, false},
    ["CORNER-BOTTOMLEFT"] = {false, true, false, false},
    ["CORNER-BOTTOMRIGHT"] = {true, false, false, false},
    ["SIDE-LEFT"] = {false, true, false, true},
    ["SIDE-RIGHT"] = {true, false, true, false},
    ["SIDE-TOP"] = {false, false, true, true},
    ["SIDE-BOTTOM"] = {true, true, false, false},
    ["TRICORNER-TOPLEFT"] = {false, true, true, true},
    ["TRICORNER-TOPRIGHT"] = {true, false, true, true},
    ["TRICORNER-BOTTOMLEFT"] = {true, true, false, true},
    ["TRICORNER-BOTTOMRIGHT"] = {true, true, true, false}
};

local function place()
    local angle = math.rad(state.minimapPos or DEFAULT_POSITION);
    local x, y, quadrant = math.cos(angle), math.sin(angle), 1;
    if x < 0 then
        quadrant = quadrant + 1;
    end
    if y > 0 then
        quadrant = quadrant + 2;
    end
    local shape = GetMinimapShape and GetMinimapShape() or "ROUND";
    local round = (minimapShapes[shape] or minimapShapes["ROUND"])[quadrant];
    local w = Minimap:GetWidth() / 2 + RADIUS;
    local h = Minimap:GetHeight() / 2 + RADIUS;
    if round then
        x, y = x * w, y * h;
    else
        x = math.max(-w, math.min(x * (math.sqrt(2) * w - 10), w));
        y = math.max(-h, math.min(y * (math.sqrt(2) * h - 10), h));
    end
    button:ClearAllPoints();
    button:SetPoint("CENTER", Minimap, "CENTER", x, y);
end

-- The icon shrinks a little while the button is not pressed, like the client's own minimap buttons
local function setPressed(pressed)
    local inset = 0.05;
    if pressed then
        inset = 0;
    end
    button.icon:SetTexCoord(inset, 1 - inset, inset, 1 - inset);
end

local function onDragUpdate()
    local mx, my = Minimap:GetCenter();
    local px, py = GetCursorPosition();
    local scale = Minimap:GetEffectiveScale();
    local degrees = math.deg(math.atan2(py / scale - my, px / scale - mx));
    state.minimapPos = degrees - math.floor(degrees / 360) * 360;
    place();
end

function UnitXP_SP3_CreateMinimapButton(savedState, onClick, tooltipText)
    state = savedState;

    button = CreateFrame("Button", "xpsp3MinimapButton", Minimap);
    button:SetFrameStrata("MEDIUM");
    button:SetFrameLevel(8);
    button:SetWidth(31);
    button:SetHeight(31);
    button:EnableMouse(true);
    button:SetMovable(true);
    button:RegisterForClicks("LeftButtonUp", "RightButtonUp");
    button:RegisterForDrag("LeftButton");
    button:SetHighlightTexture("Interface\\Minimap\\UI-Minimap-ZoomButton-Highlight");

    local border = button:CreateTexture(nil, "OVERLAY");
    border:SetWidth(53);
    border:SetHeight(53);
    border:SetTexture("Interface\\Minimap\\MiniMap-TrackingBorder");
    border:SetPoint("TOPLEFT", button, "TOPLEFT", 0, 0);

    local background = button:CreateTexture(nil, "BACKGROUND");
    background:SetWidth(20);
    background:SetHeight(20);
    background:SetTexture("Interface\\Minimap\\UI-Minimap-Background");
    background:SetPoint("TOPLEFT", button, "TOPLEFT", 7, -5);

    button.icon = button:CreateTexture(nil, "ARTWORK");
    button.icon:SetWidth(17);
    button.icon:SetHeight(17);
    button.icon:SetTexture("Interface\\Icons\\INV_Misc_Gem_Pearl_05");
    button.icon:SetPoint("TOPLEFT", button, "TOPLEFT", 7, -6);
    setPressed(false);

    button:SetScript("OnClick", onClick);
    button:SetScript("OnMouseDown", function()
        setPressed(true);
    end);
    button:SetScript("OnMouseUp", function()
        setPressed(false);
    end);
    button:SetScript("OnDragStart", function()
        GameTooltip:Hide();
        this:LockHighlight();
        this:SetScript("OnUpdate", onDragUpdate);
    end);
    button:SetScript("OnDragStop", function()
        this:SetScript("OnUpdate", nil);
        this:UnlockHighlight();
        setPressed(false);
    end);
    button:SetScript("OnEnter", function()
        GameTooltip:SetOwner(this, "ANCHOR_LEFT");
        GameTooltip:SetText(tooltipText);
        GameTooltip:Show();
    end);
    button:SetScript("OnLeave", function()
        GameTooltip:Hide();
    end);

    UnitXP_SP3_RefreshMinimapButton();
end

function UnitXP_SP3_RefreshMinimapButton()
    place();
    if state.hide then
        button:Hide();
    else
        button:Show();
    end
end
