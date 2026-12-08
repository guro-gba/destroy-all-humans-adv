// Duel Days '98 - preconstructed decks.
#ifndef DD_DECKS_H
#define DD_DECKS_H

#include <stdint.h>

namespace dd
{

enum DeckId
{
    DECK_PLAYER_STARTER,   // green-white creatures ("Hometown Starter")
    DECK_RIVAL_1,          // Tetsu: red goblins and burn
    DECK_COUNT
};

// Fills `out` with card indices; returns the number of cards.
int deck_list(DeckId id, int16_t* out, int max);
const char* deck_name(DeckId id);

}

#endif
