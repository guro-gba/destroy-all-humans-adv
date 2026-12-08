// Battle scene: draws the rules engine's state and drives the human player's
// decisions. The engine runs synchronously; every decision or event for the
// player runs a small UI loop that calls bn::core::update().
#include "bn_core.h"
#include "bn_keypad.h"
#include "bn_sprite_ptr.h"
#include "bn_unique_ptr.h"
#include "bn_optional.h"
#include "bn_sprite_items_card_cursor.h"
#include "bn_sprite_items_menu_arrow.h"
#include "bn_bg_palette_items_ui_palette.h"
#include "dd_app.h"
#include "dd_ai.h"
#include "dd_bg_layer.h"
#include "dd_card_ui.h"
#include "dd_decks.h"
#include "dd_dialogue.h"
#include "dd_game.h"
#include "dd_ui_tiles.h"

namespace dd
{

namespace
{
    using namespace ui;

    enum ZoneRow { ZR_OPP_LANDS, ZR_OPP_PERMS, ZR_MY_PERMS, ZR_MY_LANDS, ZR_HAND, ZR_COUNT };
    constexpr int ZONE_Y[ZR_COUNT] = { 1, 3, 9, 13, 16 };
    constexpr int ZONE_W[ZR_COUNT] = { 2, 3, 3, 2, 3 };
    constexpr int ZONE_H[ZR_COUNT] = { 2, 4, 4, 2, 4 };
    constexpr int MAX_SLOTS = 64;
    constexpr int ROW_LOG = 7;
    constexpr int ROW_HINT = 8;
    constexpr int ME = 0;
    constexpr int AI = 1;

    struct Slot
    {
        int16_t obj;   // object index, or player_tgt(p)
        int8_t x, y, w, h;
    };

    // Tags drawn on top of cards (combat marks).
    enum Mark : uint8_t { MK_NONE, MK_ATTACK_SEL, MK_ATK_NUM, MK_BLOCK_NUM };

    class Battle : public Controller, public Observer
    {
    public:
        explicit Battle(Opponent opp);
        int play();

        int choose(Game& g, const Decision& d, int* out) override;
        void event(Game& g, const Event& e) override;

    private:
        bn::unique_ptr<Game> g_;
        bn::unique_ptr<AiController> ai_;
        bn::unique_ptr<BgLayer> board_;
        bn::unique_ptr<BgLayer> frame_;
        bn::unique_ptr<BgLayer> text_;
        Dialogue dlg_;
        bn::optional<bn::sprite_ptr> cursor_;
        bn::optional<bn::sprite_ptr> arrow_;
        const char* opp_name_ = "Tetsu";
        Opponent opp_;

        Slot slots_[ZR_COUNT][MAX_SLOTS];
        int nslots_[ZR_COUNT] = {};
        Slot player_slot_[2];
        int zone_ = ZR_HAND;
        int idx_ = 0;
        int16_t hover_ = NO_OBJ;
        char log_[32] = "";
        char hint_[32] = "";
        uint8_t mark_[MAX_OBJ];
        uint8_t mark_num_[MAX_OBJ];
        bool playable_[MAX_OBJ];
        bool show_playable_ = false;
        int anim_ = 0;

        // drawing
        void layout();
        void redraw();
        void draw_status(int p, int row);
        void draw_messages();
        void set_log(const char* s);
        void place_cursor(const Slot* s);
        const Slot* find_slot(int16_t obj) const;
        void pause(int frames);
        void tick();

        // input helpers
        bool nav_free();
        void hover_text();
        int list_menu(const char* title, const char* const* labels, const int16_t* cards, int n);

        int priority(const Decision& d);
        bool should_stop(const Decision& d) const;
        int pick_target(const Decision& d);
        void pick_attackers(const Decision& d, int* out);
        void pick_blockers(const Decision& d, int* out);
        int generic_list(const Decision& d);
        void detail(int16_t obj);
    };

    Battle::Battle(Opponent opp) :
        g_(bn::make_unique<Game>()),
        ai_(bn::make_unique<AiController>()),
        board_(bn::make_unique<BgLayer>(bn::bg_palette_items::ui_palette, 2)),
        frame_(bn::make_unique<BgLayer>(bn::bg_palette_items::ui_palette, 1)),
        text_(bn::make_unique<BgLayer>(bn::bg_palette_items::ui_palette, 0)),
        dlg_(*frame_, *text_),
        opp_(opp)
    {
        for(int i = 0; i < MAX_OBJ; ++i)
        {
            mark_[i] = MK_NONE;
            mark_num_[i] = 0;
            playable_[i] = false;
        }
        static int16_t deck0[MAX_DECK];
        static int16_t deck1[MAX_DECK];
        int n0 = deck_list(DECK_PLAYER_STARTER, deck0, MAX_DECK);
        int n1 = deck_list(DECK_RIVAL_1, deck1, MAX_DECK);
        uint32_t seed = app.seed ^ (uint32_t(app.save.wins) << 16) ^ app.save.losses;
        g_->setup(deck0, n0, deck1, n1, seed | 1, int(seed >> 7) & 1);
        g_->ctl[ME] = this;
        g_->ctl[AI] = ai_.get();
        g_->obs = this;
        player_slot_[ME] = { player_tgt(ME), 0, 15, 6, 1 };
        player_slot_[AI] = { player_tgt(AI), 0, 0, 6, 1 };
        cursor_ = bn::sprite_items::card_cursor.create_sprite(0, 0);
        cursor_->set_bg_priority(0);
        cursor_->set_visible(false);
        arrow_ = bn::sprite_items::menu_arrow.create_sprite(0, 0);
        arrow_->set_bg_priority(0);
        arrow_->set_visible(false);
    }

    // ------------------------------------------------------------ drawing

    void Battle::layout()
    {
        Game& g = *g_;
        for(int z = 0; z < ZR_COUNT; ++z) nslots_[z] = 0;
        int16_t list[ZR_COUNT][MAX_SLOTS];
        int n[ZR_COUNT] = {};
        for(int i = 0; i < g.bf_n; ++i)
        {
            int o = g.bf[i];
            bool mine = g.ctrl(o) == ME;
            bool land = g.is_land(o) && !g.is_creature(o);
            int z = land ? (mine ? ZR_MY_LANDS : ZR_OPP_LANDS) : (mine ? ZR_MY_PERMS : ZR_OPP_PERMS);
            if(n[z] < MAX_SLOTS) list[z][n[z]++] = int16_t(o);
        }
        const Player& P = g.pl[ME];
        for(int i = 0; i < P.hand_n && n[ZR_HAND] < MAX_SLOTS; ++i) list[ZR_HAND][n[ZR_HAND]++] = P.hand[i];
        for(int z = 0; z < ZR_COUNT; ++z)
        {
            int w = ZONE_W[z];
            int count = n[z];
            int stride = w;
            if(count * w > 30) stride = count > 1 ? (30 - w) / (count - 1) : w;
            if(stride < 1) stride = 1;
            for(int i = 0; i < count; ++i)
                slots_[z][i] = { list[z][i], int8_t(i * stride), int8_t(ZONE_Y[z]), int8_t(i + 1 < count ? stride : w), int8_t(ZONE_H[z]) };
            nslots_[z] = count;
        }
    }

    void Battle::draw_status(int p, int row)
    {
        Game& g = *g_;
        const Player& P = g.pl[p];
        board_->fill(0, row, 30, 1, T_SOLID_6, 0);
        text_->fill(0, row, 30, 1, 0, 0);
        bool hot = hover_ == player_tgt(p);
        text_->text(1, row, p == ME ? "You" : opp_name_, hot ? PAL_TEXT_YELLOW : PAL_TEXT_WHITE, 6);
        char buf[32] = "";
        str_cat_int(buf, P.life, 32);
        text_->text(8, row, "Life", PAL_TEXT_GRAY);
        text_->text(13, row, buf, P.life <= 5 ? PAL_TEXT_RED : PAL_TEXT_GREEN);
        buf[0] = 0;
        str_cat_int(buf, P.hand_n, 32);
        text_->text(17, row, "H", PAL_TEXT_GRAY);
        text_->text(18, row, buf, PAL_TEXT_WHITE);
        buf[0] = 0;
        str_cat_int(buf, P.lib_n, 32);
        text_->text(21, row, "Lib", PAL_TEXT_GRAY);
        text_->text(25, row, buf, PAL_TEXT_WHITE);
        if(g.active == p) text_->text(29, row, "*", PAL_TEXT_YELLOW);
    }

    void Battle::draw_messages()
    {
        board_->fill(0, ROW_LOG, 30, 2, T_SOLID_7, 0);
        text_->fill(0, ROW_LOG, 30, 2, 0, 0);
        text_->text(1, ROW_LOG, log_, PAL_TEXT_WHITE, 28);
        text_->text(1, ROW_HINT, hint_, PAL_TEXT_YELLOW, 28);
    }

    void Battle::set_log(const char* s)
    {
        str_copy(log_, s, 29);
        draw_messages();
        text_->commit();
        board_->commit();
    }

    void Battle::redraw()
    {
        Game& g = *g_;
        layout();
        // felt
        for(int y = 0; y < 20; ++y)
            for(int x = 0; x < 30; ++x) board_->set(x, y, ((x + y) & 1) ? T_FELT2 : T_FELT, 0);
        text_->fill(0, 0, 30, 20, 0, 0);
        draw_status(AI, 0);
        draw_status(ME, 15);
        // opponent hand size as a few card backs in the hand row? (kept as a number)
        for(int z = 0; z < ZR_COUNT; ++z)
        {
            // draw hovered card last so it is on top
            int hz = -1;
            for(int pass = 0; pass < 2; ++pass)
            for(int i = 0; i < nslots_[z]; ++i)
            {
                const Slot& s = slots_[z][i];
                bool hov = s.obj == hover_;
                if(pass == 0 && hov) { hz = i; continue; }
                if(pass == 1 && i != hz) continue;
                int o = s.obj;
                const Obj& ob = g.obj[o];
                if(z == ZR_OPP_LANDS || z == ZR_MY_LANDS)
                {
                    draw_land_chip(*board_, *text_, s.x, s.y, ob.card, ob.tapped);
                    continue;
                }
                const char* tag = nullptr;
                int tag_pal = PAL_TEXT_DARK;
                char num[4] = "";
                if(mark_[o] == MK_ATTACK_SEL) { tag = "ATK"; tag_pal = PAL_TEXT_YELLOW; }
                else if(mark_[o] == MK_ATK_NUM) { num[0] = 'A'; num[1] = char('1' + mark_num_[o]); num[2] = 0; tag = num; tag_pal = PAL_TEXT_RED; }
                else if(mark_[o] == MK_BLOCK_NUM) { num[0] = 'B'; num[1] = char('1' + mark_num_[o]); num[2] = 0; tag = num; tag_pal = PAL_TEXT_BLUE; }
                else if(ob.attacking) { tag = "ATK"; tag_pal = PAL_TEXT_RED; }
                else if(ob.blocking != NO_OBJ) { tag = "BLK"; tag_pal = PAL_TEXT_BLUE; }
                bool dim = ob.tapped || (z == ZR_HAND && show_playable_ && !playable_[o]);
                int pw = g.is_creature(o) ? g.power(o) : 0;
                int tg = g.is_creature(o) ? g.toughness(o) - ob.damage : 0;
                draw_mini_card(*board_, *text_, s.x, s.y, ob.card, dim, tag, tag_pal, pw, tg);
            }
        }
        draw_messages();
        board_->commit();
        text_->commit();
    }

    const Slot* Battle::find_slot(int16_t obj) const
    {
        if(is_player_tgt(obj)) return &player_slot_[tgt_player(obj)];
        for(int z = 0; z < ZR_COUNT; ++z)
            for(int i = 0; i < nslots_[z]; ++i)
                if(slots_[z][i].obj == obj) return &slots_[z][i];
        return nullptr;
    }

    void Battle::place_cursor(const Slot* s)
    {
        if(!s)
        {
            cursor_->set_visible(false);
            arrow_->set_visible(false);
            return;
        }
        if(is_player_tgt(s->obj))
        {
            cursor_->set_visible(false);
            arrow_->set_visible(true);
            arrow_->set_position(-120 + 4, s->y * 8 - 80 + 4);
            return;
        }
        arrow_->set_visible(false);
        cursor_->set_visible(true);
        int w = s->w < ZONE_W[ZR_HAND] && s->h == 4 ? 3 : (s->h == 2 ? 2 : 3);
        cursor_->set_position(s->x * 8 + w * 4 - 120, s->y * 8 + s->h * 4 - 80);
    }

    void Battle::tick()
    {
        ++anim_;
        cursor_->set_tiles(bn::sprite_items::card_cursor.tiles_item(), (anim_ / 16) & 1);
        arrow_->set_tiles(bn::sprite_items::menu_arrow.tiles_item(), (anim_ / 12) & 1);
        bn::core::update();
    }

    void Battle::pause(int frames)
    {
        bn::core::update();
        for(int i = 0; i < frames; ++i)
        {
            if(bn::keypad::a_pressed()) return;
            if(bn::keypad::b_held()) i += 3;   // hold B to fast-forward
            tick();
        }
    }

    // ------------------------------------------------------------ events

    void Battle::event(Game& g, const Event& e)
    {
        switch(e.type)
        {
        case EV_TURN:
        {
            char buf[32] = "Turn ";
            str_cat_int(buf, e.amount, 32);
            str_cat(buf, e.player == ME ? ": your turn" : ": rival's turn", 32);
            hover_ = NO_OBJ;
            place_cursor(nullptr);
            str_copy(log_, buf, 29);
            hint_[0] = 0;
            redraw();
            pause(40);
            break;
        }
        case EV_PHASE:
        {
            char buf[32] = "";
            str_cat(buf, g.active == ME ? "Your " : "Rival ", 32);
            str_cat(buf, g.step_name(), 32);
            str_copy(hint_, buf, 29);
            redraw();
            break;
        }
        case EV_CAST:
            set_log(e.text);
            redraw();
            pause(e.player == AI ? 60 : 20);
            break;
        case EV_ATTACK:
            redraw();
            pause(e.player == AI ? 25 : 8);
            break;
        case EV_BLOCK:
        case EV_DAMAGE:
        case EV_LIFE:
            str_copy(log_, e.text, 29);
            redraw();
            pause(30);
            break;
        case EV_DIES:
        {
            char buf[48] = "";
            str_cat(buf, g.def(e.obj).name, 48);
            str_cat(buf, e.amount ? " is exiled" : " dies", 48);
            str_copy(log_, buf, 29);
            redraw();
            pause(25);
            break;
        }
        case EV_MESSAGE:
            str_copy(log_, e.text, 29);
            redraw();
            pause(20);
            break;
        case EV_GAME_OVER:
            redraw();
            pause(30);
            break;
        default:
            redraw();
            break;
        }
    }

    // ------------------------------------------------------------ decisions

    int Battle::choose(Game& g, const Decision& d, int* out)
    {
        out[0] = 0;
        int r = 0;
        switch(d.type)
        {
        case D_PRIORITY:
            if(!should_stop(d)) return 1;
            r = priority(d);
            break;
        case D_TARGET:
            r = pick_target(d);
            break;
        case D_ATTACKERS:
            pick_attackers(d, out);
            return d.nopts;
        case D_BLOCKERS:
            pick_blockers(d, out);
            return d.nopts;
        case D_YESNO:
        case D_MULLIGAN:
        {
            redraw();
            char buf[64] = "";
            if(d.type == D_MULLIGAN)
            {
                str_copy(log_, "Your opening hand.", 29);
                draw_messages();
                text_->commit();
                const char* opts[2] = { "Keep hand", "Mulligan" };
                r = dlg_.choose(opts, 2) == 0 ? 1 : 0;
            }
            else
            {
                if(d.source >= 0) { str_cat(buf, g.def(d.source).name, 64); str_cat(buf, ": ", 64); }
                str_cat(buf, d.prompt ? d.prompt : "Yes?", 64);
                str_copy(log_, buf, 29);
                draw_messages();
                text_->commit();
                const char* opts[2] = { "Yes", "No" };
                r = dlg_.choose(opts, 2);
            }
            redraw();
            break;
        }
        default:
            r = generic_list(d);
            break;
        }
        out[0] = r;
        return 1;
    }

    bool Battle::should_stop(const Decision& d) const
    {
        const Game& g = *g_;
        if(d.nopts <= 1) return false;
        bool any_cast = false;
        for(int i = 1; i < d.nopts; ++i)
            if(d.opts[i].kind == O_CAST) any_cast = true;
        if(g.stack_n > 0) return g.stack[g.stack_n - 1].controller != ME;
        if(g.active == ME)
        {
            if(g.step == ST_MAIN1 || g.step == ST_MAIN2) return true;
            if(g.step == ST_BLOCKERS) return true;   // pump after blocks
            return false;
        }
        // opponent's turn: combat tricks and end-of-turn instants
        if(g.step == ST_ATTACKERS || g.step == ST_BLOCKERS) return true;
        if(g.step == ST_END) return any_cast;
        return false;
    }

    void Battle::hover_text()
    {
        Game& g = *g_;
        char buf[48] = "";
        if(hover_ == NO_OBJ) return;
        if(is_player_tgt(hover_))
        {
            str_cat(buf, tgt_player(hover_) == ME ? "You" : opp_name_, 48);
        }
        else
        {
            const CardDef& c = g.def(hover_);
            str_cat(buf, c.name, 48);
            if(g.obj[hover_].zone == Z_BATTLEFIELD && g.is_creature(hover_))
            {
                str_cat(buf, " ", 48);
                str_cat_int(buf, g.power(hover_), 48);
                str_cat(buf, "/", 48);
                str_cat_int(buf, g.toughness(hover_), 48);
            }
            else if(g.obj[hover_].zone == Z_HAND && !(c.types & TY_LAND))
            {
                char cost[16];
                cost_string(c.cost, cost, 16);
                str_cat(buf, " ", 48);
                str_cat(buf, cost, 48);
            }
            if(g.obj[hover_].tapped) str_cat(buf, " (T)", 48);
        }
        str_copy(hint_, buf, 29);
        draw_messages();
        text_->commit();
    }

    // Free cursor movement over every card on the table. Returns true if moved.
    bool Battle::nav_free()
    {
        int dz = 0, dx = 0;
        if(bn::keypad::up_pressed()) dz = -1;
        else if(bn::keypad::down_pressed()) dz = 1;
        else if(bn::keypad::left_pressed()) dx = -1;
        else if(bn::keypad::right_pressed()) dx = 1;
        else return false;
        if(dx)
        {
            int n = nslots_[zone_];
            if(n) idx_ = (idx_ + dx + n) % n;
        }
        else
        {
            int cx = nslots_[zone_] ? slots_[zone_][bn::min(idx_, nslots_[zone_] - 1)].x : 14;
            int z = zone_;
            for(int k = 0; k < ZR_COUNT; ++k)
            {
                z += dz;
                if(z < 0 || z >= ZR_COUNT) return false;
                if(nslots_[z]) break;
            }
            if(z < 0 || z >= ZR_COUNT || !nslots_[z]) return false;
            zone_ = z;
            int best = 0, bd = 1000;
            for(int i = 0; i < nslots_[z]; ++i)
            {
                int dd = slots_[z][i].x - cx;
                if(dd < 0) dd = -dd;
                if(dd < bd) { bd = dd; best = i; }
            }
            idx_ = best;
        }
        return true;
    }

    void Battle::detail(int16_t obj)
    {
        if(obj < 0) return;
        Game& g = *g_;
        place_cursor(nullptr);
        char extra[32] = "";
        if(g.obj[obj].zone == Z_BATTLEFIELD && g.obj[obj].damage)
        {
            str_cat(extra, "Damage marked: ", 32);
            str_cat_int(extra, g.obj[obj].damage, 32);
        }
        show_card_detail(*frame_, *text_, g.obj[obj].card, extra[0] ? extra : nullptr);
        redraw();
    }

    int Battle::priority(const Decision& d)
    {
        Game& g = *g_;
        for(int i = 0; i < MAX_OBJ; ++i) playable_[i] = false;
        for(int i = 1; i < d.nopts; ++i) if(d.opts[i].a >= 0) playable_[d.opts[i].a] = true;
        show_playable_ = true;
        layout();
        if(!nslots_[zone_])
        {
            zone_ = ZR_HAND;
            for(int z = ZR_HAND; z >= 0 && !nslots_[z]; --z) zone_ = z - 1;
            if(zone_ < 0) zone_ = ZR_HAND;
        }
        char base_hint[32] = "";
        int result = -1;
        while(result < 0)
        {
            layout();
            if(idx_ >= nslots_[zone_]) idx_ = nslots_[zone_] ? nslots_[zone_] - 1 : 0;
            hover_ = nslots_[zone_] ? slots_[zone_][idx_].obj : NO_OBJ;
            redraw();
            place_cursor(nslots_[zone_] ? &slots_[zone_][idx_] : nullptr);
            hover_text();
            str_copy(base_hint, g.stack_n ? "Respond? A:act START:pass" : "A:act R:info START:pass", 32);
            str_copy(log_, base_hint, 29);
            draw_messages();
            text_->commit();
            tick();
            while(true)
            {
                if(nav_free()) break;
                if(bn::keypad::start_pressed()) { result = 0; break; }
                if(bn::keypad::r_pressed() && hover_ >= 0) { detail(hover_); break; }
                if(bn::keypad::a_pressed() && hover_ >= 0)
                {
                    const char* labels[8];
                    static char lab[8][32];
                    int map[8];
                    int n = 0;
                    for(int i = 1; i < d.nopts && n < 6; ++i)
                    {
                        if(d.opts[i].a != hover_) continue;
                        switch(d.opts[i].kind)
                        {
                        case O_PLAY_LAND: str_copy(lab[n], "Play land", 32); break;
                        case O_CAST: str_copy(lab[n], "Cast", 32); break;
                        default:
                            ability_label(g.obj[hover_].card, d.opts[i].b, lab[n], 25);
                            break;
                        }
                        labels[n] = lab[n];
                        map[n++] = i;
                    }
                    if(n == 0)
                    {
                        detail(hover_);
                        break;
                    }
                    labels[n] = "Details";
                    map[n++] = -1;
                    labels[n] = "Cancel";
                    map[n++] = -2;
                    place_cursor(nullptr);
                    int c = dlg_.choose(labels, n);
                    redraw();
                    if(map[c] == -1) detail(hover_);
                    else if(map[c] >= 0) result = map[c];
                    break;
                }
                tick();
            }
        }
        show_playable_ = false;
        hover_ = NO_OBJ;
        place_cursor(nullptr);
        redraw();
        return result;
    }

    int Battle::pick_target(const Decision& d)
    {
        Game& g = *g_;
        if(d.nopts == 1 && false) return 0;
        // order options by screen position
        static int order[MAX_OPTS];
        int n = d.nopts;
        layout();
        auto key = [&](int i) {
            const Slot* s = find_slot(d.opts[i].a);
            return s ? s->y * 64 + s->x : 9999;
        };
        for(int i = 0; i < n; ++i) order[i] = i;
        for(int i = 1; i < n; ++i)
        {
            int v = order[i], k = key(v), j = i - 1;
            while(j >= 0 && key(order[j]) > k) { order[j + 1] = order[j]; --j; }
            order[j + 1] = v;
        }
        // start on the best target according to the AI's scoring
        int cur = 0, best = -100000;
        for(int i = 0; i < n; ++i)
        {
            int v = AiController::target_score(g, ME, d.ability, d.natk, d.opts[order[i]].a);
            if(v > best) { best = v; cur = i; }
        }
        char title[40] = "Target: ";
        if(d.source >= 0) str_cat(title, g.def(d.source).name, 40);
        while(true)
        {
            hover_ = d.opts[order[cur]].a;
            redraw();
            str_copy(log_, title, 29);
            const Slot* s = find_slot(hover_);
            place_cursor(s);
            if(!s)
            {
                // target not on the table (e.g. a spell on the stack)
                char buf[40];
                g.describe_target(hover_, buf, 40);
                str_copy(hint_, buf, 29);
                draw_messages();
                text_->commit();
            }
            else
            {
                hover_text();
                draw_messages();
                text_->commit();
            }
            tick();
            while(true)
            {
                if(bn::keypad::left_pressed() || bn::keypad::up_pressed()) { cur = (cur + n - 1) % n; break; }
                if(bn::keypad::right_pressed() || bn::keypad::down_pressed()) { cur = (cur + 1) % n; break; }
                if(bn::keypad::r_pressed() && hover_ >= 0) { detail(hover_); break; }
                if(bn::keypad::a_pressed())
                {
                    hover_ = NO_OBJ;
                    place_cursor(nullptr);
                    redraw();
                    return order[cur];
                }
                tick();
            }
        }
    }

    void Battle::pick_attackers(const Decision& d, int* out)
    {
        int n = d.nopts;
        for(int i = 0; i < n; ++i) out[i] = 0;
        int cur = 0;
        while(true)
        {
            for(int i = 0; i < n; ++i) mark_[d.opts[i].a] = out[i] ? MK_ATTACK_SEL : MK_NONE;
            hover_ = d.opts[cur].a;
            str_copy(log_, "Attack: A toggle L all START go", 29);
            redraw();
            place_cursor(find_slot(hover_));
            hover_text();
            tick();
            bool done = false;
            while(true)
            {
                if(bn::keypad::left_pressed() || bn::keypad::up_pressed()) { cur = (cur + n - 1) % n; break; }
                if(bn::keypad::right_pressed() || bn::keypad::down_pressed()) { cur = (cur + 1) % n; break; }
                if(bn::keypad::a_pressed()) { out[cur] = !out[cur]; break; }
                if(bn::keypad::l_pressed())
                {
                    bool all = true;
                    for(int i = 0; i < n; ++i) if(!out[i]) all = false;
                    for(int i = 0; i < n; ++i) out[i] = !all;
                    break;
                }
                if(bn::keypad::r_pressed()) { detail(hover_); break; }
                if(bn::keypad::start_pressed()) { done = true; break; }
                tick();
            }
            if(done) break;
        }
        for(int i = 0; i < n; ++i) mark_[d.opts[i].a] = MK_NONE;
        hover_ = NO_OBJ;
        place_cursor(nullptr);
        redraw();
    }

    void Battle::pick_blockers(const Decision& d, int* out)
    {
        Game& g = *g_;
        int n = d.nopts;
        for(int i = 0; i < n; ++i) out[i] = -1;
        for(int k = 0; k < d.natk; ++k)
        {
            mark_[d.atk[k]] = MK_ATK_NUM;
            mark_num_[d.atk[k]] = uint8_t(k);
        }
        int cur = 0;
        while(true)
        {
            for(int i = 0; i < n; ++i)
            {
                int b = d.opts[i].a;
                mark_[b] = MK_NONE;
                for(int k = 0; k < d.natk; ++k)
                    if(out[i] == d.atk[k]) { mark_[b] = MK_BLOCK_NUM; mark_num_[b] = uint8_t(k); }
            }
            hover_ = d.opts[cur].a;
            str_copy(log_, "Block: A assign START done", 29);
            redraw();
            place_cursor(find_slot(hover_));
            {
                char buf[48] = "";
                str_cat(buf, g.def(hover_).name, 48);
                if(out[cur] >= 0)
                {
                    str_cat(buf, " > ", 48);
                    str_cat(buf, g.def(out[cur]).name, 48);
                }
                str_copy(hint_, buf, 29);
                draw_messages();
                text_->commit();
            }
            tick();
            bool done = false;
            while(true)
            {
                if(bn::keypad::left_pressed() || bn::keypad::up_pressed()) { cur = (cur + n - 1) % n; break; }
                if(bn::keypad::right_pressed() || bn::keypad::down_pressed()) { cur = (cur + 1) % n; break; }
                if(bn::keypad::a_pressed())
                {
                    // cycle: none -> each attacker this creature can block -> none
                    int k = -1;
                    for(int j = 0; j < d.natk; ++j) if(d.atk[j] == out[cur]) k = j;
                    int next = -1;
                    for(int j = k + 1; j < d.natk; ++j)
                        if(g.can_block(hover_, d.atk[j])) { next = d.atk[j]; break; }
                    out[cur] = next;
                    break;
                }
                if(bn::keypad::b_pressed()) { out[cur] = -1; break; }
                if(bn::keypad::r_pressed()) { detail(hover_); break; }
                if(bn::keypad::start_pressed()) { done = true; break; }
                tick();
            }
            if(done) break;
        }
        for(int i = 0; i < n; ++i) mark_[d.opts[i].a] = MK_NONE;
        for(int k = 0; k < d.natk; ++k) mark_[d.atk[k]] = MK_NONE;
        hover_ = NO_OBJ;
        place_cursor(nullptr);
        redraw();
    }

    int Battle::list_menu(const char* title, const char* const* labels, const int16_t* cards, int n)
    {
        constexpr int VIS = 14;
        int cur = 0, top = 0;
        place_cursor(nullptr);
        frame_->window(0, 1, 30, VIS + 4);
        bn::sprite_ptr arrow = bn::sprite_items::menu_arrow.create_sprite(0, 0);
        arrow.set_bg_priority(0);
        while(true)
        {
            if(cur < top) top = cur;
            if(cur >= top + VIS) top = cur - VIS + 1;
            text_->fill(0, 1, 30, VIS + 4, 0, 0);
            text_->text(2, 2, title, PAL_TEXT_YELLOW, 26);
            for(int i = 0; i < VIS && top + i < n; ++i) text_->text(3, 3 + i, labels[top + i], PAL_TEXT_WHITE, 25);
            if(top > 0) text_->text(28, 3, "^", PAL_TEXT_YELLOW);
            if(top + VIS < n) text_->text(28, 2 + VIS, "v", PAL_TEXT_YELLOW);
            text_->text(2, 3 + VIS, cards ? "A:choose R:info" : "A:choose", PAL_TEXT_GRAY);
            frame_->commit();
            text_->commit();
            arrow.set_position(2 * 8 - 120 + 4, (3 + cur - top) * 8 - 80 + 4);
            tick();
            while(true)
            {
                if(bn::keypad::up_pressed()) { cur = (cur + n - 1) % n; break; }
                if(bn::keypad::down_pressed()) { cur = (cur + 1) % n; break; }
                if(bn::keypad::left_pressed()) { cur = bn::max(0, cur - VIS); break; }
                if(bn::keypad::right_pressed()) { cur = bn::min(n - 1, cur + VIS); break; }
                if(bn::keypad::r_pressed() && cards && cards[cur] >= 0)
                {
                    arrow.set_visible(false);
                    show_card_detail(*frame_, *text_, cards[cur]);
                    frame_->window(0, 1, 30, VIS + 4);
                    arrow.set_visible(true);
                    break;
                }
                if(bn::keypad::a_pressed())
                {
                    frame_->fill(0, 0, 30, 20, 0, 0);
                    frame_->commit();
                    redraw();
                    return cur;
                }
                tick();
            }
        }
    }

    int Battle::generic_list(const Decision& d)
    {
        Game& g = *g_;
        static char lab[MAX_OPTS][28];
        static const char* labels[MAX_OPTS];
        static int16_t cards[MAX_OPTS];
        static const char* const color_names[5] = { "White", "Blue", "Black", "Red", "Green" };
        int n = d.nopts;
        bool any_card = false;
        for(int i = 0; i < n; ++i)
        {
            const Option& o = d.opts[i];
            cards[i] = -1;
            lab[i][0] = 0;
            switch(o.kind)
            {
            case O_CARD:
                str_copy(lab[i], g.def(o.a).name, 26);
                cards[i] = g.obj[o.a].card;
                any_card = true;
                break;
            case O_PASS: str_copy(lab[i], "(none)", 26); break;
            case O_MODE: mode_label(g.obj[d.source].card, o.a, lab[i], 26); break;
            case O_COLOR: str_copy(lab[i], color_names[o.a % 5], 26); break;
            case O_NUMBER: str_cat_int(lab[i], o.a, 26); break;
            default: str_copy(lab[i], "?", 26); break;
            }
            labels[i] = lab[i];
        }
        char title[40] = "";
        if(d.source >= 0 && d.type != D_CARD) { str_cat(title, g.def(d.source).name, 40); str_cat(title, ": ", 40); }
        str_cat(title, d.prompt ? d.prompt : "Choose", 40);
        return list_menu(title, labels, any_card ? cards : nullptr, n);
    }

    int Battle::play()
    {
        redraw();
        g_->run();
        int w = g_->winner;
        hover_ = NO_OBJ;
        place_cursor(nullptr);
        redraw();
        frame_->window(6, 7, 18, 4);
        text_->fill(6, 7, 18, 4, 0, 0);
        text_->text(w == ME ? 10 : 9, 8, w == ME ? "YOU WIN!" : w == AI ? "YOU LOSE..." : "DRAW", w == ME ? PAL_TEXT_YELLOW : PAL_TEXT_RED);
        text_->text(8, 9, "Press A", PAL_TEXT_GRAY);
        frame_->commit();
        text_->commit();
        bn::core::update();
        while(!bn::keypad::a_pressed()) tick();
        frame_->fill(0, 0, 30, 20, 0, 0);
        frame_->commit();
        bn::core::update();
        return w == ME ? 0 : w == AI ? 1 : -1;
    }
}

void run_battle()
{
    Opponent opp = app.pending_battle;
    app.pending_battle = OPP_NONE;
    int result;
    {
        auto battle = bn::make_unique<Battle>(opp);
        result = battle->play();
    }
    if(result == 0) ++app.save.wins;
    else if(result == 1) ++app.save.losses;
    app.last_opponent = opp;
    app.last_result = int8_t(result);
    app.next = SceneId::OVERWORLD;
}

}
