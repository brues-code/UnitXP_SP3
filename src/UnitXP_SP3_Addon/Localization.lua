-- UnitXP SP3 localization
-- The English text is the key. A locale's table gives its translations; a key it does not translate shows as is.

UnitXP_SP3_translation = {}

function UnitXP_SP3_GetTranslation()
    local active = UnitXP_SP3_translation[GetLocale()] or {};

    return setmetatable(active, {
        __index = function(_, key)
            return key;
        end
    });
end
