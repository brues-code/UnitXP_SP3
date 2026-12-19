#include <unordered_map>

#include "worldTextSpell.h"
#include "hooks.h"

// SpellRec, a record of Spell.dbc: the school at +4, 0 physical, then holy, fire, nature, frost, shadow and arcane;
// the SpellIcon.dbc id at +0x1d4
static uint32_t spellSchool(uint32_t spell) {
    return *reinterpret_cast<const uint32_t*>(spell + 4);
}

static uint32_t spellIconID(uint32_t spell) {
    return *reinterpret_cast<const uint32_t*>(spell + 0x1d4);
}

// The spell record of the text the client is making, held while one of the two hooks below runs
static uint32_t currentSpell = 0;

uint32_t worldTextSpell_current() {
    return currentSpell;
}

// CGUnit_C::ShowDamageNumber 0x6128b0: void __thiscall (CGUnit_C* this, const uint64_t* attacker, int damage,
// const SpellRec* spell, bool crit), the crit in the low byte of its argument. The spell damage message, the periodic
// aura message and the melee swing call it, the swing without a spell.
typedef void(__fastcall* SHOWDAMAGENUMBER)(uint32_t self, void* edx, const uint64_t* attacker, int damage, uint32_t spell, uint32_t crit);
static SHOWDAMAGENUMBER p_original_showDamageNumber = NULL;
static void __fastcall detoured_showDamageNumber(uint32_t self, void* edx, const uint64_t* attacker, int damage, uint32_t spell, uint32_t crit) {
    currentSpell = spell;
    p_original_showDamageNumber(self, edx, attacker, damage, spell, crit);
    currentSpell = 0;
}

// CGUnit_C::ShowMissWord 0x607140: void __thiscall (CGUnit_C* this, const uint64_t* attacker, uint32_t kind,
// const SpellRec* spell), for a miss, a dodge, a resist, an immunity and the others
typedef void(__fastcall* SHOWMISSWORD)(uint32_t self, void* edx, const uint64_t* attacker, uint32_t kind, uint32_t spell);
static SHOWMISSWORD p_original_showMissWord = NULL;
static void __fastcall detoured_showMissWord(uint32_t self, void* edx, const uint64_t* attacker, uint32_t kind, uint32_t spell) {
    currentSpell = spell;
    p_original_showMissWord(self, edx, attacker, kind, spell);
    currentSpell = 0;
}

// The colours of the magic schools, holy to arcane, as the combat log of later clients paints them
static const uint32_t schoolColors[] = {
    0xffffe680, // holy
    0xffff8000, // fire
    0xff4dff4d, // nature
    0xff80ffff, // frost
    0xff8080ff, // shadow
    0xffff80ff, // arcane
};

bool worldTextSpell_schoolColor(uint32_t spell, uint32_t& argb) {
    if (spell == 0) {
        return false;
    }
    const uint32_t school = spellSchool(spell);
    if (school < 1 || school > sizeof schoolColors / sizeof schoolColors[0]) {
        return false;
    }
    argb = schoolColors[school - 1];
    return true;
}

// The file path of a SpellIcon.dbc record, as GetBookSpellIconPath 0x4b3f50 finds it: s_spellIconStore 0xc0d7e4 has
// the records at [2] and the largest id at [3], and a record has its path at +4. Null for none.
static const char* iconPath(uint32_t iconID) {
    const uint32_t* store = reinterpret_cast<const uint32_t*>(0xc0d7e4);
    const int32_t id = static_cast<int32_t>(iconID);
    if (id < 0 || id > static_cast<int32_t>(store[3])) {
        return NULL;
    }
    const uint32_t record = reinterpret_cast<const uint32_t*>(store[2])[id];
    return record == 0 ? NULL : *reinterpret_cast<const char* const*>(record + 4);
}

// CStatus, which collects the errors of a call; vftable 0x7ffa10. The client makes it empty on the stack: its list of
// lines links at +8 of each line, and the list's head points to itself and its tail is the head's address marked
// with bit 0. Its worst severity above 1 is an error.
struct CStatus {
    const void* vftable;
    uint32_t linkOffset;
    void* head;
    uintptr_t tail;
    int32_t worst;
};

// CGxTexFlags::CGxTexFlags 0x58a980: packs filter, wrap and anisotropy into the flags word at this
typedef void*(__thiscall* CGXTEXFLAGS)(uint32_t* self, uint32_t filter, uint32_t wrapU, uint32_t wrapV, uint32_t b5, uint32_t b6, uint32_t b7, uint32_t anisotropy, uint32_t b8);
// TextureCreate 0x449d90: the texture of a BLP or TGA file, from the client's cache by name and flags or loaded, with
// a reference for the caller; the solid green texture, and an error in the status, when the file does not load
typedef void*(__fastcall* TEXTURECREATE)(const char* name, CStatus* status, uint32_t flags, uint32_t force, uint32_t fileFlag);
// HandleClose 0x41aed0: drops a reference to a texture
typedef void(__fastcall* HANDLECLOSE)(void* handle);
// CStatus::~CStatus 0x419e30: frees the status's lines
typedef void(__fastcall* CSTATUSDESTRUCT)(CStatus* status);

// Loads a texture file as WorldTextInitialize 0x6c8470 loads the rank badges; null when it does not load
static void* loadTexture(const char* path) {
    CStatus status = { reinterpret_cast<const void*>(0x7ffa10), 8, NULL, 0, 0 };
    status.head = &status.head;
    status.tail = reinterpret_cast<uintptr_t>(&status.head) | 1;

    uint32_t flags = 0;
    reinterpret_cast<CGXTEXFLAGS>(0x58a980)(&flags, 1, 0, 0, 0, 0, 0, 1, 0);
    void* texture = reinterpret_cast<TEXTURECREATE>(0x449d90)(path, &status, flags, 1, 0);
    if (texture != NULL && status.worst > 1) {
        reinterpret_cast<HANDLECLOSE>(0x41aed0)(texture);
        texture = NULL;
    }
    reinterpret_cast<CSTATUSDESTRUCT>(0x419e30)(&status);
    return texture;
}

// Each icon's texture by its id, null for one that did not load. The references are kept for the session, so a text
// holds its icon's texture without one of its own.
static std::unordered_map<uint32_t, void*> iconTextures{};

worldText::Icon worldTextSpell_icon(uint32_t spell) {
    if (spell == 0) {
        return {};
    }
    const uint32_t iconID = spellIconID(spell);
    auto it = iconTextures.find(iconID);
    if (it == iconTextures.end()) {
        const char* path = iconPath(iconID);
        it = iconTextures.emplace(iconID, path != NULL && *path != '\0' ? loadTexture(path) : NULL).first;
    }
    // The icon art has a bevel at its edge, which the inset cuts away
    return { it->second, 0.08f };
}

static const HookRegistration hooks[] = {
    { "CGUnit_C::ShowDamageNumber", 0x6128b0, &detoured_showDamageNumber, &p_original_showDamageNumber },
    { "CGUnit_C::ShowMissWord", 0x607140, &detoured_showMissWord, &p_original_showMissWord },
};
