// Duel Days '98 - card drawing helpers shared by the battle and binder screens.
#ifndef DD_CARD_UI_H
#define DD_CARD_UI_H

#include "dd_bg_layer.h"
#include "dd_carddb.h"

namespace dd
{

// Card frame palette bank (ui::PAL_CARD_*) for a card.
int card_pal(const CardDef& c);

// "2RR", "XG", "0" ...
void cost_string(const Mana& m, char* buf, int n);

// 3x4 mini card. `tag` (3 chars max) is drawn on the header; nullptr = name initials.
void draw_mini_card(BgLayer& board, BgLayer& text, int x, int y, int card, bool dim,
                    const char* tag, int tag_pal, int power, int toughness);
void draw_card_back(BgLayer& board, int x, int y);
// 2x2 land chip
void draw_land_chip(BgLayer& board, BgLayer& text, int x, int y, int card, bool tapped);

// Full-screen card detail view. Extra lines (e.g. counters) can be passed in `extra`.
// Blocks until B/A/R is pressed.
void show_card_detail(BgLayer& frame, BgLayer& text, int card, const char* extra = nullptr);

// Text for the k-th activated/mana ability line of a card (falls back to "Activate").
void ability_label(int card, int ability_index, char* buf, int n);
// Text for a modal spell mode.
void mode_label(int card, int ability_index, char* buf, int n);

}

#endif
