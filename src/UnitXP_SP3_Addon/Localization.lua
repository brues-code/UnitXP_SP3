-- UnitXP SP3 localization
-- pfUI-style source-string keys with per-key fallback to enUS.

UnitXP_SP3_translation = {}

function UnitXP_SP3_GetTranslation()
    local registry = UnitXP_SP3_translation;
    local activeLocale = "enUS";

    if GetLocale ~= nil then
        activeLocale = GetLocale() or activeLocale;
    end

    local active = registry[activeLocale] or registry["enUS"] or {};
    local fallback = registry["enUS"] or {};

    return setmetatable(active, {
        __index = function(_, key)
            local fallbackValue = rawget(fallback, key);
            if fallbackValue ~= nil then
                return fallbackValue;
            end

            return tostring(key);
        end
    });
end
