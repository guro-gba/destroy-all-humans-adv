// Title screen and visual-novel intro.
#include "bn_core.h"
#include "bn_keypad.h"
#include "bn_unique_ptr.h"
#include "bn_regular_bg_items_title_bg.h"
#include "bn_bg_palette_items_dialog_palette.h"
#include "dd_app.h"
#include "dd_bg_layer.h"
#include "dd_dialogue.h"
#include "dd_ui_tiles.h"
#include "bn_log.h"

namespace dd
{

void run_title()
{
    bn::regular_bg_ptr title = bn::regular_bg_items::title_bg.create_bg(8, 48);
    title.set_priority(3);
    auto frame = bn::make_unique<BgLayer>(bn::bg_palette_items::dialog_palette, 1);
    auto text = bn::make_unique<BgLayer>(bn::bg_palette_items::dialog_palette, 0);
    text->text(1, 18, "Unofficial fan game.", ui::PAL_TEXT_WHITE);
    text->text(1, 19, "Card data via Scryfall.", ui::PAL_TEXT_WHITE);
    text->commit();
    int t = 0;
    while(true)
    {
        bool on = (t / 30) % 2 == 0;
        text->fill(9, 15, 12, 1, 0, 0);
        if(on) text->text(9, 15, "PRESS START", ui::PAL_TEXT_YELLOW);
        text->commit();
        bn::core::update();
        ++t;
        app.seed = app.seed * 1664525u + 1013904223u;
        if(bn::keypad::start_pressed() || bn::keypad::a_pressed()) break;
    }
    text->fill(9, 15, 12, 1, 0, 0);
    text->commit();
    bool can_continue = load_game();
    Dialogue dlg(*frame, *text);
    int choice = 0;
    if(can_continue)
    {
        const char* opts[2] = { "Continue", "New Game" };
        choice = dlg.choose(opts, 2);
    }
    else
    {
        const char* opts[1] = { "New Game" };
        dlg.choose(opts, 1);
        choice = 1;
    }
    if(choice == 1)
    {
        new_game();
        app.next = SceneId::INTRO;
    }
    else
    {
        app.next = SceneId::OVERWORLD;
    }
}

void run_intro()
{
    auto frame = bn::make_unique<BgLayer>(bn::bg_palette_items::dialog_palette, 1);
    auto text = bn::make_unique<BgLayer>(bn::bg_palette_items::dialog_palette, 0);
    text->text(9, 5, "AUTUMN, 1998", ui::PAL_TEXT_YELLOW);
    text->commit();
    Dialogue dlg(*frame, *text);
    dlg.narrate("The autumn you turned twenty-two, you came home to Hoshigaoka with no job, no plans and a shoebox of cards you hadn't touched since high school.");
    dlg.narrate("Down the street, the old toy store has become a card shop called DUEL DAYS. A banner out front reads: URZA'S SAGA - OUT NOW!");
    dlg.narrate("You tell yourself you're only going to look. Everybody says that.");
    dlg.close();
    text->fill(0, 5, 30, 1, 0, 0);
    text->commit();
    set_flag(FLAG_INTRO_DONE);
    app.next = SceneId::OVERWORLD;
}

}
