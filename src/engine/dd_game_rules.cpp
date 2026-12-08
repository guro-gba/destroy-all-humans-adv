// Duel Days '98 - rules engine: turns, priority, stack, effects, combat.
#include "dd_game.h"

namespace dd
{

// ------------------------------------------------------------------ events

void Game::emit(EventType t, int player, int o, int amount)
{
    if(!obs) return;
    Event e;
    e.type = t;
    e.player = int16_t(player);
    e.obj = int16_t(o);
    e.amount = int16_t(amount);
    e.text = msg;
    obs->event(*this, e);
}

void Game::log(const char* a, const char* b, const char* c, const char* d)
{
    msg[0] = 0;
    str_cat(msg, a, sizeof(msg));
    if(b) str_cat(msg, b, sizeof(msg));
    if(c) str_cat(msg, c, sizeof(msg));
    if(d) str_cat(msg, d, sizeof(msg));
    emit(EV_MESSAGE, -1, -1, 0);
}

static const char* pname(int p) { return p == 0 ? "You" : "Rival"; }

// ------------------------------------------------------------------ decisions

int Game::ask(Decision& d, int* out)
{
    Controller* c = ctl[d.player];
    if(!c) { out[0] = 0; return 1; }
    int n = c->choose(*this, d, out);
    return n;
}

int Game::ask_one(Decision& d)
{
    if(d.nopts <= 0) return -1;
    int out[MAX_OPTS];
    ask(d, out);
    int r = out[0];
    if(r < 0 || r >= d.nopts) r = 0;
    return r;
}

bool Game::ask_yesno(int p, const char* prompt, int src)
{
    Decision d;
    d.type = D_YESNO;
    d.player = uint8_t(p);
    d.source = int16_t(src);
    d.ability = -1;
    d.prompt = prompt;
    d.count = 1;
    d.nopts = 2;
    d.natk = 0;
    d.opts[0] = { O_YES, 0, 0 };
    d.opts[1] = { O_NO, 0, 0 };
    return ask_one(d) == 0;
}

int Game::choose_card_from(int p, const int16_t* list, int n, const char* prompt, int src, bool optional)
{
    if(n <= 0) return -1;
    Decision d;
    d.type = D_CARD;
    d.player = uint8_t(p);
    d.source = int16_t(src);
    d.ability = -1;
    d.prompt = prompt;
    d.count = 1;
    d.natk = 0;
    d.nopts = 0;
    for(int i = 0; i < n && d.nopts < MAX_OPTS - 1; ++i) d.opts[d.nopts++] = { O_CARD, list[i], 0 };
    if(optional) d.opts[d.nopts++] = { O_PASS, -1, 0 };
    int r = ask_one(d);
    if(r < 0 || d.opts[r].kind == O_PASS) return -1;
    return d.opts[r].a;
}

// ------------------------------------------------------------------ game loop

void Game::mulligans()
{
    for(int k = 0; k < 2; ++k)
    {
        int p = (active + k) & 1;
        int hand = 7;
        draw(p, hand);
        while(hand > 1 && !over)
        {
            Decision d;
            d.type = D_MULLIGAN;
            d.player = uint8_t(p);
            d.source = -1;
            d.ability = -1;
            d.prompt = "Mulligan this hand?";
            d.count = 1;
            d.nopts = 2;
            d.natk = 0;
            d.opts[0] = { O_YES, 0, 0 };
            d.opts[1] = { O_NO, 0, 0 };
            if(ask_one(d) != 0) break;
            Player& P = pl[p];
            while(P.hand_n) move_to(P.hand[0], Z_LIBRARY);
            shuffle(p);
            --hand;
            draw(p, hand);
            msg[0] = 0;
            str_cat(msg, pname(p), sizeof(msg));
            str_cat(msg, " mulligan to ", sizeof(msg));
            str_cat_int(msg, hand, sizeof(msg));
            emit(EV_MESSAGE, p, -1, 0);
        }
    }
}

void Game::run()
{
    mulligans();
    while(!over)
    {
        take_turn();
        if(turn >= max_turns && !over)
        {
            over = true;
            winner = -1;
            log("Time limit reached: draw.");
            emit(EV_GAME_OVER, -1, -1, 0);
        }
    }
}

void Game::set_step(Step s)
{
    step = s;
    for(int p = 0; p < 2; ++p)
        for(int m = 0; m < MANA_TYPES; ++m) pl[p].pool[m] = 0;
    emit(EV_PHASE, active, -1, s);
}

void Game::take_turn()
{
    ++turn;
    actions_this_turn = 0;
    emit(EV_TURN, active, -1, turn);
    untap_step();
    if(over) return;
    upkeep_step();
    if(over) return;
    draw_step();
    if(over) return;
    set_step(ST_MAIN1);
    priority_loop(true);
    if(over) return;
    combat_phase();
    if(over) return;
    set_step(ST_MAIN2);
    priority_loop(true);
    if(over) return;
    end_step();
    if(over) return;
    cleanup_step();
    active = uint8_t(opp(active));
}

void Game::untap_step()
{
    set_step(ST_UNTAP);
    pl[active].land_played = false;
    for(int i = 0; i < bf_n; ++i)
    {
        Obj& ob = obj[bf[i]];
        ob.used_mask = 0;
        if(ob.controller != active) continue;
        ob.ready_mask = uint8_t(ob.ready_mask | (1u << active));
        if(ob.tapped && !(keywords(bf[i]) & KW_NO_UNTAP)) ob.tapped = false;
    }
}

void Game::upkeep_step()
{
    set_step(ST_UPKEEP);
    for(int p = 0; p < 2; ++p)
    {
        int n = pl[p].delayed_draws;
        pl[p].delayed_draws = 0;
        if(n) draw(p, n);
    }
    // echo
    for(int i = 0; i < bf_n; ++i)
    {
        int o = bf[i];
        Obj& ob = obj[o];
        if(!ob.echo_due || ob.controller != active) continue;
        if(!(ob.ready_mask & (1u << active))) continue;
        ob.echo_due = false;
        const CardDef& d = def(o);
        bool paid = false;
        if(can_pay(active, d.buyback, 0, -1) && ask_yesno(active, "Pay echo?", o))
            paid = pay_cost(active, d.buyback, 0, -1);
        if(!paid)
        {
            log(d.name, " is sacrificed (echo).");
            sacrifice(o);
            --i;
        }
    }
    for(int i = 0; i < bf_n; ++i)
    {
        int o = bf[i];
        if(obj[o].controller == active) fire_triggers(TR_UPKEEP, o, active, o, 0);
        fire_triggers(TR_ANY_UPKEEP, o, active, o, 0);
        if(obj[o].attached_to >= 0 && obj[obj[o].attached_to].controller == active)
            fire_triggers(TR_ENCHANTED_UPKEEP, o, active, obj[o].attached_to, 0);
    }
    priority_loop(false);
}

void Game::draw_step()
{
    set_step(ST_DRAW);
    if(turn > 1) draw(active, 1);
    for(int i = 0; i < bf_n; ++i)
        fire_triggers(TR_DRAW_STEP, bf[i], active, bf[i], 0);
    priority_loop(false);
}

void Game::end_step()
{
    set_step(ST_END);
    for(int i = 0; i < bf_n; ++i)
        if(obj[bf[i]].controller == active) fire_triggers(TR_END_STEP, bf[i], active, bf[i], 0);
    priority_loop(false);
}

void Game::cleanup_step()
{
    set_step(ST_CLEANUP);
    Player& P = pl[active];
    if(P.hand_n > 7)
    {
        int n = P.hand_n - 7;
        log(pname(active), " discards to hand size.");
        discard(active, n, false);
    }
    for(int i = 0; i < bf_n; ++i)
    {
        Obj& ob = obj[bf[i]];
        ob.damage = 0;
        ob.eot_power = 0;
        ob.eot_tough = 0;
        ob.eot_kw = 0;
        ob.set_power = -128;
        ob.set_tough = -128;
        ob.regen = 0;
        ob.prevent = 0;
        ob.cant_block_eot = false;
    }
    pl[0].prevent = pl[1].prevent = 0;
    fog = false;
    check_sba();
}

// ------------------------------------------------------------------ priority

void Game::priority_loop(bool main_phase)
{
    int p = active;
    int passes = 0;
    int guard = 0;
    while(!over)
    {
        check_sba();
        flush_triggers();
        check_sba();
        if(over) return;
        if(++guard > 600) return;
        bool sorcery_ok = main_phase && p == active && stack_n == 0;
        priority_player = uint8_t(p);
        bool acted = give_priority(p, sorcery_ok);
        if(over) return;
        if(acted)
        {
            passes = 0;
            continue;
        }
        if(++passes >= 2)
        {
            if(stack_n == 0) return;
            resolve_top();
            passes = 0;
            p = active;
            continue;
        }
        p = opp(p);
    }
}

bool Game::give_priority(int p, bool sorcery_ok)
{
    Decision d;
    d.type = D_PRIORITY;
    d.player = uint8_t(p);
    d.source = -1;
    d.ability = -1;
    d.prompt = nullptr;
    d.count = 1;
    d.natk = 0;
    d.nopts = 0;
    d.opts[d.nopts++] = { O_PASS, -1, 0 };
    bool limit = ++actions_this_turn > 400;
    if(!limit)
    {
        Player& P = pl[p];
        for(int i = 0; i < P.hand_n && d.nopts < MAX_OPTS; ++i)
        {
            int o = P.hand[i];
            const CardDef& cd = def(o);
            if(!(cd.flags & CDF_PLAYABLE)) continue;
            if(cd.types & TY_LAND)
            {
                if(sorcery_ok && !P.land_played) d.opts[d.nopts++] = { O_PLAY_LAND, int16_t(o), 0 };
            }
            else if(card_castable(p, o))
            {
                d.opts[d.nopts++] = { O_CAST, int16_t(o), 0 };
            }
            for(int a = 0; a < cd.ab_count && d.nopts < MAX_OPTS; ++a)
            {
                const Ability& ab = g_abilities[cd.ab_start + a];
                if(ab.kind == AK_ACTIVATED && (ab.flags & AF_FROM_HAND) && ability_activatable(o, cd.ab_start + a, p))
                    d.opts[d.nopts++] = { O_ACTIVATE, int16_t(o), int16_t(cd.ab_start + a) };
            }
        }
        for(int i = 0; i < bf_n && d.nopts < MAX_OPTS; ++i)
        {
            int o = bf[i];
            if(obj[o].controller != p) continue;
            const CardDef& cd = def(o);
            for(int a = 0; a < cd.ab_count && d.nopts < MAX_OPTS; ++a)
            {
                const Ability& ab = g_abilities[cd.ab_start + a];
                if(ab.kind != AK_ACTIVATED || (ab.flags & AF_FROM_HAND)) continue;
                if(ability_activatable(o, cd.ab_start + a, p))
                    d.opts[d.nopts++] = { O_ACTIVATE, int16_t(o), int16_t(cd.ab_start + a) };
            }
        }
    }
    if(d.nopts == 1 && ctl[p])
    {
        // Still let the controller see the pass (for UI pacing) only if it wants.
    }
    int r = ask_one(d);
    if(r <= 0) return false;
    const Option& op = d.opts[r];
    switch(op.kind)
    {
    case O_PLAY_LAND: return do_play_land(p, op.a);
    case O_CAST: return do_cast(p, op.a, -1);
    case O_ACTIVATE: return do_activate(p, op.a, op.b);
    default: return false;
    }
}

// ------------------------------------------------------------------ legality

static bool timing_ok(const Game& g, int p, uint16_t flags, bool sorcery_speed)
{
    if(sorcery_speed)
    {
        if(g.active != p || g.stack_n != 0) return false;
        if(g.step != ST_MAIN1 && g.step != ST_MAIN2) return false;
    }
    if((flags & AF_UPKEEP_ONLY) && (g.step != ST_UPKEEP || g.active != p)) return false;
    if((flags & AF_COMBAT_ONLY) && (g.step < ST_BEGIN_COMBAT || g.step > ST_END_COMBAT)) return false;
    if((flags & AF_ATTACK_STEP_ONLY) && g.step != ST_ATTACKERS) return false;
    if((flags & AF_BLOCK_STEP_ONLY) && g.step != ST_BLOCKERS) return false;
    if((flags & AF_OPP_TURN_ONLY) && g.active == p) return false;
    if((flags & AF_YOUR_TURN_ONLY) && g.active != p) return false;
    return true;
}

bool Game::target_legal(int p, const Target& t, int src, int16_t tgt) const
{
    const Filter& f = g_filters[t.filter];
    uint8_t scol = src >= 0 ? g_cards[obj[src].card].colors : 0;
    switch(t.kind)
    {
    case TG_PLAYER:
        return is_player_tgt(tgt);
    case TG_OPPONENT:
        return is_player_tgt(tgt) && tgt_player(tgt) != p;
    case TG_ANY:
        if(is_player_tgt(tgt)) return true;
        // fallthrough
    case TG_PERM:
    {
        if(tgt < 0) return false;
        const Obj& ob = obj[tgt];
        if(ob.zone != Z_BATTLEFIELD || ob.phased_out) return false;
        uint32_t k = keywords(tgt);
        if(k & KW_SHROUD) return false;
        if(scol)
        {
            if((k & KW_PRO_W) && (scol & CW)) return false;
            if((k & KW_PRO_U) && (scol & CU)) return false;
            if((k & KW_PRO_B) && (scol & CB)) return false;
            if((k & KW_PRO_R) && (scol & CR)) return false;
            if((k & KW_PRO_G) && (scol & CG)) return false;
        }
        if(t.kind == TG_ANY && !(types(tgt) & TY_CREATURE)) return false;
        return matches(tgt, f, p, src);
    }
    case TG_SPELL:
    {
        if(tgt < 0) return false;
        if(obj[tgt].zone != Z_STACK || tgt == src) return false;
        return matches(tgt, f, p, src);
    }
    case TG_GY_YOURS:
    case TG_GY_ANY:
    {
        if(tgt < 0) return false;
        if(obj[tgt].zone != Z_GRAVEYARD) return false;
        if(t.kind == TG_GY_YOURS && obj[tgt].owner != p) return false;
        Filter f2 = f;
        f2.ctrl = CTRL_ANY;
        return matches(tgt, f2, p, src);
    }
    default:
        return false;
    }
}

int Game::legal_targets(int p, const Target& t, int src, int16_t* out, int max) const
{
    int n = 0;
    if(t.kind == TG_PLAYER || t.kind == TG_ANY || t.kind == TG_OPPONENT)
    {
        for(int q = 0; q < 2 && n < max; ++q)
            if(target_legal(p, t, src, player_tgt(q))) out[n++] = player_tgt(q);
    }
    if(t.kind == TG_PERM || t.kind == TG_ANY)
    {
        for(int i = 0; i < bf_n && n < max; ++i)
            if(target_legal(p, t, src, bf[i])) out[n++] = bf[i];
    }
    else if(t.kind == TG_SPELL)
    {
        for(int i = 0; i < stack_n && n < max; ++i)
        {
            if(stack[i].kind != SI_SPELL) continue;
            if(target_legal(p, t, src, stack[i].src)) out[n++] = stack[i].src;
        }
    }
    else if(t.kind == TG_GY_YOURS || t.kind == TG_GY_ANY)
    {
        for(int q = 0; q < 2; ++q)
            for(int i = 0; i < pl[q].gy_n && n < max; ++i)
                if(target_legal(p, t, src, pl[q].gy[i])) out[n++] = pl[q].gy[i];
    }
    return n;
}

static bool ability_targets_ok(const Game& g, int p, const Ability& ab, int src)
{
    int16_t buf[MAX_OPTS];
    for(int i = 0; i < ab.ntgt; ++i)
        if(g.legal_targets(p, ab.tgt[i], src, buf, MAX_OPTS) == 0) return false;
    return true;
}

bool Game::card_castable(int p, int o) const
{
    const Obj& ob = obj[o];
    if(ob.zone != Z_HAND || ob.owner != p) return false;
    const CardDef& d = g_cards[ob.card];
    if(!(d.flags & CDF_PLAYABLE) || (d.types & TY_LAND)) return false;
    bool instant = (d.types & TY_INSTANT) || (d.flags & CDF_FLASH);
    uint16_t flags = 0;
    bool any_mode = d.ab_count == 0;
    bool has_spell_ab = false;
    for(int a = 0; a < d.ab_count; ++a)
    {
        const Ability& ab = g_abilities[d.ab_start + a];
        if(ab.kind != AK_SPELL) continue;
        has_spell_ab = true;
        flags |= ab.flags;
        if(ability_targets_ok(*this, p, ab, o)) any_mode = true;
    }
    if(!has_spell_ab) any_mode = true;
    if(!any_mode) return false;
    if(!timing_ok(*this, p, flags, !instant)) return false;
    if(d.flags & CDF_ADDL_SAC_CREATURE)
    {
        bool found = false;
        for(int i = 0; i < bf_n && !found; ++i)
            if(obj[bf[i]].controller == p && is_creature(bf[i])) found = true;
        if(!found) return false;
    }
    return can_pay(p, d.cost, 0, -1);
}

bool Game::ability_activatable(int o, int gi, int p) const
{
    const Obj& ob = obj[o];
    const Ability& ab = g_abilities[gi];
    const CardDef& d = g_cards[ob.card];
    if(ab.flags & AF_FROM_HAND)
    {
        if(ob.zone != Z_HAND || ob.owner != p) return false;
    }
    else
    {
        if(ob.zone != Z_BATTLEFIELD || ob.controller != p || ob.phased_out) return false;
    }
    int local = gi - d.ab_start;
    if((ab.flags & AF_ONCE_PER_TURN) && (ob.used_mask & (1u << (local & 7)))) return false;
    if(!timing_ok(*this, p, ab.flags, (ab.flags & AF_SORCERY_SPEED) != 0)) return false;
    if(ab.cost_flags & (CF_TAP | CF_UNTAP_SYM))
    {
        if((ab.cost_flags & CF_TAP) && ob.tapped) return false;
        if((ab.cost_flags & CF_UNTAP_SYM) && !ob.tapped) return false;
        if(summoning_sick(o)) return false;
    }
    if(ab.cost_life && pl[p].life < ab.cost_life) return false;
    if(ab.cost_flags & CF_SAC_OTHER)
    {
        bool found = false;
        for(int i = 0; i < bf_n && !found; ++i)
            if(bf[i] != o && obj[bf[i]].controller == p && matches(bf[i], g_filters[ab.cost_filter], p, o)) found = true;
        if(!found) return false;
    }
    if(ab.cost_flags & CF_DISCARD)
    {
        if(pl[p].hand_n < ((ab.flags & AF_FROM_HAND) ? 2 : 1)) return false;
    }
    if(!ability_targets_ok(*this, p, ab, o)) return false;
    int exclude = (ab.cost_flags & CF_TAP) ? o : -1;
    return can_pay(p, ab.cost, 0, exclude);
}

// ------------------------------------------------------------------ actions

bool Game::do_play_land(int p, int o)
{
    if(pl[p].land_played) return false;
    pl[p].land_played = true;
    log(pname(p), " play ", def(o).name, ".");
    enter_battlefield(o, p, false);
    return true;
}

bool Game::choose_targets(int p, int src, const Ability& ab, StackItem& si, bool)
{
    si.tgt[0] = si.tgt[1] = NO_OBJ;
    for(int i = 0; i < ab.ntgt; ++i)
    {
        int16_t buf[MAX_OPTS];
        int n = legal_targets(p, ab.tgt[i], src, buf, MAX_OPTS);
        // the two targets of one ability must differ
        if(i == 1)
        {
            int m = 0;
            for(int k = 0; k < n; ++k) if(buf[k] != si.tgt[0]) buf[m++] = buf[k];
            n = m;
        }
        if(n == 0) return false;
        Decision d;
        d.type = D_TARGET;
        d.player = uint8_t(p);
        d.source = int16_t(src);
        d.ability = int16_t(&ab - g_abilities);
        d.prompt = "Choose a target";
        d.count = 1;
        d.natk = i;   // which target slot
        d.nopts = 0;
        for(int k = 0; k < n; ++k) d.opts[d.nopts++] = { O_TARGET, buf[k], 0 };
        int r = ask_one(d);
        si.tgt[i] = d.opts[r].a;
        si.tgt_change[i] = si.tgt[i] >= 0 ? obj[si.tgt[i]].zone_change : 0;
    }
    return true;
}

bool Game::pay_extra_costs(int p, int src, const Ability& ab, bool commit)
{
    if(!commit) return true;
    if(ab.cost_flags & CF_TAP) obj[src].tapped = true;
    if(ab.cost_flags & CF_UNTAP_SYM) obj[src].tapped = false;
    if(ab.cost_life) lose_life(p, ab.cost_life);
    if(ab.cost_flags & CF_SAC_OTHER)
    {
        int16_t list[MAX_BF];
        int n = 0;
        for(int i = 0; i < bf_n; ++i)
            if(bf[i] != src && obj[bf[i]].controller == p && matches(bf[i], g_filters[ab.cost_filter], p, src)) list[n++] = bf[i];
        int c = choose_card_from(p, list, n, "Sacrifice which?", src, false);
        if(c >= 0) sacrifice(c);
    }
    if(ab.cost_flags & CF_DISCARD)
    {
        int16_t list[MAX_ZONE];
        int n = 0;
        for(int i = 0; i < pl[p].hand_n; ++i) if(pl[p].hand[i] != src) list[n++] = pl[p].hand[i];
        int c = choose_card_from(p, list, n, "Discard which card?", src, false);
        if(c >= 0) move_to(c, Z_GRAVEYARD);
    }
    if(ab.cost_flags & CF_DISCARD_SELF) move_to(src, Z_GRAVEYARD);
    if(ab.cost_flags & CF_RETURN_SELF) move_to(src, Z_HAND);
    if(ab.cost_flags & CF_SAC_SELF) sacrifice(src);
    return true;
}

bool Game::do_cast(int p, int o, int)
{
    const CardDef& d = def(o);
    StackItem si = {};
    si.kind = SI_SPELL;
    si.controller = uint8_t(p);
    si.src = int16_t(o);
    si.ability = -1;
    si.tgt[0] = si.tgt[1] = NO_OBJ;
    si.trig_player = -1;
    si.trig_obj = -1;

    // choose mode / spell ability
    int16_t modes[8];
    int nm = 0;
    for(int a = 0; a < d.ab_count && nm < 8; ++a)
    {
        const Ability& ab = g_abilities[d.ab_start + a];
        if(ab.kind == AK_SPELL && ability_targets_ok(*this, p, ab, o)) modes[nm++] = int16_t(d.ab_start + a);
    }
    if(nm > 1 && (d.flags & CDF_MODAL))
    {
        Decision dm;
        dm.type = D_MODE;
        dm.player = uint8_t(p);
        dm.source = int16_t(o);
        dm.ability = -1;
        dm.prompt = "Choose one";
        dm.count = 1;
        dm.natk = 0;
        dm.nopts = 0;
        for(int i = 0; i < nm; ++i) dm.opts[dm.nopts++] = { O_MODE, modes[i], 0 };
        si.ability = modes[ask_one(dm)];
    }
    else if(nm >= 1)
    {
        si.ability = modes[0];
    }
    else
    {
        for(int a = 0; a < d.ab_count; ++a)
            if(g_abilities[d.ab_start + a].kind == AK_SPELL) return false;
    }

    // X
    if(d.cost.x)
    {
        int mx = max_x(p, d.cost, -1);
        Decision dx;
        dx.type = D_NUMBER;
        dx.player = uint8_t(p);
        dx.source = int16_t(o);
        dx.ability = si.ability;
        dx.prompt = "Choose X";
        dx.count = 1;
        dx.natk = 0;
        dx.nopts = 0;
        for(int x = 0; x <= mx && dx.nopts < MAX_OPTS; ++x) dx.opts[dx.nopts++] = { O_NUMBER, int16_t(x), 0 };
        si.x = dx.opts[ask_one(dx)].a;
    }

    if(si.ability >= 0)
    {
        if(!choose_targets(p, o, g_abilities[si.ability], si, true)) return false;
    }

    Mana total = d.cost;
    if((d.flags & CDF_BUYBACK))
    {
        Mana bb = d.cost;
        for(int m = 0; m < MANA_TYPES; ++m) bb.n[m] = uint8_t(bb.n[m] + d.buyback.n[m]);
        if(can_pay(p, bb, si.x, -1) && ask_yesno(p, "Pay buyback?", o))
        {
            total = bb;
            si.buyback = true;
        }
    }
    if(!pay_cost(p, total, si.x, -1)) return false;
    if(d.flags & CDF_ADDL_SAC_CREATURE)
    {
        int16_t list[MAX_BF];
        int n = 0;
        for(int i = 0; i < bf_n; ++i) if(obj[bf[i]].controller == p && is_creature(bf[i])) list[n++] = bf[i];
        int c = choose_card_from(p, list, n, "Sacrifice a creature", o, false);
        if(c >= 0) sacrifice(c);
    }

    move_to(o, Z_STACK);
    obj[o].controller = uint8_t(p);
    obj[o].x_value = si.x;
    si.src_change = obj[o].zone_change;
    if(stack_n < MAX_STACK) stack[stack_n++] = si;
    msg[0] = 0;
    str_cat(msg, pname(p), sizeof(msg));
    str_cat(msg, " cast ", sizeof(msg));
    str_cat(msg, d.name, sizeof(msg));
    if(si.tgt[0] != NO_OBJ)
    {
        char t[40];
        describe_target(si.tgt[0], t, sizeof(t));
        str_cat(msg, " -> ", sizeof(msg));
        str_cat(msg, t, sizeof(msg));
    }
    emit(EV_CAST, p, o, 0);
    fire_global_triggers(TR_CAST, o, p, 0);
    fire_global_triggers(TR_OPP_CASTS, o, p, 0);
    return true;
}

bool Game::do_activate(int p, int o, int gi)
{
    const Ability& ab = g_abilities[gi];
    const CardDef& d = def(o);
    StackItem si = {};
    si.kind = SI_ABILITY;
    si.controller = uint8_t(p);
    si.src = int16_t(o);
    si.ability = int16_t(gi);
    si.trig_player = -1;
    si.trig_obj = -1;
    if(ab.cost.x)
    {
        int exclude = (ab.cost_flags & CF_TAP) ? o : -1;
        int mx = max_x(p, ab.cost, exclude);
        Decision dx;
        dx.type = D_NUMBER;
        dx.player = uint8_t(p);
        dx.source = int16_t(o);
        dx.ability = int16_t(gi);
        dx.prompt = "Choose X";
        dx.count = 1;
        dx.natk = 0;
        dx.nopts = 0;
        for(int x = 0; x <= mx && dx.nopts < MAX_OPTS; ++x) dx.opts[dx.nopts++] = { O_NUMBER, int16_t(x), 0 };
        si.x = dx.opts[ask_one(dx)].a;
    }
    if(!choose_targets(p, o, ab, si, true)) return false;
    int exclude = (ab.cost_flags & CF_TAP) ? o : -1;
    if(!pay_cost(p, ab.cost, si.x, exclude)) return false;
    obj[o].used_mask = uint8_t(obj[o].used_mask | (1u << ((gi - d.ab_start) & 7)));
    si.src_change = obj[o].zone_change;
    pay_extra_costs(p, o, ab, true);
    if(ab.cost_flags & (CF_SAC_SELF | CF_DISCARD_SELF | CF_RETURN_SELF)) si.src_change = obj[o].zone_change;
    if(stack_n < MAX_STACK) stack[stack_n++] = si;
    msg[0] = 0;
    str_cat(msg, pname(p), sizeof(msg));
    str_cat(msg, " activate ", sizeof(msg));
    str_cat(msg, d.name, sizeof(msg));
    emit(EV_CAST, p, o, 1);
    return true;
}

// ------------------------------------------------------------------ triggers

void Game::queue_trigger(int src, int ability, int controller, int trig_player, int trig_obj, int amount)
{
    if(triggers_n_ >= MAX_TRIG) return;
    StackItem& t = triggers_[triggers_n_++];
    t = StackItem();
    t.kind = SI_TRIGGER;
    t.controller = uint8_t(controller);
    t.src = int16_t(src);
    t.src_change = obj[src].zone_change;
    t.ability = int16_t(ability);
    t.tgt[0] = t.tgt[1] = NO_OBJ;
    t.trig_player = int16_t(trig_player);
    t.trig_obj = int16_t(trig_obj);
    t.trig_amount = int16_t(amount);
}

void Game::fire_triggers(uint8_t trig, int self_obj, int trig_player, int trig_obj, int amount)
{
    const CardDef& d = def(self_obj);
    for(int a = 0; a < d.ab_count; ++a)
    {
        const Ability& ab = g_abilities[d.ab_start + a];
        if(ab.kind != AK_TRIGGERED || ab.trigger != trig) continue;
        queue_trigger(self_obj, d.ab_start + a, obj[self_obj].controller, trig_player, trig_obj, amount);
    }
}

void Game::fire_global_triggers(uint8_t trig, int event_obj, int trig_player, int amount)
{
    for(int i = 0; i < bf_n; ++i)
    {
        int s = bf[i];
        const CardDef& d = def(s);
        for(int a = 0; a < d.ab_count; ++a)
        {
            const Ability& ab = g_abilities[d.ab_start + a];
            if(ab.kind != AK_TRIGGERED || ab.trigger != trig) continue;
            if(trig == TR_OPP_CASTS && trig_player == obj[s].controller) continue;
            if(ab.cost_filter && event_obj >= 0 &&
               !matches(event_obj, g_filters[ab.cost_filter], obj[s].controller, s)) continue;
            queue_trigger(s, d.ab_start + a, obj[s].controller, trig_player, event_obj, amount);
        }
    }
}

void Game::flush_triggers()
{
    while(triggers_n_ > 0 && !over)
    {
        StackItem pend[MAX_TRIG];
        int n = triggers_n_;
        for(int i = 0; i < n; ++i) pend[i] = triggers_[i];
        triggers_n_ = 0;
        // APNAP: active player's triggers go on the stack first
        for(int pass = 0; pass < 2; ++pass)
        {
            int who = pass == 0 ? active : opp(active);
            for(int i = 0; i < n; ++i)
            {
                StackItem si = pend[i];
                if(si.controller != who) continue;
                const Ability& ab = g_abilities[si.ability];
                if(ab.ntgt && !choose_targets(si.controller, si.src, ab, si, false)) continue;
                if(stack_n < MAX_STACK) stack[stack_n++] = si;
            }
        }
    }
}

// ------------------------------------------------------------------ resolution

void Game::resolve_top()
{
    if(stack_n == 0) return;
    StackItem si = stack[--stack_n];
    if(si.kind == SI_SPELL)
    {
        int o = si.src;
        if(obj[o].zone != Z_STACK || obj[o].zone_change != si.src_change) return;
        const CardDef& d = def(o);
        // check targets
        if(si.ability >= 0)
        {
            const Ability& ab = g_abilities[si.ability];
            int legal = 0;
            for(int i = 0; i < ab.ntgt; ++i)
            {
                bool ok = (si.tgt[i] < 0 || obj[si.tgt[i]].zone_change == si.tgt_change[i]) &&
                        target_legal(si.controller, ab.tgt[i], o, si.tgt[i]);
                if(ok) ++legal;
                else si.tgt[i] = NO_OBJ;
            }
            if(ab.ntgt && !legal)
            {
                log(d.name, " fizzles.");
                move_to(o, Z_GRAVEYARD);
                return;
            }
        }
        if(d.types & TY_PERMANENT)
        {
            if(d.types & TY_AURA)
            {
                int t = si.tgt[0];
                if(t < 0)
                {
                    move_to(o, Z_GRAVEYARD);
                    return;
                }
                enter_battlefield(o, si.controller, false);
                obj[o].attached_to = int16_t(t);
            }
            else
            {
                enter_battlefield(o, si.controller, false);
            }
            log(d.name, " enters the battlefield.");
            emit(EV_RESOLVE, si.controller, o, 0);
            update_control();
            return;
        }
        log(d.name, " resolves.");
        emit(EV_RESOLVE, si.controller, o, 0);
        if(si.ability >= 0) resolve_ability(si, g_abilities[si.ability]);
        if(obj[o].zone == Z_STACK) move_to(o, si.buyback ? Z_HAND : Z_GRAVEYARD);
    }
    else
    {
        const Ability& ab = g_abilities[si.ability];
        int legal = 0;
        for(int i = 0; i < ab.ntgt; ++i)
        {
            bool ok = (si.tgt[i] < 0 || obj[si.tgt[i]].zone_change == si.tgt_change[i]) &&
                    target_legal(si.controller, ab.tgt[i], si.src, si.tgt[i]);
            if(ok) ++legal;
            else si.tgt[i] = NO_OBJ;
        }
        if(ab.ntgt && !legal) return;
        if((ab.flags & AF_OPTIONAL) && !ask_yesno(si.controller, "Use this ability?", si.src)) return;
        msg[0] = 0;
        str_cat(msg, def(si.src).name, sizeof(msg));
        str_cat(msg, " ability resolves.", sizeof(msg));
        emit(EV_RESOLVE, si.controller, si.src, 1);
        resolve_ability(si, ab);
    }
    update_control();
}

void Game::resolve_ability(StackItem& si, const Ability& ab)
{
    for(int e = 0; e < ab.eff_count && !over; ++e)
        run_effect(si, g_effects[ab.eff_start + e], si.src);
}

void Game::resolve_ref(StackItem& si, int ref, int self, int16_t* out, int& n)
{
    n = 0;
    switch(ref)
    {
    case R_T0: if(si.tgt[0] != NO_OBJ) out[n++] = si.tgt[0]; break;
    case R_T1: if(si.tgt[1] != NO_OBJ) out[n++] = si.tgt[1]; break;
    case R_SELF:
        if(self >= 0 && obj[self].zone_change == si.src_change) out[n++] = int16_t(self);
        break;
    case R_YOU: out[n++] = player_tgt(si.controller); break;
    case R_EACH_OPP: out[n++] = player_tgt(opp(si.controller)); break;
    case R_EACH_PLAYER:
        out[n++] = player_tgt(active);
        out[n++] = player_tgt(opp(active));
        break;
    case R_ATTACHED:
        if(self >= 0 && obj[self].zone == Z_BATTLEFIELD && obj[self].attached_to >= 0) out[n++] = obj[self].attached_to;
        else if(si.trig_obj >= 0 && si.kind == SI_TRIGGER && si.trig_obj != self) out[n++] = si.trig_obj;
        break;
    case R_T0_CONTROLLER:
    case R_T0_OWNER:
    {
        int t = si.tgt[0];
        if(t == NO_OBJ) break;
        if(is_player_tgt(t)) out[n++] = int16_t(t);
        else out[n++] = player_tgt(ref == R_T0_OWNER ? obj[t].owner : obj[t].controller);
        break;
    }
    case R_TRIGGER_PLAYER: if(si.trig_player >= 0) out[n++] = player_tgt(si.trig_player); break;
    case R_TRIGGER_OBJ: if(si.trig_obj >= 0) out[n++] = si.trig_obj; break;
    case R_ACTIVE_PLAYER: out[n++] = player_tgt(active); break;
    default: break;
    }
}

int Game::amount(StackItem& si, int8_t v, const Effect& e, int self)
{
    switch(v)
    {
    case V_X: return si.x;
    case V_HALF_X: return si.x / 2;
    case V_TRIGGER_AMOUNT: return si.trig_amount;
    case V_COUNT_FILTER:
    {
        int c = 0;
        for(int i = 0; i < bf_n; ++i) if(matches(bf[i], g_filters[e.filter], si.controller, self)) ++c;
        return c;
    }
    case V_T0_POWER: return si.tgt[0] >= 0 ? power(si.tgt[0]) : 0;
    case V_T0_CMC: return si.tgt[0] >= 0 ? def(si.tgt[0]).cmc : 0;
    case V_HAND_SIZE: return pl[si.controller].hand_n;
    default: return v;
    }
}

void Game::run_effect(StackItem& si, const Effect& e, int self)
{
    int16_t refs[4];
    int nr = 0;
    resolve_ref(si, e.ref, self, refs, nr);
    int a = amount(si, e.a, e, self);
    int b = amount(si, e.b, e, self);
    const Filter& f = g_filters[e.filter];
    int you = si.controller;

    switch(e.op)
    {
    case OP_DAMAGE:
        for(int i = 0; i < nr; ++i) deal_damage(self, refs[i], a, false);
        break;
    case OP_DAMAGE_ALL:
    {
        int16_t list[MAX_BF];
        int n = 0;
        for(int i = 0; i < bf_n; ++i) if(is_creature(bf[i]) && matches(bf[i], f, you, self)) list[n++] = bf[i];
        for(int i = 0; i < n; ++i) deal_damage(self, list[i], a, false);
        if(e.flags & 1) { deal_damage(self, player_tgt(active), a, false); deal_damage(self, player_tgt(opp(active)), a, false); }
        if(e.flags & 2) deal_damage(self, player_tgt(opp(you)), a, false);
        break;
    }
    case OP_DESTROY:
        for(int i = 0; i < nr; ++i) if(refs[i] >= 0 && obj[refs[i]].zone == Z_BATTLEFIELD) destroy(refs[i], e.b != 0);
        break;
    case OP_DESTROY_ALL:
    {
        int16_t list[MAX_BF];
        int n = 0;
        for(int i = 0; i < bf_n; ++i) if(matches(bf[i], f, you, self)) list[n++] = bf[i];
        for(int i = 0; i < n; ++i) if(obj[list[i]].zone == Z_BATTLEFIELD) destroy(list[i], e.b != 0);
        break;
    }
    case OP_EXILE:
        for(int i = 0; i < nr; ++i) if(refs[i] >= 0) { log(def(refs[i]).name, " is exiled."); move_to(refs[i], Z_EXILE); }
        break;
    case OP_BOUNCE:
        for(int i = 0; i < nr; ++i)
            if(refs[i] >= 0 && (obj[refs[i]].zone == Z_BATTLEFIELD || obj[refs[i]].zone == Z_STACK))
            {
                log(def(refs[i]).name, " returns to hand.");
                if(obj[refs[i]].zone == Z_STACK)
                {
                    for(int k = 0; k < stack_n; ++k)
                        if(stack[k].kind == SI_SPELL && stack[k].src == refs[i])
                        {
                            for(int j = k; j < stack_n - 1; ++j) stack[j] = stack[j + 1];
                            --stack_n;
                            break;
                        }
                }
                move_to(refs[i], Z_HAND);
            }
        break;
    case OP_BOUNCE_ALL:
    {
        int16_t list[MAX_BF];
        int n = 0;
        for(int i = 0; i < bf_n; ++i) if(matches(bf[i], f, you, self)) list[n++] = bf[i];
        for(int i = 0; i < n; ++i) move_to(list[i], Z_HAND);
        break;
    }
    case OP_TAP:
        for(int i = 0; i < nr; ++i) if(refs[i] >= 0) obj[refs[i]].tapped = true;
        break;
    case OP_UNTAP:
        for(int i = 0; i < nr; ++i) if(refs[i] >= 0) obj[refs[i]].tapped = false;
        break;
    case OP_TAP_ALL:
        for(int i = 0; i < bf_n; ++i) if(matches(bf[i], f, you, self)) obj[bf[i]].tapped = true;
        break;
    case OP_UNTAP_ALL:
        for(int i = 0; i < bf_n; ++i) if(matches(bf[i], f, you, self)) obj[bf[i]].tapped = false;
        break;
    case OP_DRAW:
        for(int i = 0; i < nr; ++i) if(is_player_tgt(refs[i])) draw(tgt_player(refs[i]), a);
        break;
    case OP_DISCARD:
        for(int i = 0; i < nr; ++i) if(is_player_tgt(refs[i])) discard(tgt_player(refs[i]), a, e.b != 0);
        break;
    case OP_DISCARD_HAND:
        for(int i = 0; i < nr; ++i)
            if(is_player_tgt(refs[i]))
            {
                Player& P = pl[tgt_player(refs[i])];
                while(P.hand_n) move_to(P.hand[0], Z_GRAVEYARD);
            }
        break;
    case OP_GAIN_LIFE:
        for(int i = 0; i < nr; ++i) if(is_player_tgt(refs[i])) gain_life(tgt_player(refs[i]), a);
        break;
    case OP_LOSE_LIFE:
        for(int i = 0; i < nr; ++i) if(is_player_tgt(refs[i])) lose_life(tgt_player(refs[i]), a);
        break;
    case OP_PUMP:
        for(int i = 0; i < nr; ++i)
            if(refs[i] >= 0 && obj[refs[i]].zone == Z_BATTLEFIELD)
            {
                obj[refs[i]].eot_power = int8_t(obj[refs[i]].eot_power + a);
                obj[refs[i]].eot_tough = int8_t(obj[refs[i]].eot_tough + b);
                obj[refs[i]].eot_kw |= e.kw;
            }
        break;
    case OP_PUMP_ALL:
        for(int i = 0; i < bf_n; ++i)
            if(is_creature(bf[i]) && matches(bf[i], f, you, self))
            {
                obj[bf[i]].eot_power = int8_t(obj[bf[i]].eot_power + a);
                obj[bf[i]].eot_tough = int8_t(obj[bf[i]].eot_tough + b);
                obj[bf[i]].eot_kw |= e.kw;
            }
        break;
    case OP_GRANT:
        for(int i = 0; i < nr; ++i) if(refs[i] >= 0 && obj[refs[i]].zone == Z_BATTLEFIELD) obj[refs[i]].eot_kw |= e.kw;
        break;
    case OP_GRANT_ALL:
        for(int i = 0; i < bf_n; ++i) if(is_creature(bf[i]) && matches(bf[i], f, you, self)) obj[bf[i]].eot_kw |= e.kw;
        break;
    case OP_COUNTER:
    case OP_COUNTER_UNLESS:
        for(int i = 0; i < nr; ++i)
        {
            int t = refs[i];
            if(t < 0 || obj[t].zone != Z_STACK) continue;
            int k = -1;
            for(int j = 0; j < stack_n; ++j) if(stack[j].kind == SI_SPELL && stack[j].src == t) k = j;
            if(k < 0) continue;
            if(e.op == OP_COUNTER_UNLESS)
            {
                int payer = stack[k].controller;
                Mana m = {};
                m.n[MC] = uint8_t(a);
                if(can_pay(payer, m, 0, -1) && ask_yesno(payer, "Pay to avoid counter?", t))
                {
                    pay_cost(payer, m, 0, -1);
                    continue;
                }
            }
            log(def(t).name, " is countered.");
            for(int j = k; j < stack_n - 1; ++j) stack[j] = stack[j + 1];
            --stack_n;
            move_to(t, Z_GRAVEYARD);
        }
        break;
    case OP_ADD_MANA:
    {
        int col = MC;
        if(e.a)
        {
            int ncol = 0;
            for(int c = 0; c < 5; ++c) if(e.a & (1 << c)) { if(!ncol) col = c; ++ncol; }
            if(ncol > 1)
            {
                Decision d;
                d.type = D_COLOR;
                d.player = uint8_t(you);
                d.source = int16_t(self);
                d.ability = -1;
                d.prompt = "Choose a color";
                d.count = 1;
                d.natk = 0;
                d.nopts = 0;
                for(int c = 0; c < 5; ++c) if(e.a & (1 << c)) d.opts[d.nopts++] = { O_COLOR, int16_t(c), 0 };
                col = d.opts[ask_one(d)].a;
            }
        }
        pl[you].pool[col] = uint8_t(pl[you].pool[col] + (b > 0 ? b : 1));
        break;
    }
    case OP_TOKEN:
        create_token(e.c, you, a > 0 ? a : 1);
        break;
    case OP_REGEN:
        for(int i = 0; i < nr; ++i) if(refs[i] >= 0 && obj[refs[i]].zone == Z_BATTLEFIELD) ++obj[refs[i]].regen;
        break;
    case OP_GY_TO_HAND:
        for(int i = 0; i < nr; ++i) if(refs[i] >= 0 && obj[refs[i]].zone == Z_GRAVEYARD) move_to(refs[i], Z_HAND);
        break;
    case OP_REANIMATE:
        for(int i = 0; i < nr; ++i)
            if(refs[i] >= 0 && obj[refs[i]].zone == Z_GRAVEYARD) enter_battlefield(refs[i], you, false);
        break;
    case OP_SEARCH:
    {
        Player& P = pl[you];
        int16_t list[MAX_ZONE];
        int n = 0;
        Filter f2 = f;
        f2.ctrl = CTRL_ANY;
        for(int i = 0; i < P.lib_n; ++i) if(matches(P.lib[i], f2, you, self)) list[n++] = P.lib[i];
        int cnt = a > 0 ? a : 1;
        for(int k = 0; k < cnt && n > 0; ++k)
        {
            int c = choose_card_from(you, list, n, "Search: choose a card", self, true);
            if(c < 0) break;
            for(int i = 0; i < n; ++i) if(list[i] == c) { list[i] = list[--n]; break; }
            if(e.b == 0) move_to(c, Z_HAND);
            else if(e.b == 3) { zone_remove(c); obj[c].zone = Z_NONE; move_to(c, Z_LIBRARY); }
            else enter_battlefield(c, you, e.b == 2);
        }
        if(e.b != 3) shuffle(you);
        break;
    }
    case OP_MILL:
        for(int i = 0; i < nr; ++i)
            if(is_player_tgt(refs[i]))
            {
                Player& P = pl[tgt_player(refs[i])];
                for(int k = 0; k < a && P.lib_n; ++k) move_to(P.lib[P.lib_n - 1], Z_GRAVEYARD);
            }
        break;
    case OP_FOG:
        fog = true;
        log("All combat damage will be prevented.");
        break;
    case OP_PREVENT:
        for(int i = 0; i < nr; ++i)
        {
            if(is_player_tgt(refs[i])) pl[tgt_player(refs[i])].prevent = int16_t(pl[tgt_player(refs[i])].prevent + a);
            else if(refs[i] >= 0) obj[refs[i]].prevent = int16_t(obj[refs[i]].prevent + a);
        }
        break;
    case OP_COUNTERS:
        for(int i = 0; i < nr; ++i)
            if(refs[i] >= 0 && obj[refs[i]].zone == Z_BATTLEFIELD) obj[refs[i]].counters = int8_t(obj[refs[i]].counters + a);
        break;
    case OP_SAC_PERM:
        for(int i = 0; i < nr; ++i)
        {
            if(!is_player_tgt(refs[i])) continue;
            int q = tgt_player(refs[i]);
            int16_t list[MAX_BF];
            int n = 0;
            for(int k = 0; k < bf_n; ++k) if(obj[bf[k]].controller == q && matches(bf[k], f, q, self)) list[n++] = bf[k];
            int c = choose_card_from(q, list, n, "Sacrifice which?", self, false);
            if(c >= 0) sacrifice(c);
        }
        break;
    case OP_SAC_SELF:
        if(self >= 0 && obj[self].zone == Z_BATTLEFIELD && obj[self].zone_change == si.src_change) sacrifice(self);
        break;
    case OP_DELAYED_DRAW:
        ++pl[you].delayed_draws;
        break;
    case OP_PAY_OR_SAC:
    {
        if(self < 0 || obj[self].zone != Z_BATTLEFIELD) break;
        const Ability& ab = g_abilities[si.ability];
        int mult = 1;
        if(e.flags & 1)
        {
            ++obj[self].misc_counters;
            mult = obj[self].misc_counters;
        }
        Mana m = ab.cost;
        for(int k = 0; k < MANA_TYPES; ++k) m.n[k] = uint8_t(m.n[k] * mult);
        int life = ab.cost_life * mult;
        bool can = can_pay(you, m, 0, -1) && (life == 0 || pl[you].life > life);
        bool paid = false;
        if(can && ask_yesno(you, "Pay upkeep cost?", self))
        {
            pay_cost(you, m, 0, -1);
            if(life) lose_life(you, life);
            paid = true;
        }
        if(!paid)
        {
            log(def(self).name, " is sacrificed.");
            sacrifice(self);
        }
        break;
    }
    case OP_SHUFFLE_SELF_INTO_LIB:
        if(self >= 0) { move_to(self, Z_LIBRARY); shuffle(obj[self].owner); }
        break;
    case OP_GAIN_CONTROL:
        for(int i = 0; i < nr; ++i)
            if(refs[i] >= 0 && obj[refs[i]].zone == Z_BATTLEFIELD)
            {
                obj[refs[i]].base_ctrl = uint8_t(you);
                update_control();
            }
        break;
    case OP_CANT_BLOCK:
        for(int i = 0; i < nr; ++i) if(refs[i] >= 0) obj[refs[i]].cant_block_eot = true;
        break;
    case OP_SET_PT:
        for(int i = 0; i < nr; ++i) if(refs[i] >= 0) { obj[refs[i]].set_power = int8_t(a); obj[refs[i]].set_tough = int8_t(b); }
        break;
    case OP_DAMAGE_SELF_CTRL:
        deal_damage(self, player_tgt(you), a, false);
        break;
    case OP_PUT_IN_HAND_TOP:
        draw(you, 1);
        break;
    default:
        break;
    }
}

// ------------------------------------------------------------------ damage & life

static uint32_t pro_bits(uint8_t colors)
{
    uint32_t k = 0;
    if(colors & CW) k |= KW_PRO_W;
    if(colors & CU) k |= KW_PRO_U;
    if(colors & CB) k |= KW_PRO_B;
    if(colors & CR) k |= KW_PRO_R;
    if(colors & CG) k |= KW_PRO_G;
    return k;
}

void Game::deal_damage(int src, int16_t tgt, int amt, bool combat)
{
    if(amt <= 0) return;
    if(combat && fog) return;
    uint8_t scol = src >= 0 ? colors(src) : 0;
    bool src_artifact = src >= 0 && (types(src) & TY_ARTIFACT);
    if(is_player_tgt(tgt))
    {
        int p = tgt_player(tgt);
        Player& P = pl[p];
        if(P.prevent > 0)
        {
            int u = P.prevent < amt ? P.prevent : amt;
            P.prevent = int16_t(P.prevent - u);
            amt -= u;
        }
        if(amt <= 0) return;
        P.life = int16_t(P.life - amt);
        msg[0] = 0;
        if(src >= 0) str_cat(msg, def(src).name, sizeof(msg));
        str_cat(msg, " deals ", sizeof(msg));
        str_cat_int(msg, amt, sizeof(msg));
        str_cat(msg, " to ", sizeof(msg));
        str_cat(msg, p == 0 ? "you" : "Rival", sizeof(msg));
        emit(EV_DAMAGE, p, src, amt);
        if(src >= 0 && obj[src].zone == Z_BATTLEFIELD)
        {
            fire_triggers(TR_DMG_PLAYER, src, p, src, amt);
            if(combat) fire_triggers(TR_COMBAT_DMG_PLAYER, src, p, src, amt);
        }
    }
    else
    {
        int o = tgt;
        if(o < 0 || obj[o].zone != Z_BATTLEFIELD || !is_creature(o)) return;
        uint32_t k = keywords(o);
        if(k & pro_bits(scol)) return;
        if((k & KW_PRO_ARTIFACT) && src_artifact) return;
        if(obj[o].prevent > 0)
        {
            int u = obj[o].prevent < amt ? obj[o].prevent : amt;
            obj[o].prevent = int16_t(obj[o].prevent - u);
            amt -= u;
        }
        if(amt <= 0) return;
        obj[o].damage = int16_t(obj[o].damage + amt);
        msg[0] = 0;
        if(src >= 0) str_cat(msg, def(src).name, sizeof(msg));
        str_cat(msg, " deals ", sizeof(msg));
        str_cat_int(msg, amt, sizeof(msg));
        str_cat(msg, " to ", sizeof(msg));
        str_cat(msg, def(o).name, sizeof(msg));
        emit(EV_DAMAGE, -1, o, amt);
    }
    if(src >= 0 && obj[src].zone == Z_BATTLEFIELD && (keywords(src) & KW_LIFELINK))
        gain_life(obj[src].controller, amt);
}

void Game::gain_life(int p, int n)
{
    if(n <= 0) return;
    pl[p].life = int16_t(pl[p].life + n);
    msg[0] = 0;
    str_cat(msg, pname(p), sizeof(msg));
    str_cat(msg, " gain ", sizeof(msg));
    str_cat_int(msg, n, sizeof(msg));
    str_cat(msg, " life", sizeof(msg));
    emit(EV_LIFE, p, -1, n);
}

void Game::lose_life(int p, int n)
{
    if(n <= 0) return;
    pl[p].life = int16_t(pl[p].life - n);
    msg[0] = 0;
    str_cat(msg, pname(p), sizeof(msg));
    str_cat(msg, " lose ", sizeof(msg));
    str_cat_int(msg, n, sizeof(msg));
    str_cat(msg, " life", sizeof(msg));
    emit(EV_LIFE, p, -1, -n);
}

void Game::destroy(int o, bool no_regen)
{
    if(obj[o].zone != Z_BATTLEFIELD) return;
    if(!no_regen && obj[o].regen > 0)
    {
        --obj[o].regen;
        obj[o].tapped = true;
        obj[o].damage = 0;
        obj[o].attacking = false;
        obj[o].blocking = NO_OBJ;
        log(def(o).name, " regenerates.");
        return;
    }
    log(def(o).name, " is destroyed.");
    emit(EV_DIES, obj[o].controller, o, 0);
    move_to(o, Z_GRAVEYARD);
}

void Game::sacrifice(int o)
{
    if(obj[o].zone != Z_BATTLEFIELD) return;
    emit(EV_DIES, obj[o].controller, o, 1);
    move_to(o, Z_GRAVEYARD);
}

void Game::discard(int p, int n, bool random)
{
    for(int i = 0; i < n; ++i)
    {
        Player& P = pl[p];
        if(P.hand_n == 0) return;
        int c;
        if(random) c = P.hand[rand_u32() % uint32_t(P.hand_n)];
        else c = choose_card_from(p, P.hand, P.hand_n, "Discard a card", -1, false);
        if(c < 0) c = P.hand[0];
        log(pname(p), " discard ", def(c).name, ".");
        move_to(c, Z_GRAVEYARD);
    }
}

// ------------------------------------------------------------------ SBA

void Game::game_over_check()
{
    bool l0 = pl[0].lost, l1 = pl[1].lost;
    if(!l0 && !l1) return;
    over = true;
    winner = l0 && l1 ? -1 : (l0 ? 1 : 0);
    log(winner < 0 ? "The game is a draw." : (winner == 0 ? "You win the duel!" : "You lose the duel..."));
    emit(EV_GAME_OVER, winner, -1, 0);
}

void Game::check_sba()
{
    for(int guard = 0; guard < 20 && !over; ++guard)
    {
        bool changed = false;
        update_control();
        for(int p = 0; p < 2; ++p)
        {
            Player& P = pl[p];
            if(!P.lost && (P.life <= 0 || P.drew_from_empty || P.poison >= 10))
            {
                P.lost = true;
                changed = true;
            }
        }
        game_over_check();
        if(over) return;
        for(int i = 0; i < bf_n; ++i)
        {
            int o = bf[i];
            const CardDef& d = def(o);
            if(is_creature(o))
            {
                int t = toughness(o);
                if(t <= 0)
                {
                    log(d.name, " dies.");
                    emit(EV_DIES, obj[o].controller, o, 0);
                    move_to(o, Z_GRAVEYARD);
                    changed = true;
                    break;
                }
                if(obj[o].damage >= t)
                {
                    int before = bf_n;
                    destroy(o, false);
                    if(bf_n != before || obj[o].zone != Z_BATTLEFIELD) { changed = true; break; }
                }
            }
            if(d.types & TY_AURA)
            {
                int t = obj[o].attached_to;
                bool ok = t >= 0 && obj[t].zone == Z_BATTLEFIELD;
                if(ok)
                {
                    const Ability* sp = nullptr;
                    for(int a = 0; a < d.ab_count; ++a)
                        if(g_abilities[d.ab_start + a].kind == AK_SPELL) sp = &g_abilities[d.ab_start + a];
                    if(sp && sp->ntgt)
                    {
                        Filter f = g_filters[sp->tgt[0].filter];
                        f.ctrl = CTRL_ANY;
                        f.flags = uint16_t(f.flags & ~(F_TAPPED | F_UNTAPPED | F_ATTACKING | F_BLOCKING | F_ATK_OR_BLK));
                        if(!matches(t, f, obj[o].controller, o)) ok = false;
                        uint32_t k = keywords(t);
                        if(k & KW_SHROUD) { /* shroud doesn't affect attached auras */ }
                        if(k & pro_bits(d.colors)) ok = false;
                    }
                }
                if(!ok)
                {
                    move_to(o, Z_GRAVEYARD);
                    changed = true;
                    break;
                }
            }
            if(d.flags & CDF_SAC_NO_ISLANDS)
            {
                bool island = false;
                for(int j = 0; j < bf_n; ++j)
                    if(obj[bf[j]].controller == obj[o].controller && (def(bf[j]).land_sub & LS_ISLAND)) island = true;
                if(!island)
                {
                    sacrifice(o);
                    changed = true;
                    break;
                }
            }
        }
        // legend rule & world rule
        for(int i = 0; i < bf_n && !changed; ++i)
        {
            int o = bf[i];
            const CardDef& d = def(o);
            if(!(d.types & (TY_LEGENDARY | TY_WORLD))) continue;
            for(int j = 0; j < bf_n; ++j)
            {
                int q = bf[j];
                if(q == o) continue;
                bool clash = false;
                if((d.types & TY_LEGENDARY) && obj[q].card == obj[o].card && obj[q].controller == obj[o].controller) clash = true;
                if((d.types & TY_WORLD) && (def(q).types & TY_WORLD)) clash = true;
                if(clash && obj[q].order < obj[o].order)
                {
                    // keep the newer world enchantment; keep the older legend
                    int victim = (d.types & TY_WORLD) ? q : o;
                    move_to(victim, Z_GRAVEYARD);
                    changed = true;
                    break;
                }
            }
        }
        if(!changed) break;
    }
}

// ------------------------------------------------------------------ combat

bool Game::can_attack_now(int o) const
{
    const Obj& ob = obj[o];
    if(ob.zone != Z_BATTLEFIELD || ob.controller != active || ob.tapped || ob.phased_out) return false;
    if(!is_creature(o)) return false;
    uint32_t k = keywords(o);
    if(k & (KW_DEFENDER | KW_CANT_ATTACK)) return false;
    if(summoning_sick(o)) return false;
    if(def(o).flags & CDF_ATTACK_NEEDS_ISLAND)
    {
        bool island = false;
        for(int i = 0; i < bf_n; ++i)
            if(obj[bf[i]].controller != active && (def(bf[i]).land_sub & LS_ISLAND)) island = true;
        if(!island) return false;
    }
    return true;
}

bool Game::can_block(int b, int a) const
{
    const Obj& bo = obj[b];
    if(bo.zone != Z_BATTLEFIELD || bo.tapped || bo.phased_out || !is_creature(b)) return false;
    uint32_t bk = keywords(b);
    if(bk & KW_CANT_BLOCK) return false;
    uint32_t ak = keywords(a);
    if((ak & KW_FLYING) && !(bk & (KW_FLYING | KW_REACH))) return false;
    if((bk & KW_BLOCK_FLYERS_ONLY) && !(ak & KW_FLYING)) return false;
    if((ak & KW_SHADOW) != (bk & KW_SHADOW)) return false;
    if(ak & KW_UNBLOCKABLE) return false;
    uint8_t bc = colors(b);
    if((ak & KW_FEAR) && !(bc & CB) && !(types(b) & TY_ARTIFACT)) return false;
    if(ak & pro_bits(bc)) return false;
    if((ak & KW_PRO_ARTIFACT) && (types(b) & TY_ARTIFACT)) return false;
    if((ak & KW_CANT_BE_BLOCKED_BY_WALLS) && (types(b) & TY_WALL)) return false;
    uint8_t walk = 0;
    if(ak & KW_PLAINSWALK) walk |= LS_PLAINS;
    if(ak & KW_ISLANDWALK) walk |= LS_ISLAND;
    if(ak & KW_SWAMPWALK) walk |= LS_SWAMP;
    if(ak & KW_MOUNTAINWALK) walk |= LS_MOUNTAIN;
    if(ak & KW_FORESTWALK) walk |= LS_FOREST;
    if(walk)
    {
        for(int i = 0; i < bf_n; ++i)
            if(obj[bf[i]].controller == bo.controller && (def(bf[i]).land_sub & walk)) return false;
    }
    return true;
}

void Game::combat_phase()
{
    set_step(ST_BEGIN_COMBAT);
    priority_loop(false);
    if(over) return;
    set_step(ST_ATTACKERS);
    declare_attackers();
    bool any = false;
    for(int i = 0; i < bf_n; ++i) if(obj[bf[i]].attacking) any = true;
    if(!any)
    {
        step = ST_END_COMBAT;
        return;
    }
    priority_loop(false);
    if(over) return;
    set_step(ST_BLOCKERS);
    declare_blockers();
    priority_loop(false);
    if(over) return;
    for(int i = 0; i < MAX_OBJ; ++i) fs_dealt_[i] = 0;
    if(has_first_strike_combat())
    {
        set_step(ST_FIRST_DAMAGE);
        combat_damage(true);
        priority_loop(false);
        if(over) return;
    }
    set_step(ST_DAMAGE);
    combat_damage(false);
    priority_loop(false);
    if(over) return;
    set_step(ST_END_COMBAT);
    priority_loop(false);
    for(int i = 0; i < bf_n; ++i)
    {
        obj[bf[i]].attacking = false;
        obj[bf[i]].blocked = false;
        obj[bf[i]].blocking = NO_OBJ;
    }
}

void Game::declare_attackers()
{
    Decision d;
    d.type = D_ATTACKERS;
    d.player = active;
    d.source = -1;
    d.ability = -1;
    d.prompt = "Declare attackers";
    d.count = 0;
    d.natk = 0;
    d.nopts = 0;
    for(int i = 0; i < bf_n && d.nopts < MAX_OPTS; ++i)
        if(can_attack_now(bf[i])) d.opts[d.nopts++] = { O_CREATURE, bf[i], 0 };
    if(d.nopts == 0) return;
    int out[MAX_OPTS];
    for(int i = 0; i < MAX_OPTS; ++i) out[i] = 0;
    ask(d, out);
    int count = 0;
    for(int i = 0; i < d.nopts; ++i)
    {
        int o = d.opts[i].a;
        bool atk = out[i] != 0 || (keywords(o) & KW_MUST_ATTACK);
        if(!atk) continue;
        obj[o].attacking = true;
        obj[o].blocked = false;
        if(!(keywords(o) & KW_VIGILANCE)) obj[o].tapped = true;
        ++count;
        log(def(o).name, " attacks!");
        emit(EV_ATTACK, active, o, 0);
        fire_triggers(TR_ATTACKS, o, active, o, 0);
        fire_triggers(TR_ATTACKS_OR_BLOCKS, o, active, o, 0);
    }
}

void Game::declare_blockers()
{
    int dp = opp(active);
    Decision d;
    d.type = D_BLOCKERS;
    d.player = uint8_t(dp);
    d.source = -1;
    d.ability = -1;
    d.prompt = "Declare blockers";
    d.count = 0;
    d.natk = 0;
    d.nopts = 0;
    for(int i = 0; i < bf_n; ++i) if(obj[bf[i]].attacking) d.atk[d.natk++] = bf[i];
    for(int i = 0; i < bf_n && d.nopts < MAX_OPTS; ++i)
    {
        int b = bf[i];
        if(obj[b].controller != dp) continue;
        bool any = false;
        for(int k = 0; k < d.natk && !any; ++k) if(can_block(b, d.atk[k])) any = true;
        if(any) d.opts[d.nopts++] = { O_CREATURE, int16_t(b), 0 };
    }
    if(d.nopts == 0) return;
    int out[MAX_OPTS];
    for(int i = 0; i < MAX_OPTS; ++i) out[i] = -1;
    ask(d, out);
    for(int i = 0; i < d.nopts; ++i)
    {
        int b = d.opts[i].a;
        int a = out[i];
        if(a < 0 || a >= MAX_OBJ || !obj[a].attacking || !can_block(b, a)) continue;
        if(keywords(a) & KW_MAX_ONE_BLOCKER)
        {
            bool taken = false;
            for(int j = 0; j < bf_n; ++j) if(obj[bf[j]].blocking == a) taken = true;
            if(taken) continue;
        }
        obj[b].blocking = int16_t(a);
        obj[a].blocked = true;
        msg[0] = 0;
        str_cat(msg, def(b).name, sizeof(msg));
        str_cat(msg, " blocks ", sizeof(msg));
        str_cat(msg, def(a).name, sizeof(msg));
        emit(EV_BLOCK, dp, b, a);
        fire_triggers(TR_BLOCKS, b, dp, a, 0);
        fire_triggers(TR_ATTACKS_OR_BLOCKS, b, dp, a, 0);
        if((keywords(a) & KW_FLANKING) && !(keywords(b) & KW_FLANKING))
        {
            obj[b].eot_power = int8_t(obj[b].eot_power - 1);
            obj[b].eot_tough = int8_t(obj[b].eot_tough - 1);
        }
    }
    for(int k = 0; k < d.natk; ++k)
        if(obj[d.atk[k]].blocked) fire_triggers(TR_BECOMES_BLOCKED, d.atk[k], active, d.atk[k], 0);
}

bool Game::has_first_strike_combat() const
{
    for(int i = 0; i < bf_n; ++i)
    {
        const Obj& ob = obj[bf[i]];
        if((ob.attacking || ob.blocking >= 0) && (keywords(bf[i]) & (KW_FIRST_STRIKE | KW_DOUBLE_STRIKE))) return true;
    }
    return false;
}

void Game::combat_damage(bool first)
{
    struct Hit { int16_t src; int16_t tgt; int16_t amt; };
    Hit hits[MAX_BF * 2];
    int nh = 0;
    auto participates = [&](int o) -> bool {
        uint32_t k = keywords(o);
        bool fs = (k & (KW_FIRST_STRIKE | KW_DOUBLE_STRIKE)) != 0;
        if(first) return fs;
        if(k & KW_DOUBLE_STRIKE) return true;
        return !fs_dealt_[o];
    };
    int dp = opp(active);
    for(int i = 0; i < bf_n; ++i)
    {
        int a = bf[i];
        if(!obj[a].attacking || !participates(a)) continue;
        int pw = power(a);
        if(first) fs_dealt_[a] = 1;
        if(pw <= 0) continue;
        int16_t blockers[16];
        int nb = 0;
        for(int j = 0; j < bf_n && nb < 16; ++j) if(obj[bf[j]].blocking == a) blockers[nb++] = bf[j];
        if(!obj[a].blocked)
        {
            hits[nh++] = { int16_t(a), player_tgt(dp), int16_t(pw) };
            continue;
        }
        bool trample = keywords(a) & KW_TRAMPLE;
        if(nb == 0)
        {
            if(trample) hits[nh++] = { int16_t(a), player_tgt(dp), int16_t(pw) };
            continue;
        }
        int left = pw;
        for(int j = 0; j < nb && left > 0; ++j)
        {
            int b = blockers[j];
            int lethal = toughness(b) - obj[b].damage;
            if(lethal < 0) lethal = 0;
            int give = (j == nb - 1 && !trample) ? left : (lethal < left ? lethal : left);
            if(give > 0) hits[nh++] = { int16_t(a), int16_t(b), int16_t(give) };
            left -= give;
        }
        if(left > 0)
        {
            if(trample) hits[nh++] = { int16_t(a), player_tgt(dp), int16_t(left) };
            else hits[nh++] = { int16_t(a), blockers[nb - 1], int16_t(left) };
        }
    }
    for(int i = 0; i < bf_n; ++i)
    {
        int b = bf[i];
        int a = obj[b].blocking;
        if(a < 0 || !participates(b)) continue;
        if(first) fs_dealt_[b] = 1;
        int pw = power(b);
        if(pw > 0 && obj[a].zone == Z_BATTLEFIELD) hits[nh++] = { int16_t(b), int16_t(a), int16_t(pw) };
    }
    for(int i = 0; i < nh; ++i) deal_damage(hits[i].src, hits[i].tgt, hits[i].amt, true);
    emit(EV_BOARD, -1, -1, 0);
}

}
