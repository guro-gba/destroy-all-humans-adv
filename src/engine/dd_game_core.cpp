// Duel Days '98 - rules engine: setup, zones, characteristics, mana.
#include "dd_game.h"

namespace dd
{

// ------------------------------------------------------------------ strings

int str_len(const char* s)
{
    int n = 0;
    while(s && s[n]) ++n;
    return n;
}

void str_copy(char* dst, const char* src, int n)
{
    int i = 0;
    if(src)
    {
        for(; src[i] && i < n - 1; ++i) dst[i] = src[i];
    }
    dst[i] = 0;
}

void str_cat(char* dst, const char* src, int n)
{
    int l = str_len(dst);
    if(l < n) str_copy(dst + l, src, n - l);
}

void str_cat_int(char* dst, int v, int n)
{
    char buf[12];
    int i = 11;
    buf[i] = 0;
    bool neg = v < 0;
    unsigned u = neg ? unsigned(-v) : unsigned(v);
    do { buf[--i] = char('0' + u % 10); u /= 10; } while(u && i > 1);
    if(neg) buf[--i] = '-';
    str_cat(dst, buf + i, n);
}

static void mem_zero(void* p, int n)
{
    uint8_t* b = static_cast<uint8_t*>(p);
    for(int i = 0; i < n; ++i) b[i] = 0;
}

// ------------------------------------------------------------------ rng

uint32_t Game::rand_u32()
{
    uint32_t x = rng_;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng_ = x;
    return x;
}

// ------------------------------------------------------------------ setup

int Game::new_obj(int card, int owner)
{
    int o = -1;
    for(int i = 0; i < obj_n; ++i)
    {
        if(obj[i].zone == Z_NONE)
        {
            o = i;
            break;
        }
    }
    if(o < 0)
    {
        if(obj_n >= MAX_OBJ) return -1;
        o = obj_n++;
    }
    uint16_t zc = obj[o].zone_change;
    mem_zero(&obj[o], sizeof(Obj));
    Obj& ob = obj[o];
    ob.zone_change = uint16_t(zc + 1);
    ob.card = int16_t(card);
    ob.owner = uint8_t(owner);
    ob.controller = uint8_t(owner);
    ob.base_ctrl = uint8_t(owner);
    ob.attached_to = NO_OBJ;
    ob.blocking = NO_OBJ;
    ob.set_power = -128;
    ob.set_tough = -128;
    ob.zone = Z_NONE;
    return o;
}

void Game::setup(const int16_t* deck0, int n0, const int16_t* deck1, int n1, uint32_t seed, int first_player)
{
    mem_zero(obj, sizeof(obj));
    mem_zero(pl, sizeof(pl));
    obj_n = 0;
    bf_n = 0;
    stack_n = 0;
    triggers_n_ = 0;
    rng_ = seed ? seed : 0x12345678u;
    for(int i = 0; i < 8; ++i) rand_u32();
    turn = 0;
    over = false;
    winner = -1;
    fog = false;
    active = uint8_t(first_player);
    order_counter = 0;

    const int16_t* decks[2] = { deck0, deck1 };
    int ns[2] = { n0, n1 };
    for(int p = 0; p < 2; ++p)
    {
        pl[p].life = 20;
        for(int i = 0; i < ns[p] && i < MAX_DECK; ++i)
        {
            int o = new_obj(decks[p][i], p);
            if(o < 0) break;
            obj[o].zone = Z_LIBRARY;
            pl[p].lib[pl[p].lib_n++] = int16_t(o);
        }
        shuffle(p);
    }
}

void Game::shuffle(int p)
{
    Player& P = pl[p];
    for(int i = P.lib_n - 1; i > 0; --i)
    {
        int j = int(rand_u32() % uint32_t(i + 1));
        int16_t t = P.lib[i];
        P.lib[i] = P.lib[j];
        P.lib[j] = t;
    }
}

// ------------------------------------------------------------------ zones

static void list_remove(int16_t* list, int& n, int o)
{
    for(int i = 0; i < n; ++i)
    {
        if(list[i] == o)
        {
            for(int j = i; j < n - 1; ++j) list[j] = list[j + 1];
            --n;
            return;
        }
    }
}

void Game::zone_remove(int o)
{
    Obj& ob = obj[o];
    Player& P = pl[ob.owner];
    switch(ob.zone)
    {
    case Z_LIBRARY: list_remove(P.lib, P.lib_n, o); break;
    case Z_HAND: list_remove(P.hand, P.hand_n, o); break;
    case Z_GRAVEYARD: list_remove(P.gy, P.gy_n, o); break;
    case Z_EXILE: list_remove(P.ex, P.ex_n, o); break;
    case Z_BATTLEFIELD: list_remove(bf, bf_n, o); break;
    default: break;
    }
}

void Game::leave_battlefield(int o)
{
    Obj& ob = obj[o];
    ob.tapped = false;
    ob.attacking = false;
    ob.blocked = false;
    ob.blocking = NO_OBJ;
    ob.counters = 0;
    ob.misc_counters = 0;
    ob.damage = 0;
    ob.attached_to = NO_OBJ;
    ob.eot_power = 0;
    ob.eot_tough = 0;
    ob.eot_kw = 0;
    ob.set_power = -128;
    ob.set_tough = -128;
    ob.regen = 0;
    ob.prevent = 0;
    ob.used_mask = 0;
    ob.cant_block_eot = false;
    ob.echo_due = false;
    ob.ready_mask = 0;
    ob.phased_out = false;
    // remove from combat references
    for(int i = 0; i < bf_n; ++i)
    {
        Obj& b = obj[bf[i]];
        if(b.blocking == o) b.blocking = NO_OBJ;
    }
}

void Game::move_to(int o, Zone z, bool to_top)
{
    Obj& ob = obj[o];
    bool was_bf = ob.zone == Z_BATTLEFIELD;
    bool was_creature = was_bf && is_creature(o);
    int last_ctrl = ob.controller;
    zone_remove(o);
    if(was_bf) leave_battlefield(o);
    ob.zone = uint8_t(z);
    ob.zone_change = uint16_t(ob.zone_change + 1);
    ob.controller = ob.owner;
    ob.base_ctrl = ob.owner;

    if(ob.token && z != Z_BATTLEFIELD)
    {
        // Tokens cease to exist, but "dies" triggers still happen.
        if(was_creature && z == Z_GRAVEYARD)
        {
            ob.controller = uint8_t(last_ctrl);
            fire_triggers(TR_DIES, o, last_ctrl, o, 0);
            fire_global_triggers(TR_CREATURE_DIES, o, last_ctrl, 0);
        }
        ob.zone = Z_NONE;
        return;
    }

    Player& P = pl[ob.owner];
    switch(z)
    {
    case Z_LIBRARY:
        if(P.lib_n < MAX_ZONE)
        {
            if(to_top)
            {
                P.lib[P.lib_n++] = int16_t(o);
            }
            else
            {
                for(int i = P.lib_n; i > 0; --i) P.lib[i] = P.lib[i - 1];
                P.lib[0] = int16_t(o);
                ++P.lib_n;
            }
        }
        break;
    case Z_HAND: if(P.hand_n < MAX_ZONE) P.hand[P.hand_n++] = int16_t(o); break;
    case Z_GRAVEYARD: if(P.gy_n < MAX_ZONE) P.gy[P.gy_n++] = int16_t(o); break;
    case Z_EXILE: if(P.ex_n < MAX_ZONE) P.ex[P.ex_n++] = int16_t(o); break;
    case Z_BATTLEFIELD:
        if(bf_n < MAX_BF)
        {
            bf[bf_n++] = int16_t(o);
            ob.order = ++order_counter;
        }
        break;
    default: break;
    }

    if(was_creature && z == Z_GRAVEYARD)
    {
        ob.controller = uint8_t(last_ctrl);
        fire_triggers(TR_DIES, o, last_ctrl, o, 0);
        fire_global_triggers(TR_CREATURE_DIES, o, last_ctrl, 0);
        ob.controller = ob.owner;
    }
    else if(was_bf)
    {
        fire_triggers(TR_LTB, o, last_ctrl, o, 0);
    }
}

void Game::draw(int p, int n)
{
    for(int i = 0; i < n; ++i)
    {
        Player& P = pl[p];
        if(P.lib_n == 0)
        {
            P.drew_from_empty = true;
            return;
        }
        int o = P.lib[P.lib_n - 1];
        move_to(o, Z_HAND);
        emit(EV_DRAW, p, o, 1);
    }
}

void Game::enter_battlefield(int o, int controller, bool tapped)
{
    move_to(o, Z_BATTLEFIELD);
    Obj& ob = obj[o];
    const CardDef& d = g_cards[ob.card];
    ob.controller = uint8_t(controller);
    ob.base_ctrl = uint8_t(controller);
    ob.tapped = tapped || (d.flags & CDF_ETB_TAPPED);
    ob.ready_mask = 0;
    ob.counters = int8_t(d.etb_counters);
    if(d.flags & CDF_ETB_X_COUNTERS) ob.counters = int8_t(ob.counters + ob.x_value);
    ob.echo_due = (d.flags & CDF_ECHO) != 0;
    emit(EV_ZONE, controller, o, Z_BATTLEFIELD);
    fire_triggers(TR_ETB, o, controller, o, 0);
    if(d.types & TY_LAND) fire_global_triggers(TR_LAND_ENTERS, o, controller, 0);
}

void Game::create_token(int card, int p, int n)
{
    for(int i = 0; i < n; ++i)
    {
        int o = new_obj(card, p);
        if(o < 0) return;
        obj[o].token = true;
        obj[o].zone = Z_NONE;
        enter_battlefield(o, p, false);
    }
}

// ------------------------------------------------------------------ characteristics

uint16_t Game::types(int o) const
{
    return g_cards[obj[o].card].types;
}

uint8_t Game::colors(int o) const
{
    return g_cards[obj[o].card].colors;
}

static bool has_subtype(const CardDef& d, const char* sub)
{
    const char* t = d.type_line;
    // search after the dash
    const char* dash = nullptr;
    for(const char* q = t; *q; ++q)
    {
        if(q[0] == '-' && q[1] == ' ') { dash = q; break; }
        if((unsigned char)q[0] == 0xE2) { dash = q; break; }
    }
    if(!dash) return false;
    int sl = str_len(sub);
    for(const char* q = dash; *q; ++q)
    {
        bool start = q == dash || q[-1] == ' ';
        if(!start) continue;
        int i = 0;
        while(i < sl && q[i] == sub[i]) ++i;
        if(i == sl && (q[i] == 0 || q[i] == ' ')) return true;
    }
    return false;
}

static int popcount8(uint8_t v)
{
    int c = 0;
    while(v) { c += v & 1; v >>= 1; }
    return c;
}

bool Game::matches(int o, const Filter& f, int you, int self) const
{
    const Obj& ob = obj[o];
    const CardDef& d = g_cards[ob.card];
    uint16_t ty = d.types;
    if(f.types_any && !(ty & f.types_any)) return false;
    if(ty & f.types_not) return false;
    uint8_t c = d.colors;
    if(f.colors_any && !(c & f.colors_any)) return false;
    if(c & f.colors_not) return false;
    if(f.ctrl == CTRL_YOU && ob.controller != you) return false;
    if(f.ctrl == CTRL_OPP && ob.controller == you) return false;
    if(f.land_sub && !(d.land_sub & f.land_sub)) return false;
    uint16_t fl = f.flags;
    if(fl)
    {
        bool on_bf = ob.zone == Z_BATTLEFIELD;
        if(fl & (F_FLYING | F_NONFLYING))
        {
            bool fly = (on_bf ? keywords(o) : d.kw) & KW_FLYING;
            if((fl & F_FLYING) && !fly) return false;
            if((fl & F_NONFLYING) && fly) return false;
        }
        if((fl & F_TAPPED) && !ob.tapped) return false;
        if((fl & F_UNTAPPED) && ob.tapped) return false;
        if((fl & F_ATTACKING) && !ob.attacking) return false;
        if((fl & F_BLOCKING) && ob.blocking < 0) return false;
        if((fl & F_ATK_OR_BLK) && !ob.attacking && ob.blocking < 0) return false;
        if((fl & F_BLOCKED) && !(ob.attacking && ob.blocked)) return false;
        if((fl & F_OTHER) && o == self) return false;
        if((fl & F_NONBASIC) && (ty & TY_BASIC)) return false;
        if((fl & F_NONTOKEN) && ob.token) return false;
        if((fl & F_COLORLESS) && c != 0) return false;
        if((fl & F_WALL) && !(ty & TY_WALL)) return false;
        if((fl & F_NONWALL) && (ty & TY_WALL)) return false;
        if((fl & F_MULTICOLOR) && popcount8(c) < 2) return false;
    }
    if(f.max_power >= 0 && power(o) > f.max_power) return false;
    if(f.min_power >= 0 && power(o) < f.min_power) return false;
    if(f.max_cmc >= 0 && d.cmc > f.max_cmc) return false;
    if(f.subtype && !has_subtype(d, g_subtypes[f.subtype])) return false;
    return true;
}

int Game::power(int o) const
{
    const Obj& ob = obj[o];
    const CardDef& d = g_cards[ob.card];
    int p = ob.set_power != -128 ? ob.set_power : d.power;
    p += ob.counters + ob.eot_power;
    if(ob.zone != Z_BATTLEFIELD) return p;
    for(int i = 0; i < bf_n; ++i)
    {
        int s = bf[i];
        const CardDef& sd = g_cards[obj[s].card];
        for(int a = 0; a < sd.ab_count; ++a)
        {
            const Ability& ab = g_abilities[sd.ab_start + a];
            if(ab.kind != AK_STATIC) continue;
            for(int e = 0; e < ab.eff_count; ++e)
            {
                const Effect& ef = g_effects[ab.eff_start + e];
                if(ef.op == S_PUMP_ATTACHED && obj[s].attached_to == o) p += ef.a;
                else if(ef.op == S_ANTHEM && matches(o, g_filters[ef.filter], obj[s].controller, s)) p += ef.a;
                else if(ef.op == S_SELF_PUMP_PER && s == o)
                {
                    int cnt = 0;
                    for(int j = 0; j < bf_n; ++j)
                        if(matches(bf[j], g_filters[ef.filter], obj[s].controller, s)) ++cnt;
                    p += ef.a * cnt;
                }
            }
        }
    }
    return p;
}

int Game::toughness(int o) const
{
    const Obj& ob = obj[o];
    const CardDef& d = g_cards[ob.card];
    int t = ob.set_tough != -128 ? ob.set_tough : d.toughness;
    t += ob.counters + ob.eot_tough;
    if(ob.zone != Z_BATTLEFIELD) return t;
    for(int i = 0; i < bf_n; ++i)
    {
        int s = bf[i];
        const CardDef& sd = g_cards[obj[s].card];
        for(int a = 0; a < sd.ab_count; ++a)
        {
            const Ability& ab = g_abilities[sd.ab_start + a];
            if(ab.kind != AK_STATIC) continue;
            for(int e = 0; e < ab.eff_count; ++e)
            {
                const Effect& ef = g_effects[ab.eff_start + e];
                if(ef.op == S_PUMP_ATTACHED && obj[s].attached_to == o) t += ef.b;
                else if(ef.op == S_ANTHEM && matches(o, g_filters[ef.filter], obj[s].controller, s)) t += ef.b;
                else if(ef.op == S_SELF_PUMP_PER && s == o)
                {
                    int cnt = 0;
                    for(int j = 0; j < bf_n; ++j)
                        if(matches(bf[j], g_filters[ef.filter], obj[s].controller, s)) ++cnt;
                    t += ef.b * cnt;
                }
            }
        }
    }
    return t;
}

uint32_t Game::keywords(int o) const
{
    const Obj& ob = obj[o];
    const CardDef& d = g_cards[ob.card];
    uint32_t k = d.kw | ob.eot_kw;
    if(ob.zone != Z_BATTLEFIELD) return k;
    uint32_t lose = 0;
    for(int i = 0; i < bf_n; ++i)
    {
        int s = bf[i];
        const CardDef& sd = g_cards[obj[s].card];
        for(int a = 0; a < sd.ab_count; ++a)
        {
            const Ability& ab = g_abilities[sd.ab_start + a];
            if(ab.kind != AK_STATIC) continue;
            for(int e = 0; e < ab.eff_count; ++e)
            {
                const Effect& ef = g_effects[ab.eff_start + e];
                if(!ef.kw) continue;
                if(ef.op == S_PUMP_ATTACHED && obj[s].attached_to == o) k |= ef.kw;
                else if(ef.op == S_LOSE_KW_ATTACHED && obj[s].attached_to == o) lose |= ef.kw;
                else if(ef.op == S_ANTHEM && matches(o, g_filters[ef.filter], obj[s].controller, s)) k |= ef.kw;
            }
        }
    }
    if(ob.cant_block_eot) k |= KW_CANT_BLOCK;
    return k & ~lose;
}

bool Game::summoning_sick(int o) const
{
    const Obj& ob = obj[o];
    if(!is_creature(o)) return false;
    if(ob.ready_mask & (1u << ob.controller)) return false;
    return !(keywords(o) & KW_HASTE);
}

void Game::update_control()
{
    for(int i = 0; i < bf_n; ++i)
    {
        int o = bf[i];
        int c = obj[o].base_ctrl;
        for(int j = 0; j < bf_n; ++j)
        {
            int s = bf[j];
            if(obj[s].attached_to != o) continue;
            const CardDef& sd = g_cards[obj[s].card];
            for(int a = 0; a < sd.ab_count; ++a)
            {
                const Ability& ab = g_abilities[sd.ab_start + a];
                if(ab.kind != AK_STATIC) continue;
                for(int e = 0; e < ab.eff_count; ++e)
                    if(g_effects[ab.eff_start + e].op == S_CONTROL_ATTACHED) c = obj[s].base_ctrl;
            }
        }
        if(c != obj[o].controller)
        {
            obj[o].controller = uint8_t(c);
            obj[o].ready_mask = 0;
            obj[o].attacking = false;
            obj[o].blocking = NO_OBJ;
        }
    }
}

int Game::count_lands(int p) const
{
    int n = 0;
    for(int i = 0; i < bf_n; ++i)
        if(obj[bf[i]].controller == p && is_land(bf[i])) ++n;
    return n;
}

int Game::threat_value(int o) const
{
    const CardDef& d = def(o);
    int v = d.cmc * 2;
    if(d.types & TY_CREATURE)
    {
        uint32_t k = keywords(o);
        v += power(o) * 3 + toughness(o) * 2;
        if(k & KW_FLYING) v += power(o) * 2;
        if(k & (KW_FIRST_STRIKE | KW_TRAMPLE | KW_SHADOW | KW_FEAR | KW_UNBLOCKABLE)) v += 3;
        if(d.ab_count) v += 2;
    }
    else if(d.types & TY_LAND)
    {
        v = 3;
    }
    else
    {
        v += 4;
    }
    return v;
}

// ------------------------------------------------------------------ mana

namespace
{
    struct ManaSrc
    {
        int16_t o;
        int16_t ab[3];     // global ability indices
        uint8_t mask[3];   // color mask produced (0 = colorless)
        uint8_t amt[3];
        uint8_t pain[3];
        uint8_t nopt;
        uint8_t rank;
    };

    constexpr int MAX_SRC = 40;

    struct Solver
    {
        ManaSrc src[MAX_SRC];
        int n = 0;
        int8_t use[MAX_SRC];     // chosen option, -1 unused
        int8_t color[MAX_SRC];   // chosen color (mana index)
        int pips[16];
        int npips = 0;
        int generic = 0;
        int iters = 0;

        int generic_available() const
        {
            int total = 0;
            for(int i = 0; i < n; ++i)
            {
                if(use[i] >= 0) continue;
                int best = 0;
                for(int k = 0; k < src[i].nopt; ++k)
                    if(src[i].amt[k] > best) best = src[i].amt[k];
                total += best;
            }
            return total;
        }

        bool solve(int pi, int surplus)
        {
            if(++iters > 4000) return false;
            if(pi == npips) return generic_available() + surplus >= generic;
            int c = pips[pi];
            for(int i = 0; i < n; ++i)
            {
                if(use[i] >= 0) continue;
                for(int k = 0; k < src[i].nopt; ++k)
                {
                    if(!(src[i].mask[k] & (1 << c))) continue;
                    use[i] = int8_t(k);
                    color[i] = int8_t(c);
                    if(solve(pi + 1, surplus + src[i].amt[k] - 1)) return true;
                    use[i] = -1;
                }
            }
            return false;
        }
    };
}

static int src_rank(const Game& g, int o, int nopt, const uint8_t* mask, const uint8_t* pain)
{
    int r = 0;
    if(g.is_creature(o)) r += 40;
    if(!g.is_land(o)) r += 10;
    int colors = 0;
    for(int k = 0; k < nopt; ++k)
    {
        uint8_t m = mask[k];
        while(m) { colors += m & 1; m >>= 1; }
        if(pain[k]) r += 2;
    }
    return r + colors * 3;
}

static void build_sources(const Game& g, int p, int exclude, Solver& s)
{
    s.n = 0;
    for(int i = 0; i < g.bf_n && s.n < MAX_SRC; ++i)
    {
        int o = g.bf[i];
        const Obj& ob = g.obj[o];
        if(o == exclude || ob.controller != p || ob.tapped || ob.phased_out) continue;
        const CardDef& d = g_cards[ob.card];
        ManaSrc ms;
        ms.o = int16_t(o);
        ms.nopt = 0;
        for(int a = 0; a < d.ab_count && ms.nopt < 3; ++a)
        {
            int gi = d.ab_start + a;
            const Ability& ab = g_abilities[gi];
            if(ab.kind != AK_MANA) continue;
            if(ab.cost_flags != CF_TAP || ab.cost_life) continue;
            bool free_mana = true;
            for(int m = 0; m < MANA_TYPES; ++m) if(ab.cost.n[m]) free_mana = false;
            if(!free_mana) continue;
            if(g.summoning_sick(o)) continue;
            const Effect& ef = g_effects[ab.eff_start];
            if(ef.op != OP_ADD_MANA) continue;
            ms.ab[ms.nopt] = int16_t(gi);
            ms.mask[ms.nopt] = ef.a == 0 ? uint8_t(1 << MC) : uint8_t(ef.a);
            ms.amt[ms.nopt] = uint8_t(ef.b > 0 ? ef.b : 1);
            ms.pain[ms.nopt] = ab.eff_count > 1 ? 1 : 0;
            ++ms.nopt;
        }
        if(ms.nopt)
        {
            ms.rank = uint8_t(src_rank(g, o, ms.nopt, ms.mask, ms.pain));
            s.src[s.n++] = ms;
        }
    }
    // sort by rank (cheapest-to-use first)
    for(int i = 1; i < s.n; ++i)
    {
        ManaSrc t = s.src[i];
        int j = i - 1;
        while(j >= 0 && s.src[j].rank > t.rank) { s.src[j + 1] = s.src[j]; --j; }
        s.src[j + 1] = t;
    }
}

bool Game::pay_mana_auto(int p, const Mana& cost, int x, int exclude, bool commit)
{
    int need[5];
    for(int c = 0; c < 5; ++c) need[c] = cost.n[c];
    int generic = cost.n[MC] + x * cost.x;

    // pool first
    uint8_t pool[MANA_TYPES];
    for(int m = 0; m < MANA_TYPES; ++m) pool[m] = pl[p].pool[m];
    for(int c = 0; c < 5; ++c)
    {
        int u = need[c] < pool[c] ? need[c] : pool[c];
        need[c] -= u;
        pool[c] = uint8_t(pool[c] - u);
    }
    int pool_left = 0;
    for(int m = 0; m < MANA_TYPES; ++m) pool_left += pool[m];
    int gen_after_pool = generic - pool_left;
    if(gen_after_pool < 0) gen_after_pool = 0;

    Solver s;
    build_sources(*this, p, exclude, s);
    s.npips = 0;
    for(int c = 0; c < 5; ++c)
        for(int k = 0; k < need[c] && s.npips < 16; ++k) s.pips[s.npips++] = c;
    s.generic = gen_after_pool;
    for(int i = 0; i < s.n; ++i) { s.use[i] = -1; s.color[i] = -1; }
    if(!s.solve(0, 0)) return false;
    if(!commit) return true;

    // tap colored sources
    for(int i = 0; i < s.n; ++i)
    {
        if(s.use[i] < 0) continue;
        int k = s.use[i];
        activate_mana_ability(p, s.src[i].o, s.src[i].ab[k], s.color[i]);
    }
    // generic: use remaining sources, preferring painless options
    auto pool_total = [&]() { int t = 0; for(int m = 0; m < MANA_TYPES; ++m) t += pl[p].pool[m]; return t; };
    auto colored_reserved = [&]() { int t = 0; for(int c = 0; c < 5; ++c) t += cost.n[c]; return t; };
    for(int i = 0; i < s.n && pool_total() < colored_reserved() + generic; ++i)
    {
        if(s.use[i] >= 0) continue;
        int best = 0;
        for(int k = 1; k < s.src[i].nopt; ++k)
        {
            bool better = s.src[i].pain[k] < s.src[i].pain[best] ||
                    (s.src[i].pain[k] == s.src[i].pain[best] && s.src[i].amt[k] > s.src[i].amt[best]);
            if(better) best = k;
        }
        uint8_t m = s.src[i].mask[best];
        int col = MC;
        for(int c = 0; c < MANA_TYPES; ++c) if(m & (1 << c)) { col = c; break; }
        activate_mana_ability(p, s.src[i].o, s.src[i].ab[best], col);
    }
    // spend from pool
    Player& P = pl[p];
    for(int c = 0; c < 5; ++c) P.pool[c] = uint8_t(P.pool[c] - cost.n[c]);
    int g = generic;
    // spend colorless first, then colors with most left
    while(g > 0)
    {
        int bestm = -1;
        if(P.pool[MC]) bestm = MC;
        else
        {
            for(int c = 0; c < 5; ++c)
                if(P.pool[c] && (bestm < 0 || P.pool[c] > P.pool[bestm])) bestm = c;
        }
        if(bestm < 0) break;
        --P.pool[bestm];
        --g;
    }
    return true;
}

void Game::activate_mana_ability(int p, int o, int ab_index, int color_choice)
{
    const Ability& ab = g_abilities[ab_index];
    if(ab.cost_flags & CF_TAP) obj[o].tapped = true;
    for(int e = 0; e < ab.eff_count; ++e)
    {
        const Effect& ef = g_effects[ab.eff_start + e];
        if(ef.op == OP_ADD_MANA)
        {
            int col = color_choice;
            if(ef.a == 0) col = MC;
            else if(!(ef.a & (1 << col)))
            {
                for(int c = 0; c < 5; ++c) if(ef.a & (1 << c)) { col = c; break; }
            }
            int amt = ef.b > 0 ? ef.b : 1;
            pl[p].pool[col] = uint8_t(pl[p].pool[col] + amt);
        }
        else if(ef.op == OP_DAMAGE_SELF_CTRL)
        {
            // pain lands only hurt when producing colored mana
            if(color_choice != MC || (ef.flags & 1)) deal_damage(o, player_tgt(p), ef.a, false);
        }
    }
}

bool Game::can_pay(int p, const Mana& cost, int x, int exclude) const
{
    return const_cast<Game*>(this)->pay_mana_auto(p, cost, x, exclude, false);
}

int Game::max_x(int p, const Mana& cost, int exclude) const
{
    int x = 0;
    while(x < 30 && can_pay(p, cost, x + 1, exclude)) ++x;
    return x;
}

int Game::available_mana(int p) const
{
    Mana m = {};
    m.x = 1;
    return max_x(p, m, -1);
}

bool Game::pay_cost(int p, const Mana& cost, int x, int exclude)
{
    return pay_mana_auto(p, cost, x, exclude, true);
}

// ------------------------------------------------------------------ text helpers

const char* Game::step_name() const
{
    switch(step)
    {
    case ST_UNTAP: return "Untap";
    case ST_UPKEEP: return "Upkeep";
    case ST_DRAW: return "Draw";
    case ST_MAIN1: return "Main 1";
    case ST_BEGIN_COMBAT: return "Combat";
    case ST_ATTACKERS: return "Attack";
    case ST_BLOCKERS: return "Block";
    case ST_FIRST_DAMAGE: return "1st Strike";
    case ST_DAMAGE: return "Damage";
    case ST_END_COMBAT: return "End Combat";
    case ST_MAIN2: return "Main 2";
    case ST_END: return "End";
    case ST_CLEANUP: return "Cleanup";
    }
    return "";
}

void Game::describe_target(int16_t tgt, char* buf, int n) const
{
    buf[0] = 0;
    if(is_player_tgt(tgt))
    {
        str_copy(buf, tgt_player(tgt) == 0 ? "You" : "Opponent", n);
    }
    else if(tgt >= 0)
    {
        str_copy(buf, g_cards[obj[tgt].card].name, n);
    }
}

}
