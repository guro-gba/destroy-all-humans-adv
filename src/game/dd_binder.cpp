// Card binder: browse every card in the 1998 pool, or the player's deck.
#include "bn_core.h"
#include "bn_keypad.h"
#include "bn_sprite_ptr.h"
#include "bn_unique_ptr.h"
#include "bn_sprite_items_menu_arrow.h"
#include "bn_bg_palette_items_ui_palette.h"
#include "dd_app.h"
#include "dd_bg_layer.h"
#include "dd_card_ui.h"
#include "dd_decks.h"
#include "dd_game.h"
#include "dd_ui_tiles.h"

namespace dd
{

namespace
{
    using namespace ui;

    constexpr int VIS = 14;
    constexpr int MAX_ENTRIES = 3500;

    enum Filter { F_ALL, F_W, F_U, F_B, F_R, F_G, F_MULTI, F_COLORLESS, F_PLAYABLE, F_COUNT };
    const char* const FILTER_NAMES[F_COUNT] = { "All", "White", "Blue", "Black", "Red", "Green", "Multicolor", "Colorless", "Playable" };

    int16_t entries[MAX_ENTRIES];
    uint8_t counts[MAX_ENTRIES];

    bool pass(const CardDef& c, int f)
    {
        int ncol = 0;
        for(int i = 0; i < 5; ++i) if(c.colors & (1 << i)) ++ncol;
        switch(f)
        {
        case F_ALL: return true;
        case F_MULTI: return ncol > 1;
        case F_COLORLESS: return ncol == 0;
        case F_PLAYABLE: return (c.flags & CDF_PLAYABLE) != 0;
        default: return ncol == 1 && (c.colors & (1 << (f - F_W)));
        }
    }

    int build(bool deck, int filter)
    {
        int n = 0;
        if(deck)
        {
            int16_t list[MAX_DECK];
            int dn = deck_list(DECK_PLAYER_STARTER, list, MAX_DECK);
            for(int i = 0; i < dn; ++i)
            {
                int k = 0;
                while(k < n && entries[k] != list[i]) ++k;
                if(k == n) { entries[n] = list[i]; counts[n] = 0; ++n; }
                ++counts[k];
            }
            return n;
        }
        for(int i = 0; i < g_card_count && n < MAX_ENTRIES; ++i)
        {
            if(!pass(g_cards[i], filter)) continue;
            entries[n] = int16_t(i);
            counts[n] = 0;
            ++n;
        }
        return n;
    }
}

void run_binder()
{
    bool deck = app.binder_mode == 1;
    auto board = bn::make_unique<BgLayer>(bn::bg_palette_items::ui_palette, 2);
    auto frame = bn::make_unique<BgLayer>(bn::bg_palette_items::ui_palette, 1);
    auto text = bn::make_unique<BgLayer>(bn::bg_palette_items::ui_palette, 0);
    for(int y = 0; y < 20; ++y)
        for(int x = 0; x < 30; ++x) board->set(x, y, ((x + y) & 1) ? T_FELT2 : T_FELT, 0);
    board->window(0, 0, 21, 20);
    board->commit();
    int filter = F_ALL;
    int n = build(deck, filter);
    int cur = 0, top = 0;
    bn::sprite_ptr arrow = bn::sprite_items::menu_arrow.create_sprite(0, 0);
    arrow.set_bg_priority(0);
    int t = 0;
    bool dirty = true;
    while(true)
    {
        if(dirty)
        {
            if(cur >= n) cur = n ? n - 1 : 0;
            if(cur < top) top = cur;
            if(cur >= top + VIS) top = cur - VIS + 1;
            text->fill(0, 0, 30, 20, 0, 0);
            char title[32] = "";
            str_cat(title, deck ? deck_name(DECK_PLAYER_STARTER) : "Binder: ", 32);
            if(!deck) str_cat(title, FILTER_NAMES[filter], 32);
            text->text(1, 1, title, PAL_TEXT_YELLOW, 19);
            for(int i = 0; i < VIS && top + i < n; ++i)
            {
                const CardDef& c = g_cards[entries[top + i]];
                char line[28] = "";
                if(deck)
                {
                    str_cat_int(line, counts[top + i], 28);
                    str_cat(line, " ", 28);
                }
                str_cat(line, c.name, 28);
                text->text(2, 3 + i, line, (c.flags & CDF_PLAYABLE) ? PAL_TEXT_WHITE : PAL_TEXT_GRAY, 18);
            }
            char pos[24] = "";
            str_cat_int(pos, n ? cur + 1 : 0, 24);
            str_cat(pos, "/", 24);
            str_cat_int(pos, n, 24);
            text->text(1, 18, pos, PAL_TEXT_GRAY);
            // preview card on the right
            board->fill(21, 0, 9, 20, 0, 0);
            for(int y = 0; y < 20; ++y)
                for(int x = 21; x < 30; ++x) board->set(x, y, ((x + y) & 1) ? T_FELT2 : T_FELT, 0);
            if(n)
            {
                const CardDef& c = g_cards[entries[cur]];
                draw_mini_card(*board, *text, 24, 2, entries[cur], false, nullptr, 0, c.power, c.toughness);
                char cost[16];
                if(!(c.types & TY_LAND))
                {
                    cost_string(c.cost, cost, 16);
                    text->text(22, 7, cost, PAL_TEXT_WHITE, 8);
                }
                text->text(22, 8, (c.flags & CDF_PLAYABLE) ? "playable" : "view", (c.flags & CDF_PLAYABLE) ? PAL_TEXT_GREEN : PAL_TEXT_GRAY);
            }
            text->text(22, 12, "A info", PAL_TEXT_GRAY);
            if(!deck) text->text(22, 13, "SEL", PAL_TEXT_GRAY), text->text(22, 14, "filter", PAL_TEXT_GRAY);
            text->text(22, 15, "L/R", PAL_TEXT_GRAY);
            text->text(22, 16, "page", PAL_TEXT_GRAY);
            text->text(22, 17, "B back", PAL_TEXT_GRAY);
            board->commit();
            text->commit();
            dirty = false;
        }
        arrow.set_position(1 * 8 - 120 + 4, (3 + cur - top) * 8 - 80 + 4);
        arrow.set_tiles(bn::sprite_items::menu_arrow.tiles_item(), (++t / 12) & 1);
        bn::core::update();
        if(bn::keypad::b_pressed()) break;
        if(n && bn::keypad::up_pressed()) { cur = (cur + n - 1) % n; dirty = true; }
        if(n && bn::keypad::down_pressed()) { cur = (cur + 1) % n; dirty = true; }
        if(bn::keypad::l_pressed()) { cur = bn::max(0, cur - VIS); dirty = true; }
        if(bn::keypad::r_pressed()) { cur = bn::min(n - 1, cur + VIS); dirty = true; }
        if(!deck && bn::keypad::select_pressed())
        {
            filter = (filter + 1) % F_COUNT;
            n = build(deck, filter);
            cur = top = 0;
            dirty = true;
        }
        if(n && bn::keypad::a_pressed())
        {
            arrow.set_visible(false);
            show_card_detail(*frame, *text, entries[cur]);
            arrow.set_visible(true);
            dirty = true;
        }
    }
    app.next = SceneId::OVERWORLD;
}

}
