#include "dd_card_ui.h"

#include "bn_core.h"
#include "bn_keypad.h"
#include "bn_sprite_ptr.h"
#include "bn_sprite_items_card_art.h"
#include "bn_sprite_palette_items_art_pal_w.h"
#include "bn_sprite_palette_items_art_pal_u.h"
#include "bn_sprite_palette_items_art_pal_b.h"
#include "bn_sprite_palette_items_art_pal_r.h"
#include "bn_sprite_palette_items_art_pal_g.h"
#include "bn_sprite_palette_items_art_pal_a.h"
#include "bn_sprite_palette_items_art_pal_m.h"
#include "bn_sprite_palette_items_art_pal_l.h"
#include "dd_ui_tiles.h"
#include "dd_game.h"

namespace dd
{

int card_pal(const CardDef& c)
{
    using namespace ui;
    int n = 0, last = 0;
    for(int i = 0; i < 5; ++i) if(c.colors & (1 << i)) { ++n; last = i; }
    if(n > 1) return PAL_CARD_M;
    if(n == 1) return PAL_CARD_W + last;
    if(c.types & TY_LAND)
    {
        // basic land types take their mana color
        for(int i = 0; i < 5; ++i) if(c.land_sub == (1 << i)) return PAL_CARD_W + i;
        return PAL_CARD_L;
    }
    if(c.types & TY_ARTIFACT) return PAL_CARD_A;
    return PAL_CARD_L;
}

void cost_string(const Mana& m, char* buf, int n)
{
    buf[0] = 0;
    static const char sym[5] = { 'W', 'U', 'B', 'R', 'G' };
    if(m.x) str_cat(buf, m.x > 1 ? "XX" : "X", n);
    if(m.n[MC]) str_cat_int(buf, m.n[MC], n);
    for(int c = 0; c < 5; ++c)
        for(int k = 0; k < m.n[c]; ++k)
        {
            char s[2] = { sym[c], 0 };
            str_cat(buf, s, n);
        }
    if(!buf[0]) str_cat(buf, "0", n);
}

void draw_card_back(BgLayer& board, int x, int y)
{
    for(int ty = 0; ty < 4; ++ty)
        for(int tx = 0; tx < 3; ++tx)
            board.set(x + tx, y + ty, ui::T_CARD_BACK + ty * 3 + tx, ui::PAL_CARD_L);
}

void draw_mini_card(BgLayer& board, BgLayer& text, int x, int y, int card, bool dim,
                    const char* tag, int tag_pal, int power, int toughness)
{
    using namespace ui;
    const CardDef& c = g_cards[card];
    int pal = dim ? PAL_CARD_D : card_pal(c);
    board.set(x, y, T_CARD_HL, pal);
    board.set(x + 1, y, T_CARD_HM, pal);
    board.set(x + 2, y, T_CARD_HR, pal);
    int art = T_ART_BASE + c.art * 6;
    for(int ty = 0; ty < 2; ++ty)
        for(int tx = 0; tx < 3; ++tx) board.set(x + tx, y + 1 + ty, art + ty * 3 + tx, pal);
    board.set(x, y + 3, T_CARD_FL, pal);
    board.set(x + 1, y + 3, T_CARD_FM, pal);
    board.set(x + 2, y + 3, T_CARD_FR, pal);
    text.fill(x, y, 3, 4, 0, 0);
    char head[4];
    if(tag)
    {
        str_copy(head, tag, 4);
    }
    else
    {
        head[0] = c.name[0];
        head[1] = c.name[1];
        head[2] = c.name[2] == ' ' ? 0 : c.name[2];
        head[3] = 0;
    }
    text.text(x, y, head, tag ? tag_pal : PAL_TEXT_DARK, 3);
    if(c.types & TY_CREATURE)
    {
        char pt[12] = "";
        str_cat_int(pt, power, 12);
        str_cat(pt, "/", 12);
        str_cat_int(pt, toughness, 12);
        if(str_len(pt) > 3)
        {
            pt[0] = 0;
            str_cat_int(pt, power, 12);
            str_cat_int(pt, toughness, 12);
        }
        text.text(x, y + 3, pt, PAL_TEXT_WHITE, 3);
    }
}

void draw_land_chip(BgLayer& board, BgLayer& text, int x, int y, int card, bool tapped)
{
    using namespace ui;
    const CardDef& c = g_cards[card];
    int pal = tapped ? PAL_CARD_D : card_pal(c);
    board.set(x, y, T_CARD_HL, pal);
    board.set(x + 1, y, T_CARD_HR, pal);
    board.set(x, y + 1, T_CARD_FL, pal);
    board.set(x + 1, y + 1, T_CARD_FR, pal);
    text.fill(x, y, 2, 2, 0, 0);
    char s[3] = { c.name[0], c.name[1], 0 };
    text.text(x, y, s, PAL_TEXT_DARK, 2);
}

namespace
{
    const bn::sprite_palette_item& art_palette(const CardDef& c)
    {
        using namespace ui;
        switch(card_pal(c))
        {
        case PAL_CARD_W: return bn::sprite_palette_items::art_pal_w;
        case PAL_CARD_U: return bn::sprite_palette_items::art_pal_u;
        case PAL_CARD_B: return bn::sprite_palette_items::art_pal_b;
        case PAL_CARD_R: return bn::sprite_palette_items::art_pal_r;
        case PAL_CARD_G: return bn::sprite_palette_items::art_pal_g;
        case PAL_CARD_A: return bn::sprite_palette_items::art_pal_a;
        case PAL_CARD_M: return bn::sprite_palette_items::art_pal_m;
        default: return bn::sprite_palette_items::art_pal_l;
        }
    }

    // Copy the n-th line (0-based) of `text` that satisfies `pred` into buf.
    template<typename Pred>
    bool nth_line(const char* text, int n, Pred pred, char* buf, int len)
    {
        const char* p = text;
        while(*p)
        {
            const char* e = p;
            while(*e && *e != '\n') ++e;
            if(pred(p, e))
            {
                if(n == 0)
                {
                    int k = 0;
                    for(const char* q = p; q < e && k < len - 1; ++q) buf[k++] = *q;
                    buf[k] = 0;
                    return true;
                }
                --n;
            }
            p = *e ? e + 1 : e;
        }
        return false;
    }
}

void ability_label(int card, int ability_index, char* buf, int n)
{
    const CardDef& c = g_cards[card];
    int k = 0;
    bool found = false;
    for(int a = 0; a < c.ab_count; ++a)
    {
        int kind = g_abilities[c.ab_start + a].kind;
        if(c.ab_start + a == ability_index) { found = true; break; }
        if(kind == AK_ACTIVATED || kind == AK_MANA) ++k;
    }
    bool basic_mana = (c.types & TY_LAND) && c.land_sub;
    if(found && !basic_mana &&
       nth_line(c.text, k, [](const char* s, const char* e) { for(; s < e; ++s) if(*s == ':') return true; return false; }, buf, n))
        return;
    str_copy(buf, "Activate ability", n);
}

void mode_label(int card, int ability_index, char* buf, int n)
{
    const CardDef& c = g_cards[card];
    int k = 0;
    for(int a = 0; a < c.ab_count; ++a)
    {
        if(c.ab_start + a == ability_index) break;
        if(g_abilities[c.ab_start + a].kind == AK_SPELL) ++k;
    }
    char tmp[96];
    if(nth_line(c.text, k, [](const char* s, const char*) { return s[0] == '*'; }, tmp, 96))
    {
        str_copy(buf, tmp[1] == ' ' ? tmp + 2 : tmp, n);
        return;
    }
    str_copy(buf, "Mode", n);
}

void show_card_detail(BgLayer& frame, BgLayer& text, int card, const char* extra)
{
    using namespace ui;
    const CardDef& c = g_cards[card];
    frame.window(0, 0, 30, 20);
    text.fill(0, 0, 30, 20, 0, 0);
    text.text(1, 1, c.name, PAL_TEXT_YELLOW, 22);
    char cost[24];
    if(!(c.types & TY_LAND))
    {
        cost_string(c.cost, cost, 24);
        text.text(1, 2, "Cost ", PAL_TEXT_GRAY);
        text.text(6, 2, cost, PAL_TEXT_WHITE, 16);
    }
    char tl[64];
    str_copy(tl, c.type_line, 64);
    text.text(1, 3, tl, PAL_TEXT_BLUE, 23);
    if(c.types & TY_CREATURE)
    {
        char pt[16] = "";
        if(c.flags & CDF_STAR_PT) str_cat(pt, "*/*", 16);
        else
        {
            str_cat_int(pt, c.power, 16);
            str_cat(pt, "/", 16);
            str_cat_int(pt, c.toughness, 16);
        }
        text.text(1, 4, pt, PAL_TEXT_WHITE);
    }
    char set[48];
    str_copy(set, g_set_names[c.set], 48);
    text.text(1, 18, set, PAL_TEXT_GRAY, 22);
    if(!(c.flags & CDF_PLAYABLE)) text.text(24, 18, "VIEW", PAL_TEXT_RED);

    static char lines[30][28];
    int nl = wrap_text(c.text, 27, &lines[0][0], 26);
    if(extra && nl < 30) str_copy(lines[nl++], extra, 28);
    constexpr int TOP = 6, VIS = 11;
    bn::sprite_ptr art = bn::sprite_items::card_art.create_sprite(120 - 36, -80 + 28, c.art);
    art.set_palette(art_palette(c));
    art.set_scale(2);
    art.set_bg_priority(0);
    int scroll = 0;
    frame.commit();
    bn::core::update();
    while(true)
    {
        text.fill(1, TOP, 28, VIS, 0, 0);
        for(int i = 0; i < VIS && scroll + i < nl; ++i) text.text(1, TOP + i, lines[scroll + i], PAL_TEXT_WHITE, 28);
        text.fill(28, TOP, 1, VIS, 0, 0);
        if(scroll > 0) text.text(28, TOP, "^", PAL_TEXT_YELLOW);
        if(scroll + VIS < nl) text.text(28, TOP + VIS - 1, "v", PAL_TEXT_YELLOW);
        text.commit();
        bn::core::update();
        if(bn::keypad::a_pressed() || bn::keypad::b_pressed() || bn::keypad::r_pressed()) break;
        if(bn::keypad::down_pressed() && scroll + VIS < nl) ++scroll;
        if(bn::keypad::up_pressed() && scroll > 0) --scroll;
    }
    frame.fill(0, 0, 30, 20, 0, 0);
    text.fill(0, 0, 30, 20, 0, 0);
    frame.commit();
    text.commit();
}

}
