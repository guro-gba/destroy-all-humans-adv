#include "dd_dialogue.h"

#include "bn_core.h"
#include "bn_keypad.h"
#include "bn_sprite_items_portrait_hattori.h"
#include "bn_sprite_items_portrait_tetsu.h"
#include "bn_sprite_items_portrait_rin.h"
#include "bn_sprite_items_next_arrow.h"
#include "bn_sprite_items_menu_arrow.h"
#include "dd_ui_tiles.h"
#include "dd_game.h"
#include "bn_log.h"

namespace dd
{

namespace
{
    constexpr int BOX_Y = 14;
    constexpr int BOX_H = 6;
    constexpr int LINES = 4;
    constexpr int WIDTH = 27;

    const bn::sprite_item& portrait_item(Portrait p)
    {
        switch(p)
        {
        case P_TETSU: return bn::sprite_items::portrait_tetsu;
        case P_RIN: return bn::sprite_items::portrait_rin;
        default: return bn::sprite_items::portrait_hattori;
        }
    }
}

void wait_frames(int frames)
{
    for(int i = 0; i < frames; ++i) bn::core::update();
}

Dialogue::Dialogue(BgLayer& frame, BgLayer& text) :
    frame_(frame), text_(text)
{
}

void Dialogue::show_portrait(Portrait p, Expr e, bool right)
{
    if(p == P_NONE)
    {
        top_.reset();
        bottom_.reset();
        shown_ = P_NONE;
        return;
    }
    int x = right ? 120 - 40 : -120 + 40;
    const bn::sprite_item& item = portrait_item(p);
    if(shown_ != p || !top_)
    {
        top_ = item.create_sprite(x, -80 + 32 + 8, e);
        bottom_ = item.create_sprite(x, -80 + 96 + 8, 3);
        // below the window layer (priority 1) so the box covers the portrait's lower half,
        // in front of every overworld sprite
        top_->set_bg_priority(2);
        bottom_->set_bg_priority(2);
        top_->set_z_order(-32000);
        bottom_->set_z_order(-32000);
        shown_ = p;
    }
    else
    {
        top_->set_tiles(item.tiles_item(), e);
        top_->set_x(x);
        bottom_->set_x(x);
    }
}

void Dialogue::draw_box(const char* name)
{
    frame_.fill(0, BOX_Y - 3, 30, BOX_H + 3, 0, 0);
    text_.fill(0, BOX_Y - 3, 30, BOX_H + 3, 0, 0);
    frame_.window(0, BOX_Y, 30, BOX_H);
    if(name && name[0])
    {
        int w = str_len(name) + 2;
        frame_.window(1, BOX_Y - 2, w, 3);
        text_.text(2, BOX_Y - 1, name, ui::PAL_TEXT_YELLOW);
    }
    frame_.commit();
    text_.commit();
}

void Dialogue::type_page(char lines[][28], int first, int count)
{
    for(int l = 0; l < LINES; ++l) text_.fill(1, BOX_Y + 1 + l, 28, 1, 0, 0);
    text_.commit();
    bool skip = false;
    for(int l = 0; l < count; ++l)
    {
        const char* s = lines[first + l];
        for(int i = 0; s[i]; ++i)
        {
            char buf[2] = { s[i], 0 };
            text_.text(1 + i, BOX_Y + 1 + l, buf, ui::PAL_TEXT_WHITE);
            if(bn::keypad::a_pressed() || bn::keypad::b_pressed()) skip = true;
            if(!skip && (i % 2 == 0))
            {
                text_.commit();
                bn::core::update();
            }
        }
    }
    text_.commit();
}

void Dialogue::wait_advance()
{
    arrow_ = bn::sprite_items::next_arrow.create_sprite(104, 64);
    arrow_->set_bg_priority(0);
    int t = 0;
    bn::core::update();
    while(!bn::keypad::a_pressed() && !bn::keypad::b_pressed())
    {
        ++t;
        arrow_->set_tiles(bn::sprite_items::next_arrow.tiles_item(), (t / 16) & 1);
        bn::core::update();
    }
    arrow_.reset();
}

void Dialogue::say(const char* name, Portrait portrait, Expr expr, const char* text, bool right)
{
    show_portrait(portrait, expr, right);
    draw_box(name);
    char lines[24][WIDTH + 1];
    int n = wrap_text(text, WIDTH, &lines[0][0], 24);
    for(int first = 0; first < n; first += LINES)
    {
        int count = n - first < LINES ? n - first : LINES;
        type_page(lines, first, count);
        wait_advance();
    }
}

void Dialogue::narrate(const char* text)
{
    say(nullptr, P_NONE, E_NEUTRAL, text);
}

int Dialogue::choose(const char* const* options, int count, int initial)
{
    int w = 0;
    for(int i = 0; i < count; ++i) if(str_len(options[i]) > w) w = str_len(options[i]);
    w += 4;
    int x = 30 - w - 1;
    int y = BOX_Y - count - 2;
    frame_.window(x, y, w, count + 2);
    for(int i = 0; i < count; ++i)
    {
        text_.fill(x + 1, y + 1 + i, w - 2, 1, 0, 0);
        text_.text(x + 2, y + 1 + i, options[i], ui::PAL_TEXT_WHITE);
    }
    frame_.commit();
    text_.commit();
    int sel = initial;
    bn::sprite_ptr arrow = bn::sprite_items::menu_arrow.create_sprite(0, 0);
    arrow.set_bg_priority(0);
    int t = 0;
    bn::core::update();
    while(true)
    {
        if(bn::keypad::up_pressed()) sel = (sel + count - 1) % count;
        if(bn::keypad::down_pressed()) sel = (sel + 1) % count;
        arrow.set_position((x + 1) * 8 - 120 + 4, (y + 1 + sel) * 8 - 80 + 4);
        arrow.set_tiles(bn::sprite_items::menu_arrow.tiles_item(), (++t / 12) & 1);
        if(bn::keypad::a_pressed()) break;
        bn::core::update();
    }
    frame_.fill(x, y, w, count + 2, 0, 0);
    text_.fill(x, y, w, count + 2, 0, 0);
    frame_.commit();
    text_.commit();
    bn::core::update();
    return sel;
}

bool Dialogue::ask_yes_no(const char* yes, const char* no)
{
    const char* opts[2] = { yes, no };
    return choose(opts, 2) == 0;
}

void Dialogue::close()
{
    frame_.fill(0, BOX_Y - 3, 30, BOX_H + 3, 0, 0);
    text_.fill(0, BOX_Y - 3, 30, BOX_H + 3, 0, 0);
    frame_.commit();
    text_.commit();
    show_portrait(P_NONE, E_NEUTRAL, false);
    arrow_.reset();
}

}
