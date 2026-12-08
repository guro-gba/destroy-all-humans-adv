// Duel Days '98 - card database types (shared by the GBA build, the host
// simulator and the generated card_db.cpp).
#ifndef DD_CARDDB_H
#define DD_CARDDB_H

#include <stdint.h>

namespace dd
{

// Colors
enum : uint8_t { CW = 1, CU = 2, CB = 4, CR = 8, CG = 16 };

// Mana indices: W U B R G C(generic/colorless)
enum : uint8_t { MW = 0, MU = 1, MB = 2, MR = 3, MG = 4, MC = 5, MANA_TYPES = 6 };

// Card types (bitmask)
enum : uint16_t
{
    TY_LAND = 1, TY_CREATURE = 2, TY_ARTIFACT = 4, TY_ENCHANTMENT = 8,
    TY_INSTANT = 16, TY_SORCERY = 32, TY_AURA = 64, TY_LEGENDARY = 128,
    TY_BASIC = 256, TY_WORLD = 512, TY_SNOW = 1024, TY_WALL = 2048,
    TY_PERMANENT = TY_LAND | TY_CREATURE | TY_ARTIFACT | TY_ENCHANTMENT
};

// Basic land subtypes
enum : uint8_t { LS_PLAINS = 1, LS_ISLAND = 2, LS_SWAMP = 4, LS_MOUNTAIN = 8, LS_FOREST = 16 };

// Keywords / static creature properties
enum : uint32_t
{
    KW_FLYING = 1u << 0, KW_FIRST_STRIKE = 1u << 1, KW_TRAMPLE = 1u << 2,
    KW_HASTE = 1u << 3, KW_VIGILANCE = 1u << 4, KW_DEFENDER = 1u << 5,
    KW_REACH = 1u << 6, KW_SHADOW = 1u << 7, KW_FEAR = 1u << 8,
    KW_PLAINSWALK = 1u << 9, KW_ISLANDWALK = 1u << 10, KW_SWAMPWALK = 1u << 11,
    KW_MOUNTAINWALK = 1u << 12, KW_FORESTWALK = 1u << 13,
    KW_PRO_W = 1u << 14, KW_PRO_U = 1u << 15, KW_PRO_B = 1u << 16,
    KW_PRO_R = 1u << 17, KW_PRO_G = 1u << 18,
    KW_SHROUD = 1u << 19, KW_UNBLOCKABLE = 1u << 20, KW_CANT_BLOCK = 1u << 21,
    KW_MUST_ATTACK = 1u << 22, KW_NO_UNTAP = 1u << 23, KW_CANT_ATTACK = 1u << 24,
    KW_BLOCK_FLYERS_ONLY = 1u << 25, KW_LIFELINK = 1u << 26,
    KW_MAX_ONE_BLOCKER = 1u << 27, KW_FLANKING = 1u << 28, KW_DOUBLE_STRIKE = 1u << 29,
    KW_CANT_BE_BLOCKED_BY_WALLS = 1u << 30, KW_PRO_ARTIFACT = 1u << 31
};

// Mana cost: n[MW..MG] colored pips, n[MC] generic, x = number of {X}
struct Mana
{
    uint8_t n[MANA_TYPES];
    uint8_t x;
};

// Filters for targets and mass effects
enum : uint8_t { CTRL_ANY = 0, CTRL_YOU = 1, CTRL_OPP = 2 };

enum : uint16_t
{
    F_FLYING = 1, F_NONFLYING = 2, F_TAPPED = 4, F_UNTAPPED = 8,
    F_ATTACKING = 16, F_BLOCKING = 32, F_ATK_OR_BLK = 64, F_OTHER = 128,
    F_NONBASIC = 256, F_NONTOKEN = 512, F_COLORLESS = 1024, F_WALL = 2048,
    F_NONWALL = 4096, F_MULTICOLOR = 8192, F_BLOCKED = 16384
};

struct Filter
{
    uint16_t types_any;   // object must have one of these types (0 = any)
    uint16_t types_not;   // object must have none of these
    uint8_t colors_any;   // must be one of these colors (0 = any)
    uint8_t colors_not;   // must not be any of these colors
    uint8_t ctrl;         // CTRL_*
    uint8_t land_sub;     // must have one of these basic land types
    uint16_t flags;       // F_*
    int8_t max_power;     // -1 = no limit
    int8_t min_power;     // -1 = no limit
    uint8_t subtype;      // index in g_subtypes (0 = none)
    int8_t max_cmc;       // -1 = no limit
};

// Target kinds
enum : uint8_t
{
    TG_NONE = 0, TG_PERM, TG_PLAYER, TG_ANY, TG_SPELL, TG_GY_YOURS, TG_GY_ANY,
    TG_OPPONENT, TG_CREATURE_OR_PLAYER = TG_ANY
};

struct Target
{
    uint8_t kind;
    uint8_t filter;
};

// Object references used by effects
enum : uint8_t
{
    R_T0 = 0, R_T1, R_SELF, R_YOU, R_EACH_OPP, R_EACH_PLAYER, R_ATTACHED,
    R_T0_CONTROLLER, R_TRIGGER_PLAYER, R_TRIGGER_OBJ, R_ACTIVE_PLAYER, R_T0_OWNER
};

// Special amounts
enum : int8_t { V_X = -100, V_HALF_X = -101, V_TRIGGER_AMOUNT = -102, V_COUNT_FILTER = -103,
                V_T0_POWER = -104, V_T0_CMC = -105, V_HAND_SIZE = -106 };

// Effect ops
enum : uint8_t
{
    OP_NONE = 0,
    OP_DAMAGE,          // ref, a
    OP_DAMAGE_ALL,      // filter creatures, a; flags bit0 = also each player
    OP_DESTROY,         // ref, b = can't regenerate
    OP_DESTROY_ALL,     // filter, b = can't regenerate
    OP_EXILE,           // ref
    OP_BOUNCE,          // ref (to owner's hand)
    OP_BOUNCE_ALL,      // filter
    OP_TAP,             // ref
    OP_UNTAP,           // ref
    OP_TAP_ALL,         // filter
    OP_UNTAP_ALL,       // filter
    OP_DRAW,            // ref player, a
    OP_DISCARD,         // ref player, a, b = random
    OP_DISCARD_HAND,    // ref player
    OP_GAIN_LIFE,       // ref player, a
    OP_LOSE_LIFE,       // ref player, a
    OP_PUMP,            // ref, a/b until end of turn
    OP_PUMP_ALL,        // filter, a/b until end of turn
    OP_GRANT,           // ref, kw until end of turn
    OP_GRANT_ALL,       // filter, kw until end of turn
    OP_COUNTER,         // ref spell
    OP_COUNTER_UNLESS,  // ref spell, a = generic mana to pay
    OP_ADD_MANA,        // a = color mask choices (0 = colorless), b = amount
    OP_TOKEN,           // c = token card index, a = amount
    OP_REGEN,           // ref
    OP_GY_TO_HAND,      // ref (card in graveyard)
    OP_REANIMATE,       // ref (card in graveyard) to battlefield under your control
    OP_SEARCH,          // filter, b: 0 hand, 1 battlefield, 2 battlefield tapped, 3 top of library
    OP_MILL,            // ref player, a
    OP_FOG,             // prevent all combat damage this turn
    OP_PREVENT,         // ref, a
    OP_COUNTERS,        // ref, a (+1/+1 counters; negative = -1/-1)
    OP_SAC_PERM,        // ref player sacrifices a permanent matching filter
    OP_SAC_SELF,
    OP_DELAYED_DRAW,    // draw a card at the beginning of the next turn's upkeep
    OP_PAY_OR_SAC,      // upkeep: sacrifice self unless pay ability cost (flags bit0 = cumulative)
    OP_LOOK_HAND,       // reveal (no-op for gameplay)
    OP_SHUFFLE_SELF_INTO_LIB,
    OP_GAIN_CONTROL,    // ref permanent, permanently
    OP_CANT_BLOCK,      // ref creature can't block this turn
    OP_SET_PT,          // ref: base P/T becomes a/b until end of turn
    OP_DAMAGE_SELF_CTRL,// self deals a damage to you
    OP_PUT_IN_HAND_TOP, // look at top a, put one into hand, rest bottom (simplified: draw best)
    OP_PROLIFERATE_UNUSED,
    OP_LIFE_SET_RANDOM_UNUSED,
    OP_EXTRA_TURN_UNUSED,
    OP_RETURN_ALL_GY_UNUSED,
    // statics
    S_PUMP_ATTACHED,    // a/b, kw
    S_ANTHEM,           // filter, a/b, kw
    S_CONTROL_ATTACHED,
    S_SELF_PUMP_PER,    // self gets +a/+b for each permanent matching filter
    S_LOSE_KW_ATTACHED, // enchanted creature loses kw
    OP_COUNT
};

struct Effect
{
    uint8_t op;
    uint8_t ref;
    int8_t a;
    int8_t b;
    uint8_t filter;
    uint8_t flags;
    int16_t c;
    uint32_t kw;
};

// Ability kinds
enum : uint8_t { AK_SPELL = 0, AK_ACTIVATED, AK_MANA, AK_TRIGGERED, AK_STATIC };

// Triggers
enum : uint8_t
{
    TR_NONE = 0, TR_ETB, TR_DIES, TR_UPKEEP, TR_ANY_UPKEEP, TR_END_STEP, TR_ATTACKS,
    TR_BLOCKS, TR_BECOMES_BLOCKED, TR_DMG_PLAYER, TR_COMBAT_DMG_PLAYER, TR_LTB,
    TR_CREATURE_DIES, TR_CAST, TR_ATTACKS_OR_BLOCKS, TR_ENCHANTED_UPKEEP, TR_DRAW_STEP,
    TR_OPP_CASTS, TR_LAND_ENTERS, TR_ATTACHED_DIES
};

// Ability flags
enum : uint16_t
{
    AF_OPTIONAL = 1, AF_ONCE_PER_TURN = 2, AF_SORCERY_SPEED = 4, AF_FROM_HAND = 8,
    AF_UPKEEP_ONLY = 16, AF_MODAL = 32, AF_ADDL_SAC_CREATURE = 64, AF_BUYBACK = 128,
    AF_COMBAT_ONLY = 256, AF_ATTACK_STEP_ONLY = 512, AF_BLOCK_STEP_ONLY = 1024,
    AF_OPP_TURN_ONLY = 2048, AF_YOUR_TURN_ONLY = 4096
};

// Cost flags
enum : uint8_t
{
    CF_TAP = 1, CF_SAC_SELF = 2, CF_SAC_OTHER = 4, CF_DISCARD = 8, CF_DISCARD_SELF = 16,
    CF_UNTAP_SYM = 32, CF_RETURN_SELF = 64, CF_EXILE_SELF_FROM_GY = 128
};

struct Ability
{
    uint8_t kind;
    uint8_t trigger;
    uint16_t flags;
    Mana cost;
    uint8_t cost_flags;
    uint8_t cost_life;
    uint8_t cost_filter;   // for CF_SAC_OTHER / trigger filter
    uint8_t ntgt;
    Target tgt[2];
    uint16_t eff_start;
    uint8_t eff_count;
    uint8_t pad;
};

// Card flags
enum : uint16_t
{
    CDF_PLAYABLE = 1, CDF_ETB_TAPPED = 2, CDF_TOKEN = 4, CDF_MODAL = 8,
    CDF_ETB_X_COUNTERS = 16, CDF_ANTE = 32, CDF_STAR_PT = 64, CDF_BUYBACK = 128,
    CDF_ECHO = 256, CDF_ADDL_SAC_CREATURE = 512, CDF_FLASH = 1024,
    CDF_ATTACK_NEEDS_ISLAND = 2048, CDF_SAC_NO_ISLANDS = 4096, CDF_X_LIFE_UNUSED = 8192
};

enum : uint8_t { RAR_COMMON = 0, RAR_UNCOMMON, RAR_RARE, RAR_SPECIAL };

struct CardDef
{
    const char* name;
    const char* type_line;
    const char* text;
    Mana cost;
    uint8_t cmc;
    uint8_t colors;
    uint16_t types;
    uint8_t land_sub;
    int8_t power;
    int8_t toughness;
    uint8_t etb_counters;
    uint32_t kw;
    uint16_t ab_start;
    uint8_t ab_count;
    uint8_t rarity;
    uint16_t flags;
    uint8_t set;
    uint8_t art;
    Mana buyback;          // buyback / echo cost
};

extern const CardDef g_cards[];
extern const int g_card_count;        // real cards (excluding tokens)
extern const int g_card_total;        // including tokens
extern const int g_playable_count;
extern const Ability g_abilities[];
extern const Effect g_effects[];
extern const Filter g_filters[];
extern const char* const g_subtypes[];
extern const char* const g_set_names[];
extern const char* const g_set_codes[];

int find_card(const char* name);

}

#endif
