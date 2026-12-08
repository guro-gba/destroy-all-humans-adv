// Duel Days '98 - preconstructed decks (real cards from the 1998 card pool).
#include "dd_decks.h"
#include "dd_carddb.h"

namespace dd
{

namespace
{
    struct Entry
    {
        uint8_t count;
        const char* name;
    };

    constexpr Entry starter[] = {
        { 3, "Llanowar Elves" }, { 2, "Savannah Lions" }, { 3, "Grizzly Bears" },
        { 2, "White Knight" }, { 2, "River Boa" }, { 2, "Benalish Knight" },
        { 2, "Pearled Unicorn" }, { 2, "Trained Armodon" }, { 2, "Wild Griffin" },
        { 1, "Uktabi Orangutan" }, { 1, "Serra Angel" }, { 1, "Craw Wurm" },
        { 1, "Samite Healer" }, { 1, "Ironroot Treefolk" }, { 1, "Armored Pegasus" },
        { 3, "Giant Growth" }, { 2, "Swords to Plowshares" }, { 2, "Pacifism" },
        { 1, "Disenchant" }, { 1, "Healing Salve" }, { 1, "Overrun" },
        { 12, "Forest" }, { 12, "Plains" },
        { 0, nullptr }
    };

    constexpr Entry rival1[] = {
        { 4, "Mogg Fanatic" }, { 3, "Raging Goblin" }, { 2, "Goblin Raider" },
        { 2, "Mogg Raider" }, { 1, "Goblin King" }, { 2, "Ball Lightning" },
        { 2, "Viashino Warrior" }, { 1, "Hulking Cyclops" }, { 1, "Fire Ants" },
        { 2, "Goblin Hero" }, { 1, "Talruum Minotaur" }, { 1, "Shivan Dragon" },
        { 4, "Lightning Bolt" }, { 4, "Shock" }, { 2, "Volcanic Hammer" },
        { 2, "Lava Axe" }, { 2, "Stone Rain" },
        { 24, "Mountain" },
        { 0, nullptr }
    };

    const Entry* lists[DECK_COUNT] = { starter, rival1 };
    const char* names[DECK_COUNT] = { "Hometown Starter", "Goblin Sligh" };
}

int deck_list(DeckId id, int16_t* out, int max)
{
    int n = 0;
    for(const Entry* e = lists[id]; e->name; ++e)
    {
        int c = find_card(e->name);
        if(c < 0) continue;
        for(int k = 0; k < e->count && n < max; ++k) out[n++] = int16_t(c);
    }
    return n;
}

const char* deck_name(DeckId id)
{
    return names[id];
}

}
