// Duel Days '98 - heuristic AI.
#include "dd_ai.h"

namespace dd
{

namespace
{
    bool mine(const Game& g, int me, int16_t t)
    {
        if(is_player_tgt(t)) return tgt_player(t) == me;
        if(t < 0) return false;
        const Obj& o = g.obj[t];
        if(o.zone == Z_BATTLEFIELD || o.zone == Z_STACK) return o.controller == me;
        return o.owner == me;
    }

    int creature_value(const Game& g, int o)
    {
        return g.threat_value(o);
    }

    bool is_bad_kw(uint32_t kw)
    {
        return kw & (KW_CANT_ATTACK | KW_CANT_BLOCK | KW_NO_UNTAP | KW_DEFENDER);
    }
}

// Score of applying ability `ability` with target `tgt` in slot `slot` for
// player `me`. Positive = good for me.
int AiController::target_score(const Game& g, int me, int ability, int slot, int16_t tgt)
{
    if(ability < 0) return 0;
    const Ability& ab = g_abilities[ability];
    int score = 0;
    bool own = mine(g, me, tgt);
    int sign = own ? -1 : 1;
    bool is_player = is_player_tgt(tgt);
    int opp_life = g.pl[1 - me].life;

    for(int e = 0; e < ab.eff_count; ++e)
    {
        const Effect& ef = g_effects[ab.eff_start + e];
        bool refers = (slot == 0 && (ef.ref == R_T0 || ef.ref == R_T0_CONTROLLER)) || (slot == 1 && ef.ref == R_T1);
        // auras: statics apply to the target
        if(ab.kind == AK_SPELL && slot == 0 && (ef.op == S_PUMP_ATTACHED || ef.op == S_CONTROL_ATTACHED))
            refers = true;
        if(!refers) continue;
        int a = ef.a;
        if(a == V_X || a == V_HALF_X) a = 3;
        if(a < -50) a = 2;
        int b = ef.b;
        if(b < -50) b = 2;
        bool via_ctrl = ef.ref == R_T0_CONTROLLER;
        if(via_ctrl && !is_player)
        {
            // effect hits the controller of the target
            own = g.obj[tgt].controller == me;
            sign = own ? -1 : 1;
        }
        switch(ef.op)
        {
        case OP_DAMAGE:
            if(is_player || via_ctrl)
            {
                score += sign * (a >= opp_life && !own ? 1000 : a * 2);
            }
            else
            {
                int left = g.toughness(tgt) - g.obj[tgt].damage;
                if(a >= left) score += sign * (creature_value(g, tgt) + 5);
                else score += sign * 1 - (own ? 0 : 3);
            }
            break;
        case OP_DESTROY:
        case OP_EXILE:
            if(!is_player)
            {
                int v = g.is_land(tgt) ? 6 : creature_value(g, tgt) + 4;
                if(ef.op == OP_DESTROY && g.obj[tgt].regen && !ef.b) v = 1;
                score += sign * v;
            }
            break;
        case OP_BOUNCE:
            if(!is_player)
            {
                if(g.obj[tgt].zone == Z_STACK) score += sign * (g.def(tgt).cmc * 3);
                else if(g.obj[tgt].token) score += sign * (creature_value(g, tgt) + 4);
                else score += sign * (g.def(tgt).cmc * 2 + 1);
            }
            break;
        case OP_TAP:
            if(!is_player && !g.obj[tgt].tapped) score += sign * (g.is_creature(tgt) ? 2 + g.power(tgt) : 1);
            else score -= 2;
            break;
        case OP_UNTAP:
            if(!is_player && g.obj[tgt].tapped) score += own ? 3 : -3;
            else score -= 2;
            break;
        case OP_PUMP:
        case OP_SET_PT:
            if(!is_player)
            {
                if(ef.op == OP_PUMP && (a < 0 || b < 0))
                {
                    int left = g.toughness(tgt) - g.obj[tgt].damage + b;
                    if(left <= 0) score += sign * (creature_value(g, tgt) + 4);
                    else score += sign * (-a - b);
                }
                else
                {
                    bool fighting = g.obj[tgt].attacking || g.obj[tgt].blocking >= 0;
                    if(!fighting) score -= 10;
                    score += own ? (a + b + (fighting ? 4 : 0)) : -(a + b + 6);
                }
            }
            break;
        case OP_GRANT:
            if(!is_player)
            {
                bool fighting = g.obj[tgt].attacking || g.obj[tgt].blocking >= 0 || g.step < ST_ATTACKERS;
                if(is_bad_kw(ef.kw)) score += sign * 4;
                else score += own ? (fighting ? 3 : -5) : -6;
                if(own && (g.keywords(tgt) & ef.kw) == ef.kw) score -= 10;
            }
            break;
        case OP_COUNTER:
        case OP_COUNTER_UNLESS:
            if(!is_player) score += sign * (g.def(tgt).cmc * 3 + 3);
            break;
        case OP_REGEN:
            if(!is_player)
            {
                bool danger = g.obj[tgt].damage >= g.toughness(tgt) - 1 || g.obj[tgt].attacking || g.obj[tgt].blocking >= 0;
                score += own ? (danger && !g.obj[tgt].regen ? 5 : -5) : -6;
            }
            break;
        case OP_GAIN_LIFE:
            score += own ? a + 1 : -a - 2;
            break;
        case OP_LOSE_LIFE:
            score += own ? -a - 2 : (a >= opp_life ? 1000 : a * 2);
            break;
        case OP_DRAW:
            score += own ? a * 4 : -a * 4;
            break;
        case OP_DISCARD:
        case OP_DISCARD_HAND:
        case OP_MILL:
            if(is_player) score += own ? -6 : 4 + (g.pl[tgt_player(tgt)].hand_n > 0 ? 3 : -4);
            break;
        case OP_GY_TO_HAND:
        case OP_REANIMATE:
            if(!is_player) score += (g.obj[tgt].owner == me || ef.op == OP_REANIMATE) ? g.def(tgt).cmc * 3 + 2 : -2;
            break;
        case OP_GAIN_CONTROL:
        case S_CONTROL_ATTACHED:
            if(!is_player) score += own ? -20 : creature_value(g, tgt) * 2;
            break;
        case OP_PREVENT:
            score += own ? 2 : -3;
            break;
        case OP_COUNTERS:
            if(!is_player) score += (a > 0) == own ? 4 + (a < 0 ? -a : a) : -6;
            break;
        case OP_CANT_BLOCK:
            score += own ? -3 : 2;
            break;
        case S_PUMP_ATTACHED:
            if(!is_player)
            {
                bool bad = a + b < 0 || is_bad_kw(ef.kw);
                if(bad) score += sign * (creature_value(g, tgt) / 2 + 4);
                else score += own ? 6 + a + b : -10;
            }
            break;
        case OP_SAC_PERM:
            score += own ? -5 : 6;
            break;
        default:
            break;
        }
    }
    return score;
}

int AiController::choose(Game& g, const Decision& d, int* out)
{
    if(g.turn != last_turn_)
    {
        last_turn_ = g.turn;
        for(int i = 0; i < MAX_OBJ; ++i) activations_[i] = 0;
    }
    out[0] = 0;
    switch(d.type)
    {
    case D_PRIORITY: out[0] = choose_priority(g, d); return 1;
    case D_TARGET: out[0] = choose_target(g, d); return 1;
    case D_CARD: out[0] = choose_card(g, d); return 1;
    case D_MODE: out[0] = choose_mode(g, d); return 1;
    case D_COLOR: out[0] = choose_color(g, d); return 1;
    case D_NUMBER: out[0] = d.nopts - 1; return 1;
    case D_YESNO: out[0] = 0; return 1;
    case D_MULLIGAN: out[0] = mulligan(g, d) ? 0 : 1; return 1;
    case D_ATTACKERS: choose_attackers(g, d, out); return d.nopts;
    case D_BLOCKERS: choose_blockers(g, d, out); return d.nopts;
    }
    return 1;
}

bool AiController::mulligan(Game& g, const Decision& d)
{
    const Player& P = g.pl[d.player];
    int lands = 0;
    for(int i = 0; i < P.hand_n; ++i) if(g.def(P.hand[i]).types & TY_LAND) ++lands;
    if(P.hand_n <= 5) return false;
    return lands < 2 || lands > 5;
}

int AiController::score_spell_ability(Game& g, int me, int src, int ability)
{
    const Ability& ab = g_abilities[ability];
    int16_t buf[MAX_OPTS];
    int score = 0;
    for(int s = 0; s < ab.ntgt; ++s)
    {
        int n = g.legal_targets(me, ab.tgt[s], src, buf, MAX_OPTS);
        int best = -1000;
        for(int i = 0; i < n; ++i)
        {
            int v = target_score(g, me, ability, s, buf[i]);
            if(v > best) best = v;
        }
        if(n == 0) return -1000;
        score += best;
    }
    // non-targeted effects
    for(int e = 0; e < ab.eff_count; ++e)
    {
        const Effect& ef = g_effects[ab.eff_start + e];
        int a = ef.a < -50 ? 2 : ef.a;
        const Filter& f = g_filters[ef.filter];
        switch(ef.op)
        {
        case OP_DESTROY_ALL:
        case OP_BOUNCE_ALL:
        case OP_DAMAGE_ALL:
        {
            int v = 0;
            for(int i = 0; i < g.bf_n; ++i)
            {
                int o = g.bf[i];
                if(!g.matches(o, f, me, src)) continue;
                if(ef.op == OP_DAMAGE_ALL && (!g.is_creature(o) || g.toughness(o) - g.obj[o].damage > a)) continue;
                int val = g.is_land(o) ? 5 : g.threat_value(o);
                v += g.ctrl(o) == me ? -val : val;
            }
            if(ef.op == OP_DAMAGE_ALL && (ef.flags & 1))
            {
                if(g.pl[me].life <= a) v -= 1000;
                else v += a * (g.pl[1 - me].life <= a ? 500 : 1);
            }
            if(ef.op == OP_DAMAGE_ALL && (ef.flags & 2)) v += g.pl[1 - me].life <= a ? 1000 : a * 2;
            score += v - 6;
            break;
        }
        case OP_DRAW:
            if(ef.ref == R_YOU) score += a * 5;
            else if(ef.ref == R_EACH_OPP) score -= a * 4;
            break;
        case OP_DELAYED_DRAW: score += 2; break;
        case OP_GAIN_LIFE: if(ef.ref == R_YOU) score += g.pl[me].life < 10 ? a * 2 : a / 2; break;
        case OP_LOSE_LIFE: if(ef.ref == R_EACH_OPP) score += a * 2; else if(ef.ref == R_YOU) score -= a; break;
        case OP_DAMAGE:
            if(ef.ref == R_EACH_OPP) score += g.pl[1 - me].life <= a ? 1000 : a * 2;
            else if(ef.ref == R_YOU) score -= a * 2;
            break;
        case OP_DISCARD: if(ef.ref == R_EACH_OPP) score += g.pl[1 - me].hand_n ? 5 : -3; break;
        case OP_TOKEN: score += 6 * (a > 0 ? a : 1); break;
        case OP_PUMP_ALL:
        case OP_GRANT_ALL:
        {
            int cnt = 0;
            for(int i = 0; i < g.bf_n; ++i)
            {
                int o = g.bf[i];
                if(!g.is_creature(o) || !g.matches(o, f, me, src)) continue;
                bool fighting = g.obj[o].attacking || g.obj[o].blocking >= 0;
                if(g.ctrl(o) == me && fighting) ++cnt;
                if(g.ctrl(o) != me && fighting) --cnt;
            }
            score += cnt > 0 ? cnt * 4 : -10;
            break;
        }
        case OP_FOG:
        {
            int incoming = 0;
            for(int i = 0; i < g.bf_n; ++i)
                if(g.obj[g.bf[i]].attacking && g.ctrl(g.bf[i]) != me && !g.obj[g.bf[i]].blocked) incoming += g.power(g.bf[i]);
            score += (g.step == ST_BLOCKERS && incoming >= 4) ? incoming * 2 : -20;
            break;
        }
        case OP_SEARCH: score += 6; break;
        case OP_UNTAP_ALL: score -= 4; break;
        case OP_TAP_ALL:
            score += (g.active != me && g.step <= ST_BEGIN_COMBAT) ? 4 : -6;
            break;
        case OP_ADD_MANA: score -= 3; break;
        case OP_SAC_PERM: if(ef.ref == R_EACH_OPP) score += 6; else if(ef.ref == R_YOU) score -= 6; break;
        case OP_SAC_SELF: score -= 1; break;
        default: break;
        }
    }
    return score;
}

int AiController::score_option(Game& g, int me, const Option& op)
{
    switch(op.kind)
    {
    case O_PASS:
        return 0;
    case O_PLAY_LAND:
    {
        // prefer lands that produce colors needed by cards in hand
        const CardDef& ld = g.def(op.a);
        int s = 1000;
        const Player& P = g.pl[me];
        for(int i = 0; i < P.hand_n; ++i)
        {
            const CardDef& cd = g.def(P.hand[i]);
            for(int c = 0; c < 5; ++c)
                if(cd.cost.n[c] && (ld.land_sub & (1 << c))) s += 3;
        }
        if(ld.flags & CDF_ETB_TAPPED) s -= 2;
        return s;
    }
    case O_CAST:
    {
        const CardDef& cd = g.def(op.a);
        bool main = g.step == ST_MAIN1 || g.step == ST_MAIN2;
        if(cd.types & TY_AURA)
        {
            int best = -1000;
            for(int a = 0; a < cd.ab_count; ++a)
                if(g_abilities[cd.ab_start + a].kind == AK_SPELL)
                    best = score_spell_ability(g, me, op.a, cd.ab_start + a);
            return best > 0 ? 30 + best : -1;
        }
        if(cd.types & (TY_CREATURE | TY_ARTIFACT | TY_ENCHANTMENT))
        {
            if(!main && !(cd.flags & CDF_FLASH)) return -1;
            if(cd.cost.x && g.max_x(me, cd.cost, -1) < 1) return -1;
            int s = 50 + cd.cmc * 10;
            if(cd.types & TY_CREATURE) s += cd.power + cd.toughness;
            // don't play a second copy of a legend
            if(cd.types & TY_LEGENDARY)
                for(int i = 0; i < g.bf_n; ++i) if(g.obj[g.bf[i]].card == g.obj[op.a].card) return -1;
            // pay-each-upkeep cards are ok
            return s;
        }
        // instants / sorceries
        int best = -1000;
        for(int a = 0; a < cd.ab_count; ++a)
        {
            if(g_abilities[cd.ab_start + a].kind != AK_SPELL) continue;
            int v = score_spell_ability(g, me, op.a, cd.ab_start + a);
            if(v > best) best = v;
        }
        if(cd.cost.x && g.max_x(me, cd.cost, -1) < 2) best -= 8;
        if(best <= 2) return -1;
        // counterspells only when something to counter; burn to face prefer end of opponent turn
        return 20 + best;
    }
    case O_ACTIVATE:
    {
        const Ability& ab = g_abilities[op.b];
        if(activations_[op.a] >= 4) return -1;
        bool from_hand = ab.flags & AF_FROM_HAND;
        if(from_hand)
        {
            // cycling: only with plenty of lands, at opponent's end step
            if(g.count_lands(me) >= 5 && g.active != me && g.step == ST_END) return 5;
            return -1;
        }
        int v = score_spell_ability(g, me, op.a, op.b);
        // self-referencing pumps / regeneration
        for(int e = 0; e < ab.eff_count; ++e)
        {
            const Effect& ef = g_effects[ab.eff_start + e];
            if(ef.ref != R_SELF) continue;
            int o = op.a;
            bool fighting = g.obj[o].attacking || g.obj[o].blocking >= 0;
            if(ef.op == OP_PUMP || ef.op == OP_GRANT)
                v += (fighting && g.step == ST_BLOCKERS) ? 3 : -20;
            else if(ef.op == OP_REGEN)
            {
                bool danger = false;
                if(g.obj[o].regen) danger = false;
                else if(g.obj[o].damage >= g.toughness(o)) danger = true;
                else if(g.step == ST_BLOCKERS && fighting)
                {
                    int incoming = 0;
                    for(int i = 0; i < g.bf_n; ++i)
                    {
                        int q = g.bf[i];
                        if(g.obj[q].blocking == o || (g.obj[o].blocking == q)) incoming += g.power(q);
                    }
                    danger = incoming >= g.toughness(o) - g.obj[o].damage;
                }
                v += danger ? 20 : -20;
            }
            else if(ef.op == OP_SAC_SELF) v -= 4;
        }
        if(ab.cost_flags & CF_SAC_SELF) v -= 3;
        if(ab.cost_flags & CF_TAP)
        {
            // tapping a creature that could attack is costly on our own turn before combat
            if(g.is_creature(op.a) && g.active == me && g.step < ST_ATTACKERS && g.can_attack_now(op.a)) v -= 4;
        }
        return v > 2 ? 10 + v : -1;
    }
    default:
        return -1;
    }
}

int AiController::choose_priority(Game& g, const Decision& d)
{
    int me = d.player;
    int best = 0;
    int best_i = 0;
    for(int i = 1; i < d.nopts; ++i)
    {
        int s = score_option(g, me, d.opts[i]);
        if(skill == 0 && d.opts[i].kind == O_ACTIVATE) s = -1;
        if(s > best)
        {
            best = s;
            best_i = i;
        }
    }
    if(best_i && d.opts[best_i].kind == O_ACTIVATE) ++activations_[d.opts[best_i].a];
    return best_i;
}

int AiController::choose_target(Game& g, const Decision& d)
{
    int best = -100000;
    int bi = 0;
    for(int i = 0; i < d.nopts; ++i)
    {
        int v = target_score(g, d.player, d.ability, d.natk, d.opts[i].a);
        if(v > best)
        {
            best = v;
            bi = i;
        }
    }
    return bi;
}

int AiController::choose_mode(Game& g, const Decision& d)
{
    int best = -100000;
    int bi = 0;
    for(int i = 0; i < d.nopts; ++i)
    {
        int v = score_spell_ability(g, d.player, d.source, d.opts[i].a);
        if(v > best)
        {
            best = v;
            bi = i;
        }
    }
    return bi;
}

int AiController::choose_color(Game& g, const Decision& d)
{
    int need[5] = {};
    const Player& P = g.pl[d.player];
    for(int i = 0; i < P.hand_n; ++i)
        for(int c = 0; c < 5; ++c) need[c] += g.def(P.hand[i]).cost.n[c];
    int bi = 0;
    for(int i = 0; i < d.nopts; ++i)
        if(need[d.opts[i].a] > need[d.opts[bi].a]) bi = i;
    return bi;
}

int AiController::choose_card(Game& g, const Decision& d)
{
    const char* pr = d.prompt ? d.prompt : "";
    bool worst = pr[0] == 'D' || (pr[0] == 'S' && pr[1] == 'a');   // Discard / Sacrifice
    int me = d.player;
    int bi = 0;
    int best = -100000;
    int lands_bf = g.count_lands(me);
    for(int i = 0; i < d.nopts; ++i)
    {
        if(d.opts[i].kind == O_PASS) continue;
        int o = d.opts[i].a;
        const CardDef& cd = g.def(o);
        int v;
        if(cd.types & TY_LAND) v = lands_bf >= 5 ? 1 : 25 - lands_bf * 3;
        else if(g.obj[o].zone == Z_BATTLEFIELD) v = g.threat_value(o) + (g.obj[o].token ? -3 : 0);
        else v = 10 + cd.cmc * 2 + ((cd.types & TY_CREATURE) ? cd.power + cd.toughness : 0);
        if(g.obj[o].zone == Z_BATTLEFIELD && g.ctrl(o) != me) v = -v;
        if(worst) v = -v;
        if(v > best)
        {
            best = v;
            bi = i;
        }
    }
    return bi;
}

void AiController::choose_attackers(Game& g, const Decision& d, int* out)
{
    int me = d.player;
    int them = 1 - me;
    int16_t blockers[MAX_BF];
    int nb = 0;
    for(int i = 0; i < g.bf_n; ++i)
    {
        int o = g.bf[i];
        if(g.ctrl(o) == them && g.is_creature(o) && !g.obj[o].tapped && !(g.keywords(o) & KW_CANT_BLOCK)) blockers[nb++] = int16_t(o);
    }
    // total potential damage if nothing is blocked
    int total = 0;
    for(int i = 0; i < d.nopts; ++i) total += g.power(d.opts[i].a);
    bool alpha = total >= g.pl[them].life + nb * 2 && nb <= 1;

    // opponent's counterattack threat
    int their_power = 0;
    for(int i = 0; i < g.bf_n; ++i)
    {
        int o = g.bf[i];
        if(g.ctrl(o) == them && g.is_creature(o) && !(g.keywords(o) & (KW_DEFENDER | KW_CANT_ATTACK))) their_power += g.power(o);
    }
    bool defensive = their_power >= g.pl[me].life;

    for(int i = 0; i < d.nopts; ++i)
    {
        int a = d.opts[i].a;
        int pa = g.power(a);
        int ta = g.toughness(a) - g.obj[a].damage;
        out[i] = 0;
        if(pa <= 0) continue;
        if(alpha) { out[i] = 1; continue; }
        bool safe = true;
        bool any_blocker = false;
        for(int k = 0; k < nb; ++k)
        {
            int b = blockers[k];
            // simulate blockability using engine rules: blocker must be able to block
            uint32_t ak = g.keywords(a);
            uint32_t bk = g.keywords(b);
            if((ak & KW_FLYING) && !(bk & (KW_FLYING | KW_REACH))) continue;
            if((ak & KW_SHADOW) != (bk & KW_SHADOW)) continue;
            if(ak & KW_UNBLOCKABLE) continue;
            any_blocker = true;
            int pb = g.power(b);
            int tb = g.toughness(b) - g.obj[b].damage;
            bool b_kills = pb >= ta;
            bool a_kills = pa >= tb;
            if(b_kills && !a_kills) safe = false;
            if(b_kills && a_kills && g.threat_value(a) > g.threat_value(b) + 2) safe = false;
        }
        if(!any_blocker) safe = true;
        if(defensive && !(g.keywords(a) & KW_VIGILANCE) && any_blocker) safe = false;
        if(skill == 0) safe = true;
        out[i] = safe ? 1 : 0;
    }
}

void AiController::choose_blockers(Game& g, const Decision& d, int* out)
{
    int me = d.player;
    for(int i = 0; i < d.nopts; ++i) out[i] = -1;
    // attackers sorted by power desc
    int16_t atk[MAX_BF];
    int na = d.natk;
    for(int i = 0; i < na; ++i) atk[i] = d.atk[i];
    for(int i = 1; i < na; ++i)
    {
        int16_t t = atk[i];
        int j = i - 1;
        while(j >= 0 && g.power(atk[j]) < g.power(t)) { atk[j + 1] = atk[j]; --j; }
        atk[j + 1] = t;
    }
    int incoming = 0;
    for(int i = 0; i < na; ++i) incoming += g.power(atk[i]);
    bool used[MAX_OPTS] = {};
    // the engine validates legality; we check with a light copy of the rules
    auto legal = [&](int b, int a) -> bool {
        uint32_t ak = g.keywords(a);
        uint32_t bk = g.keywords(b);
        if((ak & KW_FLYING) && !(bk & (KW_FLYING | KW_REACH))) return false;
        if((bk & KW_BLOCK_FLYERS_ONLY) && !(ak & KW_FLYING)) return false;
        if((ak & KW_SHADOW) != (bk & KW_SHADOW)) return false;
        if(ak & KW_UNBLOCKABLE) return false;
        if((ak & KW_FEAR) && !(g.colors(b) & CB) && !(g.types(b) & TY_ARTIFACT)) return false;
        return true;
    };
    for(int k = 0; k < na; ++k)
    {
        int a = atk[k];
        int pa = g.power(a);
        int ta = g.toughness(a) - g.obj[a].damage;
        int best = -1;
        int best_score = -1000;
        for(int i = 0; i < d.nopts; ++i)
        {
            if(used[i]) continue;
            int b = d.opts[i].a;
            if(!legal(b, a)) continue;
            int pb = g.power(b);
            int tb = g.toughness(b) - g.obj[b].damage;
            bool b_dies = pa >= tb;
            bool a_dies = pb >= ta;
            int s;
            if(a_dies && !b_dies) s = 100 - g.threat_value(b);
            else if(!b_dies) s = 60 - g.threat_value(b);
            else if(a_dies && g.threat_value(a) >= g.threat_value(b)) s = 40 + g.threat_value(a) - g.threat_value(b);
            else if(incoming >= g.pl[me].life) s = 10 - g.threat_value(b);
            else s = -1000;
            if(s > best_score)
            {
                best_score = s;
                best = i;
            }
        }
        if(best >= 0 && best_score > -1000)
        {
            used[best] = true;
            out[best] = a;
            incoming -= pa;
        }
    }
}

}
