#!/usr/bin/env python3
"""Duel Days '98 card compiler.

Reads tools/data/cards_1998.json (Scryfall oracle data for every card released
up to Urza's Saga) and compiles each card's Oracle text into the rules
engine's ability/effect bytecode (src/card_db.cpp). A card is marked PLAYABLE
only if *every* line of its rules text was understood; everything else is still
included in the database so it can be browsed in the binder.

Usage: tools/compile_cards.py [--report]
"""
import json, os, re, sys, unicodedata
from collections import Counter, OrderedDict

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DATA = os.path.join(ROOT, "tools", "data", "cards_1998.json")
OUT = os.path.join(ROOT, "src", "card_db.cpp")

# ------------------------------------------------------------------ constants (mirror dd_carddb.h)
CW, CU, CB, CR, CG = 1, 2, 4, 8, 16
COLOR_BITS = {"W": CW, "U": CU, "B": CB, "R": CR, "G": CG}
COLOR_WORDS = {"white": CW, "blue": CU, "black": CB, "red": CR, "green": CG}
MANA_IDX = {"W": 0, "U": 1, "B": 2, "R": 3, "G": 4}

TY = dict(LAND=1, CREATURE=2, ARTIFACT=4, ENCHANTMENT=8, INSTANT=16, SORCERY=32, AURA=64,
          LEGENDARY=128, BASIC=256, WORLD=512, SNOW=1024, WALL=2048)
TY_PERMANENT = TY["LAND"] | TY["CREATURE"] | TY["ARTIFACT"] | TY["ENCHANTMENT"]
LS = {"Plains": 1, "Island": 2, "Swamp": 4, "Mountain": 8, "Forest": 16}

KW = {
    "flying": 1 << 0, "first strike": 1 << 1, "trample": 1 << 2, "haste": 1 << 3,
    "vigilance": 1 << 4, "defender": 1 << 5, "reach": 1 << 6, "shadow": 1 << 7, "fear": 1 << 8,
    "plainswalk": 1 << 9, "islandwalk": 1 << 10, "swampwalk": 1 << 11, "mountainwalk": 1 << 12,
    "forestwalk": 1 << 13, "protection from white": 1 << 14, "protection from blue": 1 << 15,
    "protection from black": 1 << 16, "protection from red": 1 << 17, "protection from green": 1 << 18,
    "shroud": 1 << 19, "unblockable": 1 << 20, "cant_block": 1 << 21, "must_attack": 1 << 22,
    "no_untap": 1 << 23, "cant_attack": 1 << 24, "block_flyers_only": 1 << 25, "lifelink": 1 << 26,
    "max_one_blocker": 1 << 27, "flanking": 1 << 28, "double strike": 1 << 29,
    "cant_be_blocked_by_walls": 1 << 30, "protection from artifacts": 1 << 31,
}
EVERGREEN = ["flying", "first strike", "trample", "haste", "vigilance", "defender", "reach",
             "shadow", "fear", "plainswalk", "islandwalk", "swampwalk", "mountainwalk", "forestwalk",
             "protection from white", "protection from blue", "protection from black",
             "protection from red", "protection from green", "shroud", "flanking",
             "protection from artifacts", "double strike"]

CTRL_ANY, CTRL_YOU, CTRL_OPP = 0, 1, 2
F = dict(FLYING=1, NONFLYING=2, TAPPED=4, UNTAPPED=8, ATTACKING=16, BLOCKING=32, ATK_OR_BLK=64,
         OTHER=128, NONBASIC=256, NONTOKEN=512, COLORLESS=1024, WALL=2048, NONWALL=4096,
         MULTICOLOR=8192, BLOCKED=16384)

TG = dict(NONE=0, PERM=1, PLAYER=2, ANY=3, SPELL=4, GY_YOURS=5, GY_ANY=6, OPPONENT=7)
R = dict(T0=0, T1=1, SELF=2, YOU=3, EACH_OPP=4, EACH_PLAYER=5, ATTACHED=6, T0_CONTROLLER=7,
         TRIGGER_PLAYER=8, TRIGGER_OBJ=9, ACTIVE_PLAYER=10, T0_OWNER=11)
V = dict(X=-100, HALF_X=-101, TRIGGER_AMOUNT=-102, COUNT_FILTER=-103, T0_POWER=-104, T0_CMC=-105,
         HAND_SIZE=-106)

OPS = ["NONE", "DAMAGE", "DAMAGE_ALL", "DESTROY", "DESTROY_ALL", "EXILE", "BOUNCE", "BOUNCE_ALL",
       "TAP", "UNTAP", "TAP_ALL", "UNTAP_ALL", "DRAW", "DISCARD", "DISCARD_HAND", "GAIN_LIFE",
       "LOSE_LIFE", "PUMP", "PUMP_ALL", "GRANT", "GRANT_ALL", "COUNTER", "COUNTER_UNLESS", "ADD_MANA",
       "TOKEN", "REGEN", "GY_TO_HAND", "REANIMATE", "SEARCH", "MILL", "FOG", "PREVENT", "COUNTERS",
       "SAC_PERM", "SAC_SELF", "DELAYED_DRAW", "PAY_OR_SAC", "LOOK_HAND", "SHUFFLE_SELF_INTO_LIB",
       "GAIN_CONTROL", "CANT_BLOCK", "SET_PT", "DAMAGE_SELF_CTRL", "PUT_IN_HAND_TOP",
       "PROLIFERATE_UNUSED", "LIFE_SET_RANDOM_UNUSED", "EXTRA_TURN_UNUSED", "RETURN_ALL_GY_UNUSED",
       "S_PUMP_ATTACHED", "S_ANTHEM", "S_CONTROL_ATTACHED", "S_SELF_PUMP_PER", "S_LOSE_KW_ATTACHED"]
OP = {n: i for i, n in enumerate(OPS)}

AK = dict(SPELL=0, ACTIVATED=1, MANA=2, TRIGGERED=3, STATIC=4)
TR = dict(NONE=0, ETB=1, DIES=2, UPKEEP=3, ANY_UPKEEP=4, END_STEP=5, ATTACKS=6, BLOCKS=7,
          BECOMES_BLOCKED=8, DMG_PLAYER=9, COMBAT_DMG_PLAYER=10, LTB=11, CREATURE_DIES=12, CAST=13,
          ATTACKS_OR_BLOCKS=14, ENCHANTED_UPKEEP=15, DRAW_STEP=16, OPP_CASTS=17, LAND_ENTERS=18,
          ATTACHED_DIES=19)
AF = dict(OPTIONAL=1, ONCE_PER_TURN=2, SORCERY_SPEED=4, FROM_HAND=8, UPKEEP_ONLY=16, MODAL=32,
          ADDL_SAC_CREATURE=64, BUYBACK=128, COMBAT_ONLY=256, ATTACK_STEP_ONLY=512,
          BLOCK_STEP_ONLY=1024, OPP_TURN_ONLY=2048, YOUR_TURN_ONLY=4096)
CF = dict(TAP=1, SAC_SELF=2, SAC_OTHER=4, DISCARD=8, DISCARD_SELF=16, UNTAP_SYM=32, RETURN_SELF=64)
CDF = dict(PLAYABLE=1, ETB_TAPPED=2, TOKEN=4, MODAL=8, ETB_X_COUNTERS=16, ANTE=32, STAR_PT=64,
           BUYBACK=128, ECHO=256, ADDL_SAC_CREATURE=512, FLASH=1024, ATTACK_NEEDS_ISLAND=2048,
           SAC_NO_ISLANDS=4096)
RARITY = {"common": 0, "uncommon": 1, "rare": 2}

NUMWORDS = {"a": 1, "an": 1, "one": 1, "two": 2, "three": 3, "four": 4, "five": 5, "six": 6,
            "seven": 7, "eight": 8, "nine": 9, "ten": 10, "x": "X"}


class Unsupported(Exception):
    pass


def ascii_text(s):
    if s is None:
        return ""
    s = (s.replace("\u2014", "-").replace("\u2013", "-").replace("\u2212", "-")
         .replace("\u2022", "*").replace("\u00c6", "Ae").replace("\u00e6", "ae")
         .replace("\u2019", "'").replace("\u201c", '"').replace("\u201d", '"'))
    s = unicodedata.normalize("NFKD", s).encode("ascii", "ignore").decode("ascii")
    return s


# ------------------------------------------------------------------ tables
class Tables:
    def __init__(self):
        self.filters = OrderedDict()
        self.subtypes = ["", ]
        self.abilities = []
        self.effects = []
        self.filter(dict())  # filter 0 = everything

    def subtype(self, name):
        if name not in self.subtypes:
            self.subtypes.append(name)
        return self.subtypes.index(name)

    def filter(self, f):
        full = dict(types_any=0, types_not=0, colors_any=0, colors_not=0, ctrl=0, land_sub=0,
                    flags=0, max_power=-1, min_power=-1, subtype=0, max_cmc=-1)
        full.update(f)
        key = tuple(sorted(full.items()))
        if key not in self.filters:
            self.filters[key] = len(self.filters)
        return self.filters[key]


T = Tables()


def eff(op, ref=0, a=0, b=0, filt=0, flags=0, c=0, kw=0):
    return dict(op=OP[op], ref=ref, a=a, b=b, filter=filt, flags=flags, c=c, kw=kw)


def mana_parse(s):
    """'{2}{R}{R}' -> (dict n[6], x)."""
    n = [0] * 6
    x = 0
    for sym in re.findall(r"\{([^}]+)\}", s or ""):
        if sym.isdigit():
            n[5] += int(sym)
        elif sym in MANA_IDX:
            n[MANA_IDX[sym]] += 1
        elif sym == "X":
            x += 1
        elif sym == "C":
            n[5] += 1
        else:
            raise Unsupported("mana symbol " + sym)
    leftover = re.sub(r"\{[^}]+\}", "", s or "").strip()
    if leftover:
        raise Unsupported("mana text " + s)
    return n, x


def num(s):
    s = s.lower()
    if s in NUMWORDS:
        v = NUMWORDS[s]
        return V["X"] if v == "X" else v
    if s.isdigit():
        return int(s)
    raise Unsupported("number " + s)


# ------------------------------------------------------------------ filters / targets
TYPE_WORDS = {"creature": TY["CREATURE"], "creatures": TY["CREATURE"], "artifact": TY["ARTIFACT"],
              "artifacts": TY["ARTIFACT"], "enchantment": TY["ENCHANTMENT"],
              "enchantments": TY["ENCHANTMENT"], "land": TY["LAND"], "lands": TY["LAND"],
              "permanent": TY_PERMANENT, "permanents": TY_PERMANENT, "wall": TY["WALL"],
              "walls": TY["WALL"], "instant": TY["INSTANT"], "sorcery": TY["SORCERY"],
              "aura": TY["AURA"], "auras": TY["AURA"]}
LAND_WORDS = {"plains": 1, "island": 2, "islands": 2, "swamp": 4, "swamps": 4, "mountain": 8,
              "mountains": 8, "forest": 16, "forests": 16}
CREATURE_SUBTYPES = set()


def parse_filter(desc, plural=False):
    """Parse a noun phrase like 'nonblack creature with flying you control'."""
    d = desc.strip().lower()
    d = re.sub(r"\s+", " ", d)
    f = dict(types_any=0, types_not=0, colors_any=0, colors_not=0, ctrl=0, land_sub=0, flags=0,
             max_power=-1, min_power=-1, subtype=0, max_cmc=-1)
    # trailing qualifiers
    changed = True
    while changed:
        changed = False
        for pat, fn in [
            (r" you control$", lambda m: f.__setitem__("ctrl", CTRL_YOU)),
            (r" you don't control$", lambda m: f.__setitem__("ctrl", CTRL_OPP)),
            (r" an opponent controls$", lambda m: f.__setitem__("ctrl", CTRL_OPP)),
            (r" your opponents control$", lambda m: f.__setitem__("ctrl", CTRL_OPP)),
            (r" with flying$", lambda m: f.__setitem__("flags", f["flags"] | F["FLYING"])),
            (r" without flying$", lambda m: f.__setitem__("flags", f["flags"] | F["NONFLYING"])),
            (r" with power (\d+) or less$", lambda m: f.__setitem__("max_power", int(m.group(1)))),
            (r" with power (\d+) or greater$", lambda m: f.__setitem__("min_power", int(m.group(1)))),
            (r" with mana value (\d+) or less$", lambda m: f.__setitem__("max_cmc", int(m.group(1)))),
            (r" on the battlefield$", lambda m: None),
        ]:
            m = re.search(pat, d)
            if m:
                fn(m)
                d = d[:m.start()]
                changed = True
    words = d.replace(",", " ").split()
    i = 0
    types_any = 0
    expect_or = False
    while i < len(words):
        w = words[i]
        if w in ("a", "an", "target", "all", "each", "the"):
            i += 1
            continue
        if w == "or" or w == "and/or":
            i += 1
            continue
        if w == "other" or w == "another":
            f["flags"] |= F["OTHER"]
        elif w == "attacking":
            f["flags"] |= F["ATTACKING"]
        elif w == "blocking":
            f["flags"] |= F["BLOCKING"]
        elif w == "tapped":
            f["flags"] |= F["TAPPED"]
        elif w == "untapped":
            f["flags"] |= F["UNTAPPED"]
        elif w == "basic":
            types_any |= 0
            f["types_any"] |= 0
            f.setdefault("_basic", True)
        elif w == "nonbasic":
            f["flags"] |= F["NONBASIC"]
        elif w == "nontoken":
            f["flags"] |= F["NONTOKEN"]
        elif w == "colorless":
            f["flags"] |= F["COLORLESS"]
        elif w == "multicolored":
            f["flags"] |= F["MULTICOLOR"]
        elif w in COLOR_WORDS:
            f["colors_any"] |= COLOR_WORDS[w]
        elif w.startswith("non") and w[3:] in COLOR_WORDS:
            f["colors_not"] |= COLOR_WORDS[w[3:]]
        elif w.startswith("non") and w[3:] in TYPE_WORDS:
            if w[3:] in ("wall",):
                f["flags"] |= F["NONWALL"]
            else:
                f["types_not"] |= TYPE_WORDS[w[3:]]
        elif w.startswith("non-") and w[4:] in TYPE_WORDS:
            f["types_not"] |= TYPE_WORDS[w[4:]]
        elif w in ("attacking", "blocking"):
            pass
        elif w in TYPE_WORDS:
            if w in ("wall", "walls"):
                f["flags"] |= F["WALL"]
                types_any |= TY["CREATURE"]
            else:
                types_any |= TYPE_WORDS[w]
        elif w in LAND_WORDS:
            f["land_sub"] |= LAND_WORDS[w]
            types_any |= TY["LAND"]
        elif w == "spell" or w == "spells":
            pass
        elif w == "card" or w == "cards":
            pass
        elif w[0].isalpha() and w.capitalize() in CREATURE_SUBTYPES:
            f["subtype"] = T.subtype(w.capitalize())
            types_any |= TY["CREATURE"]
        elif w.rstrip("s").capitalize() in CREATURE_SUBTYPES:
            f["subtype"] = T.subtype(w.rstrip("s").capitalize())
            types_any |= TY["CREATURE"]
        elif w.endswith("es") and w[:-2].capitalize() in CREATURE_SUBTYPES:
            f["subtype"] = T.subtype(w[:-2].capitalize())
            types_any |= TY["CREATURE"]
        else:
            raise Unsupported("filter word '%s' in '%s'" % (w, desc))
        i += 1
    if f.pop("_basic", False):
        types_any |= TY["LAND"]
        f["types_any"] |= TY["BASIC"]  # handled below
    f["types_any"] = types_any if not (f["types_any"] & TY["BASIC"]) else TY["BASIC"]
    return f


def filter_id(desc):
    return T.filter(parse_filter(desc))


def parse_target(phrase):
    """'target creature with flying' -> (kind, filter_id). phrase excludes 'target'."""
    p = phrase.strip().lower()
    if p in ("any target", "target creature or player", "creature or player"):
        return (TG["ANY"], T.filter(dict(types_any=TY["CREATURE"])))
    if p.startswith("target "):
        p = p[7:]
    if p == "player":
        return (TG["PLAYER"], 0)
    if p == "opponent":
        return (TG["OPPONENT"], 0)
    m = re.match(r"(.*) card (?:from|in) your graveyard$", p)
    if m:
        return (TG["GY_YOURS"], filter_id(m.group(1)))
    m = re.match(r"(.*) card (?:from|in) a graveyard$", p)
    if m:
        return (TG["GY_ANY"], filter_id(m.group(1)))
    m = re.match(r"(.*) spell$", p)
    if m or p == "spell":
        desc = m.group(1) if m else ""
        return (TG["SPELL"], filter_id(desc) if desc else 0)
    f = parse_filter(p)
    if f["types_any"] == 0 and not f["land_sub"]:
        f["types_any"] = TY_PERMANENT if "permanent" in p else 0
        if f["types_any"] == 0:
            raise Unsupported("target " + phrase)
    return (TG["PERM"], T.filter(f))


# ------------------------------------------------------------------ effect sentences
class Ctx:
    """Collects targets/effects for one ability."""

    def __init__(self, name):
        self.targets = []
        self.effects = []
        self.name = name
        self.flags = 0

    def add_target(self, phrase):
        if len(self.targets) >= 2:
            raise Unsupported("too many targets")
        self.targets.append(parse_target(phrase))
        return R["T0"] if len(self.targets) == 1 else R["T1"]


def obj_ref(ctx, s):
    """Reference to an object/player phrase used as the subject or object."""
    s = s.strip().lower()
    if s in ("~", "it", "this creature"):
        return R["SELF"] if s == "~" else None
    if s in ("you",):
        return R["YOU"]
    if s in ("each opponent", "target opponent's", "each other player"):
        return R["EACH_OPP"]
    if s in ("each player",):
        return R["EACH_PLAYER"]
    if s in ("enchanted creature", "enchanted permanent", "enchanted land", "enchanted artifact"):
        return R["ATTACHED"]
    if s == "that player" or s == "that creature's controller":
        return R["TRIGGER_PLAYER"]
    if s.startswith("target ") or s == "any target":
        return ctx.add_target(s)
    if s in ("its controller", "that creature's controller", "that permanent's controller"):
        return R["T0_CONTROLLER"]
    raise Unsupported("ref " + s)


AMOUNT = r"(\d+|X|x|a|an|one|two|three|four|five|six|seven|eight|nine|ten)"


def kw_list(s):
    """'flying and first strike' -> kw mask"""
    s = s.lower().strip()
    parts = re.split(r",\s*(?:and\s+)?|\s+and\s+", s)
    k = 0
    for p in parts:
        p = p.strip()
        if p in KW:
            k |= KW[p]
        elif p == "protection from the color of your choice":
            raise Unsupported(p)
        else:
            raise Unsupported("kw " + p)
    return k


def parse_effect_sentence(ctx, s, prev=None):
    """Parse one sentence; appends effects to ctx. Returns True if parsed."""
    s = s.strip().rstrip(".").strip()
    sl = s.lower()
    E = ctx.effects

    # modifiers of previous sentence
    if sl in ("it can't be regenerated", "they can't be regenerated"):
        if E and E[-1]["op"] in (OP["DESTROY"], OP["DESTROY_ALL"]):
            E[-1]["b"] = 1
            return
        raise Unsupported(s)
    if sl == "draw a card at the beginning of the next turn's upkeep":
        E.append(eff("DELAYED_DRAW"))
        return
    if sl == "draw a card":
        E.append(eff("DRAW", R["YOU"], 1))
        return
    m = re.match(r"^draw %s cards?$" % AMOUNT, sl)
    if m:
        E.append(eff("DRAW", R["YOU"], num(m.group(1))))
        return
    m = re.match(r"^(target player|each player|target opponent|each opponent) draws? %s cards?$" % AMOUNT, sl)
    if m:
        E.append(eff("DRAW", obj_ref(ctx, m.group(1)), num(m.group(2))))
        return
    # damage
    m = re.match(r"^~ deals %s damage to (.+)$" % AMOUNT, sl)
    if m:
        amt = num(m.group(1))
        who = m.group(2)
        if who in ("each creature and each player",):
            E.append(eff("DAMAGE_ALL", 0, amt, filt=T.filter(dict(types_any=TY["CREATURE"])), flags=1))
            return
        m2 = re.match(r"^each (.+?)(?: and each player)?$", who)
        if who == "each player":
            E.append(eff("DAMAGE", R["EACH_PLAYER"], amt))
            return
        if who == "each opponent" or who == "target opponent" or who == "target player" \
                or who == "you" or who == "any target" or who.startswith("target "):
            if " and " in who:
                raise Unsupported(s)
            E.append(eff("DAMAGE", obj_ref(ctx, who), amt))
            return
        if m2:
            desc = m2.group(1)
            flags = 1 if who.endswith("and each player") else 0
            fid = filter_id(desc)
            E.append(eff("DAMAGE_ALL", 0, amt, filt=fid, flags=flags))
            return
        if who == "that player" or who == "enchanted creature":
            E.append(eff("DAMAGE", obj_ref(ctx, who), amt))
            return
        raise Unsupported(s)
    m = re.match(r"^~ deals damage equal to its power to (.+)$", sl)
    if m:
        raise Unsupported(s)
    # destroy
    m = re.match(r"^destroy (target .+)$", sl)
    if m:
        if " and " in m.group(1):
            raise Unsupported(s)
        E.append(eff("DESTROY", obj_ref(ctx, m.group(1))))
        return
    m = re.match(r"^destroy all (.+)$", sl)
    if m:
        E.append(eff("DESTROY_ALL", filt=filter_id(m.group(1))))
        return
    m = re.match(r"^destroy (enchanted creature|enchanted land|enchanted artifact|~)$", sl)
    if m:
        E.append(eff("DESTROY", obj_ref(ctx, m.group(1))))
        return
    m = re.match(r"^exile (target .+)$", sl)
    if m:
        E.append(eff("EXILE", obj_ref(ctx, m.group(1))))
        return
    if sl == "its controller gains life equal to its power":
        E.insert(len(E) - 1, eff("GAIN_LIFE", R["T0_CONTROLLER"], V["T0_POWER"]))
        return
    m = re.match(r"^return (target .+?) to (?:its owner's|their owners') hand$", sl)
    if m:
        E.append(eff("BOUNCE", obj_ref(ctx, m.group(1))))
        return
    m = re.match(r"^return ~ to its owner's hand$", sl)
    if m:
        E.append(eff("BOUNCE", R["SELF"]))
        return
    m = re.match(r"^return all (.+?) to their owners' hands$", sl)
    if m:
        E.append(eff("BOUNCE_ALL", filt=filter_id(m.group(1))))
        return
    m = re.match(r"^return (target .+ card from your graveyard) to your hand$", sl)
    if m:
        E.append(eff("GY_TO_HAND", obj_ref(ctx, m.group(1))))
        return
    m = re.match(r"^(?:return|put) (target .+ card from a graveyard) (?:to|onto) the battlefield under your control$", sl)
    if m:
        E.append(eff("REANIMATE", obj_ref(ctx, m.group(1))))
        return
    m = re.match(r"^(?:return|put) (target .+ card from your graveyard) (?:to|onto) the battlefield$", sl)
    if m:
        E.append(eff("REANIMATE", obj_ref(ctx, m.group(1))))
        return
    # tap / untap
    m = re.match(r"^(tap|untap) (target .+)$", sl)
    if m:
        E.append(eff("TAP" if m.group(1) == "tap" else "UNTAP", obj_ref(ctx, m.group(2))))
        return
    m = re.match(r"^(tap|untap) (enchanted creature|~)$", sl)
    if m:
        E.append(eff("TAP" if m.group(1) == "tap" else "UNTAP", obj_ref(ctx, m.group(2))))
        return
    m = re.match(r"^(tap|untap) all (.+)$", sl)
    if m:
        E.append(eff("TAP_ALL" if m.group(1) == "tap" else "UNTAP_ALL", filt=filter_id(m.group(2))))
        return
    # discard
    m = re.match(r"^(target player|target opponent|each player|each opponent|that player) discards %s cards?( at random)?$" % AMOUNT, sl)
    if m:
        E.append(eff("DISCARD", obj_ref(ctx, m.group(1)), num(m.group(2)), 1 if m.group(3) else 0))
        return
    m = re.match(r"^(target player|each player|target opponent) discards their hand$", sl)
    if m:
        E.append(eff("DISCARD_HAND", obj_ref(ctx, m.group(1))))
        return
    m = re.match(r"^discard %s cards?( at random)?$" % AMOUNT, sl)
    if m:
        E.append(eff("DISCARD", R["YOU"], num(m.group(1)), 1 if m.group(2) else 0))
        return
    # life
    m = re.match(r"^(you|target player|each player|that player|enchanted creature's controller) gains? %s life$" % AMOUNT, sl)
    if m:
        who = m.group(1)
        ref = R["ATTACHED"] if who.startswith("enchanted") else obj_ref(ctx, who)
        if who.startswith("enchanted"):
            raise Unsupported(s)
        E.append(eff("GAIN_LIFE", ref, num(m.group(2))))
        return
    m = re.match(r"^(you|target player|each player|each opponent|that player|target opponent) loses? %s life$" % AMOUNT, sl)
    if m:
        E.append(eff("LOSE_LIFE", obj_ref(ctx, m.group(1)), num(m.group(2))))
        return
    m = re.match(r"^you gain life equal to (?:its|that creature's) toughness$", sl)
    if m:
        raise Unsupported(s)
    # pump
    m = re.match(r"^(target .+?|~|enchanted creature|it) gets ([+-]\d+|[+-]X)/([+-]\d+|[+-]X) until end of turn$", sl)
    if m:
        ref = R["SELF"] if m.group(1) in ("~", "it") else obj_ref(ctx, m.group(1))
        E.append(eff("PUMP", ref, pt(m.group(2)), pt(m.group(3))))
        return
    m = re.match(r"^(target .+?|~|enchanted creature) gets ([+-]\d+)/([+-]\d+) and gains (.+) until end of turn$", sl)
    if m:
        ref = R["SELF"] if m.group(1) == "~" else obj_ref(ctx, m.group(1))
        E.append(eff("PUMP", ref, pt(m.group(2)), pt(m.group(3)), kw=kw_list(m.group(4))))
        return
    m = re.match(r"^(target .+?|~|enchanted creature) gains (.+) until end of turn$", sl)
    if m:
        ref = R["SELF"] if m.group(1) == "~" else obj_ref(ctx, m.group(1))
        E.append(eff("GRANT", ref, kw=kw_list(m.group(2))))
        return
    m = re.match(r"^(all |)(.*creatures.*?) get ([+-]\d+)/([+-]\d+)(?: and gain (.+))? until end of turn$", sl)
    if m:
        k = kw_list(m.group(5)) if m.group(5) else 0
        E.append(eff("PUMP_ALL", 0, pt(m.group(3)), pt(m.group(4)), filt=filter_id(m.group(2)), kw=k))
        return
    m = re.match(r"^(all |)(.*creatures.*?) gain (.+) until end of turn$", sl)
    if m:
        E.append(eff("GRANT_ALL", filt=filter_id(m.group(2)), kw=kw_list(m.group(3))))
        return
    m = re.match(r"^(target creature) can't block this turn$", sl)
    if m:
        E.append(eff("CANT_BLOCK", obj_ref(ctx, m.group(1))))
        return
    # counters
    m = re.match(r"^counter (target .+?)$", sl)
    if m:
        t = m.group(1)
        m2 = re.match(r"^(target .+) unless its controller pays \{(\d+)\}$", t)
        if m2:
            E.append(eff("COUNTER_UNLESS", obj_ref(ctx, m2.group(1)), int(m2.group(2))))
            return
        if " unless " in t:
            raise Unsupported(s)
        E.append(eff("COUNTER", obj_ref(ctx, t)))
        return
    # regenerate
    m = re.match(r"^regenerate (~|target .+|enchanted creature)$", sl)
    if m:
        E.append(eff("REGEN", obj_ref(ctx, m.group(1))))
        return
    # mana
    m = re.match(r"^add ((?:\{[wubrgc]\})+)$", sl)
    if m:
        syms = re.findall(r"\{([wubrgc])\}", m.group(1))
        if len(set(syms)) != 1:
            raise Unsupported(s)
        c = syms[0].upper()
        E.append(eff("ADD_MANA", 0, 0 if c == "C" else COLOR_BITS[c], len(syms)))
        return
    m = re.match(r"^add (\{[wubrg]\}) or (\{[wubrg]\})$", sl)
    if m:
        a = COLOR_BITS[m.group(1)[1].upper()] | COLOR_BITS[m.group(2)[1].upper()]
        E.append(eff("ADD_MANA", 0, a, 1))
        return
    m = re.match(r"^add (\{[wubrg]\}), (\{[wubrg]\}), or (\{[wubrg]\})$", sl)
    if m:
        a = 0
        for g in m.groups():
            a |= COLOR_BITS[g[1].upper()]
        E.append(eff("ADD_MANA", 0, a, 1))
        return
    if sl == "add one mana of any color":
        E.append(eff("ADD_MANA", 0, 31, 1))
        return
    m = re.match(r"^add %s mana of any one color$" % AMOUNT, sl)
    if m:
        E.append(eff("ADD_MANA", 0, 31, num(m.group(1))))
        return
    m = re.match(r"^~ deals (\d+) damage to you$", sl)
    if m:
        E.append(eff("DAMAGE_SELF_CTRL", 0, int(m.group(1))))
        return
    # prevention
    m = re.match(r"^prevent the next %s damage that would be dealt to (any target|target .+?|~|you) this turn$" % AMOUNT, sl)
    if m:
        who = m.group(2)
        ref = R["SELF"] if who == "~" else obj_ref(ctx, who)
        E.append(eff("PREVENT", ref, num(m.group(1))))
        return
    if sl == "prevent all combat damage that would be dealt this turn":
        E.append(eff("FOG"))
        return
    # tokens
    m = re.match(r"^create %s (\d+)/(\d+) ((?:(?:white|blue|black|red|green|colorless)(?: and )?)+) ([A-Za-z ]+?) (?:artifact )?creature tokens?(?: with (.+))?$" % AMOUNT, sl)
    if m:
        n = num(m.group(1))
        tok = token_card(int(m.group(2)), int(m.group(3)), m.group(4), m.group(5), m.group(6))
        E.append(eff("TOKEN", 0, n, c=tok))
        return
    # search
    m = re.match(r"^search your library for (.+?), (?:reveal (?:it|that card|them), )?put (?:it|that card|them) (into your hand|onto the battlefield tapped|onto the battlefield), then shuffle$", sl)
    if m:
        what = m.group(1)
        dest = {"into your hand": 0, "onto the battlefield": 1, "onto the battlefield tapped": 2}[m.group(2)]
        cnt = 1
        m2 = re.match(r"^up to (\w+) (.+)$", what)
        if m2:
            cnt = num(m2.group(1))
            what = m2.group(2)
        what = re.sub(r"^an? ", "", what)
        what = re.sub(r" cards?$", "", what)
        fid = 0 if what in ("card", "") else filter_id(what)
        E.append(eff("SEARCH", 0, cnt, dest, filt=fid))
        return
    m = re.match(r"^search your library for a card, put that card into your hand, then shuffle$", sl)
    if m:
        E.append(eff("SEARCH", 0, 1, 0, filt=0))
        return
    m = re.match(r"^search your library for a card, then shuffle and put that card on top$", sl)
    if m:
        E.append(eff("SEARCH", 0, 1, 3, filt=0))
        return
    # mill
    m = re.match(r"^(target player|each player|each opponent|target opponent) mills %s cards?$" % AMOUNT, sl)
    if m:
        E.append(eff("MILL", obj_ref(ctx, m.group(1)), num(m.group(2))))
        return
    # +1/+1 counters
    m = re.match(r"^put %s ([+-]1)/([+-]1) counters? on (target .+|~)$" % AMOUNT, sl)
    if m:
        n = num(m.group(1))
        sign = 1 if m.group(2) == "+1" else -1
        ref = R["SELF"] if m.group(4) == "~" else obj_ref(ctx, m.group(4))
        E.append(eff("COUNTERS", ref, n * sign if n != V["X"] else V["X"]))
        return
    # sacrifice
    m = re.match(r"^(target player|each player|each opponent|target opponent|you) sacrifices? (an?|one) (.+)$", sl)
    if m:
        E.append(eff("SAC_PERM", obj_ref(ctx, m.group(1)), filt=filter_id(m.group(3))))
        return
    if sl in ("sacrifice ~",):
        E.append(eff("SAC_SELF"))
        return
    # control
    m = re.match(r"^gain control of (target .+)$", sl)
    if m:
        if "until end of turn" in sl:
            raise Unsupported(s)
        E.append(eff("GAIN_CONTROL", obj_ref(ctx, m.group(1))))
        return
    m = re.match(r"^look at (target player's|target opponent's) hand$", sl)
    if m:
        ctx.add_target("target player")
        E.append(eff("LOOK_HAND", R["T0"]))
        return
    m = re.match(r"^target player reveals their hand$", sl)
    if m:
        ctx.add_target("target player")
        E.append(eff("LOOK_HAND", R["T0"]))
        return
    raise Unsupported("effect: " + s)


def pt(s):
    s = s.strip()
    if s in ("+X", "+x"):
        return V["X"]
    if s in ("-X", "-x"):
        raise Unsupported("-X")
    return int(s)


TOKENS = OrderedDict()


def token_card(p, t, colors, subtype, with_kw):
    cbits = 0
    for w in colors.split(" and "):
        w = w.strip()
        if w in COLOR_WORDS:
            cbits |= COLOR_WORDS[w]
    k = kw_list(with_kw) if with_kw else 0
    key = (p, t, cbits, subtype.title(), k)
    if key not in TOKENS:
        TOKENS[key] = len(TOKENS)
    return ("TOKEN", TOKENS[key])


def split_sentences(s):
    # split on '. ' but not inside quotes
    parts = []
    cur = ""
    q = False
    for ch in s:
        if ch == '"':
            q = not q
        cur += ch
        if ch == "." and not q:
            parts.append(cur)
            cur = ""
    if cur.strip():
        parts.append(cur)
    return [p.strip() for p in parts if p.strip()]


def parse_effects(ctx, text):
    text = re.sub(r"^It deals ", "~ deals ", text)
    text = re.sub(r"\. It deals ", ". ~ deals ", text)
    for sent in split_sentences(text):
        parse_effect_sentence(ctx, sent)
    if not ctx.effects:
        raise Unsupported("no effects")


# ------------------------------------------------------------------ costs
def parse_cost(cost):
    """Activated ability cost -> dict"""
    c = dict(mana=[0] * 6, x=0, flags=0, life=0, filt=0)
    for part in [p.strip() for p in cost.split(",")]:
        pl = part.lower()
        if re.fullmatch(r"(\{[^}]+\})+", part):
            syms = re.findall(r"\{([^}]+)\}", part)
            for sym in syms:
                if sym == "T":
                    c["flags"] |= CF["TAP"]
                elif sym == "Q":
                    c["flags"] |= CF["UNTAP_SYM"]
                elif sym.isdigit():
                    c["mana"][5] += int(sym)
                elif sym in MANA_IDX:
                    c["mana"][MANA_IDX[sym]] += 1
                elif sym == "X":
                    c["x"] += 1
                elif sym == "C":
                    c["mana"][5] += 1
                else:
                    raise Unsupported("cost sym " + sym)
        elif pl == "sacrifice ~":
            c["flags"] |= CF["SAC_SELF"]
        elif pl.startswith("sacrifice "):
            m = re.match(r"sacrifice (an?|another) (.+)$", pl)
            if not m:
                raise Unsupported("cost " + part)
            c["flags"] |= CF["SAC_OTHER"]
            c["filt"] = filter_id(m.group(2))
        elif re.fullmatch(r"pay (\d+) life", pl):
            c["life"] = int(re.fullmatch(r"pay (\d+) life", pl).group(1))
        elif pl == "discard a card":
            c["flags"] |= CF["DISCARD"]
        elif pl == "discard ~":
            c["flags"] |= CF["DISCARD_SELF"]
        elif pl == "return ~ to its owner's hand":
            c["flags"] |= CF["RETURN_SELF"]
        else:
            raise Unsupported("cost " + part)
    return c


# ------------------------------------------------------------------ abilities
def new_ability(kind, trigger=0, flags=0, cost=None, ctx=None, trig_filter=0):
    ab = dict(kind=AK[kind], trigger=TR[trigger] if isinstance(trigger, str) else trigger, flags=flags,
              cost=cost["mana"] if cost else [0] * 6, x=cost["x"] if cost else 0,
              cost_flags=cost["flags"] if cost else 0, cost_life=cost["life"] if cost else 0,
              cost_filter=cost["filt"] if cost else trig_filter,
              targets=ctx.targets if ctx else [], effects=ctx.effects if ctx else [])
    return ab


ACTIVATE_SUFFIX = [
    (r"\s*Activate only once each turn\.$", AF["ONCE_PER_TURN"]),
    (r"\s*Activate only as a sorcery\.$", AF["SORCERY_SPEED"]),
    (r"\s*Activate only during your upkeep\.$", AF["UPKEEP_ONLY"]),
    (r"\s*Activate only during combat\.$", AF["COMBAT_ONLY"]),
    (r"\s*Activate only during your turn\.$", AF["YOUR_TURN_ONLY"]),
    (r"\s*Activate only during an opponent's turn\.$", AF["OPP_TURN_ONLY"]),
    (r"\s*Activate only during the declare blockers step\.$", AF["BLOCK_STEP_ONLY"]),
]

TRIGGERS = [
    (r"^when ~ enters,? ", "ETB", 0),
    (r"^when this aura enters,? ", "ETB", 0),
    (r"^when ~ dies,? ", "DIES", 0),
    (r"^when ~ is put into a graveyard from the battlefield,? ", "DIES", 0),
    (r"^when ~ leaves the battlefield,? ", "LTB", 0),
    (r"^at the beginning of your upkeep,? ", "UPKEEP", 0),
    (r"^at the beginning of each upkeep,? ", "ANY_UPKEEP", 0),
    (r"^at the beginning of each player's upkeep,? ", "ANY_UPKEEP", 0),
    (r"^at the beginning of your end step,? ", "END_STEP", 0),
    (r"^at the beginning of the end step,? ", "END_STEP", 0),
    (r"^at the beginning of the upkeep of enchanted creature's controller,? ", "ENCHANTED_UPKEEP", 0),
    (r"^whenever ~ attacks,? ", "ATTACKS", 0),
    (r"^whenever ~ blocks,? ", "BLOCKS", 0),
    (r"^whenever ~ becomes blocked,? ", "BECOMES_BLOCKED", 0),
    (r"^whenever ~ attacks or blocks,? ", "ATTACKS_OR_BLOCKS", 0),
    (r"^whenever ~ deals damage to a player,? ", "DMG_PLAYER", 0),
    (r"^whenever ~ deals damage to an opponent,? ", "DMG_PLAYER", 0),
    (r"^whenever ~ deals combat damage to a player,? ", "COMBAT_DMG_PLAYER", 0),
    (r"^whenever ~ deals combat damage to an opponent,? ", "COMBAT_DMG_PLAYER", 0),
    (r"^whenever a creature dies,? ", "CREATURE_DIES", "creature"),
    (r"^whenever another creature dies,? ", "CREATURE_DIES", "other creature"),
    (r"^whenever a land enters,? ", "LAND_ENTERS", "land"),
]


def parse_trigger_line(line, card):
    ll = line.lower()
    for pat, trig, fdesc in TRIGGERS:
        m = re.match(pat, ll)
        if not m:
            continue
        body = line[m.end():]
        flags = 0
        if body.lower().startswith("you may "):
            flags |= AF["OPTIONAL"]
            body = body[8:]
        ctx = Ctx(card)
        bl = body.lower().rstrip(".")
        # upkeep payment
        m2 = re.match(r"^sacrifice ~ unless you pay ((?:\{[^}]+\})+)$", bl, re.I)
        if m2 and trig == "UPKEEP":
            n, x = mana_parse(m2.group(1).upper())
            ctx.effects.append(eff("PAY_OR_SAC"))
            cost = dict(mana=n, x=0, flags=0, life=0, filt=0)
            return new_ability("TRIGGERED", trig, flags, cost, ctx)
        m2 = re.match(r"^sacrifice ~ unless you pay (\d+) life$", bl)
        if m2 and trig == "UPKEEP":
            ctx.effects.append(eff("PAY_OR_SAC"))
            cost = dict(mana=[0] * 6, x=0, flags=0, life=int(m2.group(1)), filt=0)
            return new_ability("TRIGGERED", trig, flags, cost, ctx)
        # "it gets +1/+1 until end of turn" -> self
        body2 = re.sub(r"^it gets ", "~ gets ", body, flags=re.I)
        body2 = re.sub(r"^that player ", "that player ", body2)
        parse_effects(ctx, body2)
        tf = filter_id(fdesc) if fdesc else 0
        return new_ability("TRIGGERED", trig, flags, None, ctx, trig_filter=tf)
    return None


def parse_static_line(line, card, info):
    """Statics / characteristic lines. Returns list of abilities or raises."""
    ll = line.lower().rstrip(".")
    # enchanted creature statics
    m = re.match(r"^enchanted (creature|permanent|land|artifact) gets ([+-]\d+)/([+-]\d+)(?: and has (.+))?$", ll)
    if m:
        k = kw_list(m.group(4)) if m.group(4) else 0
        return [static(eff("S_PUMP_ATTACHED", a=int(m.group(2)), b=int(m.group(3)), kw=k))]
    m = re.match(r"^enchanted creature has (.+)$", ll)
    if m:
        txt = m.group(1)
        if txt.startswith('"'):
            raise Unsupported(line)
        return [static(eff("S_PUMP_ATTACHED", kw=kw_list(txt)))]
    if ll in ("enchanted creature can't attack or block", "enchanted creature can't attack or block, and its activated abilities can't be activated"):
        if "activated" in ll:
            raise Unsupported(line)
        return [static(eff("S_PUMP_ATTACHED", kw=KW["cant_attack"] | KW["cant_block"]))]
    if ll == "enchanted creature can't attack":
        return [static(eff("S_PUMP_ATTACHED", kw=KW["cant_attack"]))]
    if ll == "enchanted creature can't block":
        return [static(eff("S_PUMP_ATTACHED", kw=KW["cant_block"]))]
    if ll in ("enchanted creature doesn't untap during its controller's untap step",
              "enchanted permanent doesn't untap during its controller's untap step",
              "enchanted land doesn't untap during its controller's untap step",
              "enchanted artifact doesn't untap during its controller's untap step"):
        return [static(eff("S_PUMP_ATTACHED", kw=KW["no_untap"]))]
    m = re.match(r"^enchanted creature loses (.+)$", ll)
    if m:
        return [static(eff("S_LOSE_KW_ATTACHED", kw=kw_list(m.group(1))))]
    if ll in ("you control enchanted creature", "you control enchanted permanent",
              "you control enchanted artifact", "you control enchanted land"):
        return [static(eff("S_CONTROL_ATTACHED"))]
    # anthems
    m = re.match(r"^(.*?creatures.*?|other .+|.+ creatures) get ([+-]\d+)/([+-]\d+)(?: and have (.+))?$", ll)
    if m and "until end of turn" not in ll and "for each" not in ll:
        k = kw_list(m.group(4)) if m.group(4) else 0
        return [static(eff("S_ANTHEM", a=int(m.group(2)), b=int(m.group(3)), filt=filter_id(m.group(1)), kw=k))]
    m = re.match(r"^(.*?creatures.*?) have (.+)$", ll)
    if m and not m.group(2).startswith('"'):
        return [static(eff("S_ANTHEM", filt=filter_id(m.group(1)), kw=kw_list(m.group(2))))]
    m = re.match(r"^~ gets \+(\d+)/\+(\d+) for each (.+)$", ll)
    if m:
        desc = m.group(3)
        desc = re.sub(r" on the battlefield$", "", desc)
        return [static(eff("S_SELF_PUMP_PER", a=int(m.group(1)), b=int(m.group(2)), filt=filter_id(desc)))]
    # self characteristics
    simple = {
        "~ can't block": "cant_block", "~ can't attack": "cant_attack",
        "~ attacks each combat if able": "must_attack", "~ attacks each turn if able": "must_attack",
        "~ doesn't untap during your untap step": "no_untap",
        "~ can block only creatures with flying": "block_flyers_only",
        "~ can't be blocked": "unblockable",
        "~ can't be blocked by more than one creature": "max_one_blocker",
        "~ can't be blocked by walls": "cant_be_blocked_by_walls",
        "whenever ~ deals damage, you gain that much life": "lifelink",
        "~ can't be the target of spells or abilities": "shroud",
    }
    if ll in simple:
        info["kw"] |= KW[simple[ll]]
        return []
    if ll == "~ can't attack unless defending player controls an island":
        info["flags"] |= CDF["ATTACK_NEEDS_ISLAND"]
        return []
    if ll == "when you control no islands, sacrifice ~":
        info["flags"] |= CDF["SAC_NO_ISLANDS"]
        return []
    if ll in ("~ enters tapped", "~ enters the battlefield tapped"):
        info["flags"] |= CDF["ETB_TAPPED"]
        return []
    m = re.match(r"^~ enters with %s \+1/\+1 counters? on it$" % AMOUNT, ll)
    if m:
        v = num(m.group(1))
        if v == V["X"]:
            info["flags"] |= CDF["ETB_X_COUNTERS"]
        else:
            info["etb_counters"] += v
        return []
    if re.match(r"^you may choose not to untap ~ during your untap step$", ll):
        return []
    if ll == "whenever ~ becomes tapped, it deals 1 damage to you":
        info["tap_damage"] = 1
        return []
    m = re.match(r"^cumulative upkeep-pay (\d+) life$", ll)
    if m:
        ctx = Ctx(card)
        ctx.effects.append(eff("PAY_OR_SAC", flags=1))
        return [new_ability("TRIGGERED", "UPKEEP", 0, dict(mana=[0] * 6, x=0, flags=0, life=int(m.group(1)), filt=0), ctx)]
    timing = {
        "cast ~ only during combat": AF["COMBAT_ONLY"],
        "cast ~ only during combat before blockers are declared": AF["COMBAT_ONLY"],
        "cast ~ only during the declare blockers step": AF["BLOCK_STEP_ONLY"],
        "cast ~ only during the declare attackers step and only if you've been attacked this step": AF["ATTACK_STEP_ONLY"] | AF["OPP_TURN_ONLY"],
        "cast ~ only during an opponent's turn": AF["OPP_TURN_ONLY"],
        "cast ~ only during your turn": AF["YOUR_TURN_ONLY"],
    }
    if ll in timing:
        info["spell_flags"] = info.get("spell_flags", 0) | timing[ll]
        return []
    return None


def static(e):
    ctx = Ctx("")
    ctx.effects.append(e)
    return new_ability("STATIC", ctx=ctx)


def parse_keyword_line(line, info, card):
    """Returns list of abilities, [] if pure keyword line, None if not a keyword line."""
    ll = line.lower().strip()
    if ll.endswith("."):
        return None
    out = []
    parts = [p.strip() for p in ll.split(",")]
    for p in parts:
        if p in KW and p in EVERGREEN:
            info["kw"] |= KW[p]
            continue
        m = re.match(r"^(cumulative upkeep|echo|cycling|buyback) (.+)$", p)
        orig = re.match(r"^(cumulative upkeep|echo|cycling|buyback) (.+)$", line.split(",")[parts.index(p)].strip(), re.I)
        if m and orig:
            what = m.group(1)
            cost_txt = orig.group(2)
            if re.fullmatch(r"(\{[^}]+\})+", cost_txt):
                n, x = mana_parse(cost_txt)
                if x:
                    raise Unsupported("x keyword cost")
                cost = dict(mana=n, x=0, flags=0, life=0, filt=0)
            elif what == "cumulative upkeep":
                m3 = re.fullmatch(r"-?pay (\d+) life", cost_txt.lower())
                if not m3:
                    raise Unsupported("cu " + cost_txt)
                cost = dict(mana=[0] * 6, x=0, flags=0, life=int(m3.group(1)), filt=0)
            else:
                raise Unsupported(p)
            if what == "cumulative upkeep":
                ctx = Ctx(card)
                ctx.effects.append(eff("PAY_OR_SAC", flags=1))
                out.append(new_ability("TRIGGERED", "UPKEEP", 0, cost, ctx))
            elif what == "echo":
                info["flags"] |= CDF["ECHO"]
                info["buyback"] = cost["mana"]
            elif what == "buyback":
                info["flags"] |= CDF["BUYBACK"]
                info["buyback"] = cost["mana"]
            elif what == "cycling":
                ctx = Ctx(card)
                ctx.effects.append(eff("DRAW", R["YOU"], 1))
                cost["flags"] = CF["DISCARD_SELF"]
                out.append(new_ability("ACTIVATED", 0, AF["FROM_HAND"], cost, ctx))
            continue
        m = re.match(r"^cumulative upkeep-pay (\d+) life$", p)
        if m:
            ctx = Ctx(card)
            ctx.effects.append(eff("PAY_OR_SAC", flags=1))
            out.append(new_ability("TRIGGERED", "UPKEEP", 0, dict(mana=[0] * 6, x=0, flags=0, life=int(m.group(1)), filt=0), ctx))
            continue
        m = re.match(r"^enchant (.+)$", p)
        if m:
            desc = m.group(1)
            ctx = Ctx(card)
            ctx.targets.append(parse_target("target " + desc))
            if ctx.targets[0][0] != TG["PERM"]:
                raise Unsupported("enchant " + desc)
            out.append(new_ability("SPELL", ctx=ctx))
            continue
        return None
    return out


def compile_card(c):
    name = ascii_text(c["name"])
    text = ascii_text(c.get("oracle_text") or "")
    type_line = ascii_text(c["type_line"])
    info = dict(kw=0, flags=0, etb_counters=0, buyback=[0] * 6)
    abilities = []

    # replace self references
    t = text.replace(name, "~")
    for selfref in ["this creature", "this enchantment", "this artifact", "this land", "this Aura",
                    "this permanent", "this spell", "This creature", "This enchantment", "This artifact",
                    "This land", "This permanent", "This spell"]:
        t = t.replace(selfref, "~")
    t = t.replace("This Aura", "this Aura")
    t = re.sub(r"\s*\([^)]*\)", "", t)
    t = t.replace(" or planeswalker", "").replace("planeswalker or ", "").replace(", or planeswalker", "")

    types = 0
    tl = type_line.lower()
    for word, bit in [("land", "LAND"), ("creature", "CREATURE"), ("artifact", "ARTIFACT"),
                      ("enchantment", "ENCHANTMENT"), ("instant", "INSTANT"), ("sorcery", "SORCERY"),
                      ("legendary", "LEGENDARY"), ("basic", "BASIC"), ("world", "WORLD"), ("snow", "SNOW")]:
        main = tl.split(" - ")[0]
        if re.search(r"\b" + word + r"\b", main):
            types |= TY[bit]
    sub = tl.split(" - ")[1] if " - " in tl else ""
    if "aura" in sub.split():
        types |= TY["AURA"]
    if "wall" in sub.split():
        types |= TY["WALL"]
    land_sub = 0
    for w, b in LS.items():
        if w.lower() in sub.split():
            land_sub |= b

    unsupported = []
    lines = [l.strip() for l in t.split("\n") if l.strip()]
    i = 0
    modal = False
    while i < len(lines):
        line = lines[i]
        i += 1
        try:
            if "ante" in line.lower() and re.search(r"\bante\b", line.lower()):
                info["flags"] |= CDF["ANTE"]
                raise Unsupported("ante")
            # modal spells
            if line.lower().startswith("choose one -"):
                modes = []
                while i < len(lines) and lines[i].startswith("*"):
                    modes.append(lines[i][1:].strip())
                    i += 1
                for mtext in modes:
                    ctx = Ctx(name)
                    parse_effects(ctx, mtext)
                    abilities.append(new_ability("SPELL", ctx=ctx))
                info["flags"] |= CDF["MODAL"]
                modal = True
                continue
            if line.lower() == "flash" or line.lower() == "you may cast this spell as though it had flash.":
                info["flags"] |= CDF["FLASH"]
                continue
            kwab = parse_keyword_line(line, info, name)
            if kwab is not None:
                abilities.extend(kwab)
                continue
            st = parse_static_line(line, name, info)
            if st is not None:
                abilities.extend(st)
                continue
            if line.lower().rstrip(".") in ("as an additional cost to cast this spell, sacrifice a creature", "as an additional cost to cast ~, sacrifice a creature"):
                info["flags"] |= CDF["ADDL_SAC_CREATURE"]
                continue
            tr = parse_trigger_line(line, name)
            if tr is not None:
                abilities.append(tr)
                continue
            # activated / mana ability "COST: EFFECT"
            m = re.match(r"^([^:\"]+):\s*(.+)$", line)
            if m and ("{" in m.group(1) or m.group(1).lower().startswith(("sacrifice", "pay", "discard", "return"))):
                cost = parse_cost(m.group(1))
                body = m.group(2)
                flags = 0
                for pat, fl in ACTIVATE_SUFFIX:
                    mm = re.search(pat, body)
                    if mm:
                        flags |= fl
                        body = body[:mm.start()]
                ctx = Ctx(name)
                parse_effects(ctx, body)
                is_mana = ctx.effects and ctx.effects[0]["op"] == OP["ADD_MANA"]
                if is_mana:
                    for e in ctx.effects:
                        if e["op"] == OP["DAMAGE"] and e["ref"] == R["YOU"]:
                            e["op"] = OP["DAMAGE_SELF_CTRL"]
                    if ctx.targets or any(e["op"] not in (OP["ADD_MANA"], OP["DAMAGE_SELF_CTRL"]) for e in ctx.effects):
                        raise Unsupported("complex mana ability")
                    if cost["flags"] != CF["TAP"] or any(cost["mana"]) or cost["life"] or cost["x"]:
                        # needs manual activation: mana goes to the pool via the stack-less ability
                        abilities.append(new_ability("ACTIVATED", 0, flags, cost, ctx))
                    else:
                        abilities.append(new_ability("MANA", 0, flags, cost, ctx))
                else:
                    abilities.append(new_ability("ACTIVATED", 0, flags, cost, ctx))
                continue
            # instant/sorcery spell text
            if types & (TY["INSTANT"] | TY["SORCERY"]):
                ll = line.lower()
                flags = 0
                if ll.startswith("cast this spell only during combat"):
                    raise Unsupported("timing")
                if ll.startswith("cast this spell only"):
                    raise Unsupported("timing")
                ctx = Ctx(name)
                parse_effects(ctx, line)
                # merge into existing spell ability (multiple paragraphs)
                existing = [a for a in abilities if a["kind"] == AK["SPELL"]]
                if existing and not modal:
                    ex = existing[-1]
                    if ctx.targets:
                        if ex["targets"]:
                            raise Unsupported("multi-paragraph targets")
                        ex["targets"] = ctx.targets
                    ex["effects"].extend(ctx.effects)
                else:
                    abilities.append(new_ability("SPELL", ctx=ctx))
                continue
            raise Unsupported("line: " + line)
        except Unsupported as e:
            unsupported.append(str(e))

    if info.get("tap_damage"):
        for a in abilities:
            if a["kind"] == AK["MANA"]:
                a["effects"].append(eff("DAMAGE_SELF_CTRL", 0, 1, flags=1))
    if info.get("spell_flags"):
        for a in abilities:
            if a["kind"] == AK["SPELL"]:
                a["flags"] |= info["spell_flags"]
    if land_sub:
        # intrinsic mana abilities of basic land types
        for w, b in LS.items():
            if land_sub & b:
                ctx = Ctx(name)
                ctx.effects.append(eff("ADD_MANA", 0, COLOR_BITS["WUBRG"[[1, 2, 4, 8, 16].index(b)]], 1))
                abilities.insert(0, new_ability("MANA", 0, 0, dict(mana=[0] * 6, x=0, flags=CF["TAP"], life=0, filt=0), ctx))
    if not unsupported and (types & (TY["INSTANT"] | TY["SORCERY"])) and not any(a["kind"] == AK["SPELL"] for a in abilities):
        unsupported.append("spell without effect")
    if info["flags"] & CDF["ADDL_SAC_CREATURE"] and types & (TY["INSTANT"] | TY["SORCERY"]) == 0:
        unsupported.append("addl cost on permanent")

    power = c.get("power")
    tough = c.get("toughness")
    star = False

    def ptv(v):
        nonlocal star
        if v is None:
            return -1
        try:
            return int(v)
        except ValueError:
            star = True
            return 0
    p, tt = ptv(power), ptv(tough)
    if star:
        info["flags"] |= CDF["STAR_PT"]
        unsupported.append("* power/toughness")
    if "banding" in text.lower() or "bands with other" in text.lower():
        unsupported.append("banding")

    try:
        cost_n, cost_x = mana_parse(c.get("mana_cost") or "")
    except Unsupported as e:
        cost_n, cost_x = [0] * 6, 0
        unsupported.append(str(e))

    colors = 0
    for col in c.get("colors") or []:
        colors |= COLOR_BITS[col]

    if not unsupported:
        info["flags"] |= CDF["PLAYABLE"]

    return dict(name=name, type_line=type_line, text=ascii_text(c.get("oracle_text") or ""),
                cost=cost_n, x=cost_x, cmc=int(c.get("cmc") or 0), colors=colors, types=types,
                land_sub=land_sub, power=p, toughness=tt, kw=info["kw"],
                etb_counters=info["etb_counters"], abilities=abilities,
                rarity=RARITY.get(c.get("rarity"), 3), flags=info["flags"], set=c["set"],
                buyback=info["buyback"], unsupported=unsupported, art=art_for(types, sub, colors, text))


# ------------------------------------------------------------------ art categories
ART_NAMES = ["land_plains", "land_island", "land_swamp", "land_mountain", "land_forest", "land_other",
             "humanoid", "goblin", "elf", "undead", "dragon", "bird", "beast", "elemental", "sea",
             "insect", "wall", "angel", "demon", "giant", "construct", "spirit", "knight", "wizard",
             "bolt", "skull", "swirl", "leaf", "sun", "aura", "artifact", "scroll"]
ART = {n: i for i, n in enumerate(ART_NAMES)}

ART_SUB = [
    ("goblin", "goblin"), ("elf", "elf"), ("zombie", "undead"), ("skeleton", "undead"),
    ("vampire", "undead"), ("specter", "spirit"), ("spirit", "spirit"), ("shade", "spirit"),
    ("ghost", "spirit"), ("horror", "demon"), ("demon", "demon"), ("imp", "demon"),
    ("dragon", "dragon"), ("drake", "dragon"), ("wurm", "dragon"), ("hydra", "dragon"),
    ("bird", "bird"), ("bat", "bird"), ("faerie", "bird"), ("pegasus", "bird"), ("griffin", "bird"),
    ("hippogriff", "bird"), ("angel", "angel"), ("elemental", "elemental"), ("djinn", "elemental"),
    ("efreet", "elemental"), ("merfolk", "sea"), ("fish", "sea"), ("serpent", "sea"),
    ("kraken", "sea"), ("leviathan", "sea"), ("whale", "sea"), ("octopus", "sea"), ("crab", "sea"),
    ("insect", "insect"), ("spider", "insect"), ("scorpion", "insect"), ("wall", "wall"),
    ("giant", "giant"), ("ogre", "giant"), ("troll", "giant"), ("minotaur", "giant"),
    ("cyclops", "giant"), ("golem", "construct"), ("construct", "construct"), ("juggernaut", "construct"),
    ("knight", "knight"), ("wizard", "wizard"), ("cleric", "wizard"), ("shaman", "wizard"),
    ("druid", "wizard"), ("monk", "humanoid"), ("soldier", "humanoid"),
]


def art_for(types, sub, colors, text):
    subw = sub.split()
    if types & TY["LAND"]:
        for w, a in [("plains", "land_plains"), ("island", "land_island"), ("swamp", "land_swamp"),
                     ("mountain", "land_mountain"), ("forest", "land_forest")]:
            if w in subw:
                return ART[a]
        return ART["land_other"]
    if types & TY["CREATURE"]:
        for key, a in ART_SUB:
            if key in subw:
                return ART[a]
        if types & TY["ARTIFACT"]:
            return ART["construct"]
        return ART["beast"] if colors & CG else ART["humanoid"]
    if types & TY["ARTIFACT"]:
        return ART["artifact"]
    if types & TY["AURA"]:
        return ART["aura"]
    if types & TY["ENCHANTMENT"]:
        return ART["sun"] if colors & CW else ART["aura"]
    tl = text.lower()
    if "damage" in tl:
        return ART["bolt"]
    if "destroy" in tl or "dies" in tl or "discard" in tl:
        return ART["skull"]
    if "counter target" in tl or "return target" in tl or "draw" in tl:
        return ART["swirl"]
    if "+" in tl and "/+" in tl:
        return ART["leaf"]
    if "life" in tl or "prevent" in tl:
        return ART["sun"]
    return ART["scroll"]


# ------------------------------------------------------------------ output
SET_NAMES = {
    "lea": "Alpha", "leb": "Beta", "2ed": "Unlimited", "arn": "Arabian Nights", "atq": "Antiquities",
    "3ed": "Revised", "leg": "Legends", "drk": "The Dark", "fem": "Fallen Empires", "4ed": "Fourth Edition",
    "ice": "Ice Age", "chr": "Chronicles", "hml": "Homelands", "all": "Alliances", "mir": "Mirage",
    "vis": "Visions", "5ed": "Fifth Edition", "por": "Portal", "wth": "Weatherlight", "tmp": "Tempest",
    "sth": "Stronghold", "exo": "Exodus", "p02": "Portal Second Age", "usg": "Urza's Saga",
    "phpr": "HarperPrism Promos", "pred": "Redemption", "sum": "Summer Magic",
}


def cstr(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n") + '"'


def mana_init(n, x=0):
    return "{{%s}, %d}" % (", ".join(str(v) for v in n), x)


def main():
    report = "--report" in sys.argv
    raw = json.load(open(DATA))
    # creature subtypes for filter parsing
    for c in raw:
        tl = ascii_text(c["type_line"])
        if " - " in tl and "Creature" in tl.split(" - ")[0]:
            for w in tl.split(" - ")[1].split():
                CREATURE_SUBTYPES.add(w)
    for w in ["Wall"]:
        CREATURE_SUBTYPES.discard(w)
    raw.sort(key=lambda c: c["name"])
    cards = [compile_card(c) for c in raw]

    # token cards
    token_cards = []
    for (p, t, cbits, subtype, k), idx in TOKENS.items():
        token_cards.append(dict(name=subtype + " Token", type_line="Token Creature - " + subtype, text="",
                                cost=[0] * 6, x=0, cmc=0, colors=cbits, types=TY["CREATURE"], land_sub=0,
                                power=p, toughness=t, kw=k, etb_counters=0, abilities=[], rarity=3,
                                flags=CDF["PLAYABLE"] | CDF["TOKEN"], set="tok", buyback=[0] * 6,
                                unsupported=[], art=ART["beast"] if cbits & CG else ART["humanoid"]))
    n_real = len(cards)
    allcards = cards + token_cards

    sets = sorted(set(c["set"] for c in allcards))
    set_index = {s: i for i, s in enumerate(sets)}

    abil_rows = []
    eff_rows = []
    for c in allcards:
        c["ab_start"] = len(abil_rows)
        playable = c["flags"] & CDF["PLAYABLE"]
        abs_ = c["abilities"] if playable else [a for a in c["abilities"] if a["kind"] in (AK["STATIC"], AK["MANA"], AK["SPELL"])] if False else (c["abilities"] if playable else [])
        for a in abs_:
            a["eff_start"] = len(eff_rows)
            for e in a["effects"]:
                if isinstance(e["c"], tuple):
                    e["c"] = n_real + e["c"][1]
                eff_rows.append(e)
            abil_rows.append(a)
        c["ab_count"] = len(abil_rows) - c["ab_start"]

    with open(OUT, "w") as f:
        w = f.write
        w("// GENERATED by tools/compile_cards.py from Scryfall oracle data. Do not edit.\n")
        w('#include "dd_carddb.h"\n\nnamespace dd\n{\n\n')
        w("const Filter g_filters[] = {\n")
        for key in T.filters:
            d = dict(key)
            w("    {%d, %d, %d, %d, %d, %d, %d, %d, %d, %d, %d},\n" % (
                d["types_any"], d["types_not"], d["colors_any"], d["colors_not"], d["ctrl"], d["land_sub"],
                d["flags"], d["max_power"], d["min_power"], d["subtype"], d["max_cmc"]))
        w("};\n\n")
        w("const char* const g_subtypes[] = {\n")
        for s in T.subtypes:
            w("    %s,\n" % cstr(s))
        w("};\n\n")
        w("const Effect g_effects[] = {\n")
        for e in eff_rows or [eff("NONE")]:
            w("    {%d, %d, %d, %d, %d, %d, %d, %du},\n" % (e["op"], e["ref"], e["a"], e["b"], e["filter"], e["flags"], e["c"], e["kw"]))
        w("};\n\n")
        w("const Ability g_abilities[] = {\n")
        for a in abil_rows or []:
            tg = a["targets"] + [(0, 0)] * (2 - len(a["targets"]))
            w("    {%d, %d, %d, %s, %d, %d, %d, %d, {{%d, %d}, {%d, %d}}, %d, %d, 0},\n" % (
                a["kind"], a["trigger"], a["flags"], mana_init(a["cost"], a["x"]), a["cost_flags"],
                a["cost_life"], a["cost_filter"], len(a["targets"]), tg[0][0], tg[0][1], tg[1][0], tg[1][1],
                a["eff_start"], len(a["effects"])))
        if not abil_rows:
            w("    {},\n")
        w("};\n\n")
        w("const char* const g_set_codes[] = {\n" + "".join("    %s,\n" % cstr(s) for s in sets) + "};\n\n")
        w("const char* const g_set_names[] = {\n" + "".join("    %s,\n" % cstr(SET_NAMES.get(s, s.upper())) for s in sets) + "};\n\n")
        w("const CardDef g_cards[] = {\n")
        for c in allcards:
            w("    {%s, %s, %s, %s, %d, %d, %d, %d, %d, %d, %d, %du, %d, %d, %d, %d, %d, %d, %s},\n" % (
                cstr(c["name"]), cstr(c["type_line"]), cstr(c["text"]), mana_init(c["cost"], c["x"]),
                c["cmc"], c["colors"], c["types"], c["land_sub"], c["power"], c["toughness"],
                c["etb_counters"], c["kw"], c["ab_start"], c["ab_count"], c["rarity"], c["flags"],
                set_index[c["set"]], c["art"], mana_init(c["buyback"])))
        w("};\n\n")
        n_play = sum(1 for c in cards if c["flags"] & CDF["PLAYABLE"])
        w("const int g_card_count = %d;\nconst int g_card_total = %d;\nconst int g_playable_count = %d;\n\n" % (
            n_real, len(allcards), n_play))
        w("""static bool name_eq(const char* a, const char* b)
{
    while(*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}

int find_card(const char* name)
{
    for(int i = 0; i < g_card_total; ++i)
        if(name_eq(g_cards[i].name, name)) return i;
    return -1;
}

}
""")

    n_play = sum(1 for c in cards if c["flags"] & CDF["PLAYABLE"])
    print("cards: %d  playable: %d (%.1f%%)  tokens: %d  abilities: %d  effects: %d  filters: %d" % (
        n_real, n_play, 100.0 * n_play / n_real, len(token_cards), len(abil_rows), len(eff_rows), len(T.filters)))
    if report:
        cnt = Counter()
        for c in cards:
            for u in c["unsupported"]:
                cnt[re.sub(r"\d+", "N", u)[:110]] += 1
        for u, n in cnt.most_common(80):
            print("%4d  %s" % (n, u))
    # write a list of playable card names for reference
    with open(os.path.join(ROOT, "tools", "data", "playable_cards.txt"), "w") as f:
        for c in cards:
            if c["flags"] & CDF["PLAYABLE"]:
                f.write(c["name"] + "\n")


if __name__ == "__main__":
    main()
