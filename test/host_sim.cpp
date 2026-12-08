// Native AI-vs-AI simulator for the rules engine.
// Build: make -C test sim   Run: test/bin/sim [games] [seed] [-v]
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "dd_game.h"
#include "dd_ai.h"
#include "dd_decks.h"

using namespace dd;

struct Printer : Observer
{
    bool verbose = false;
    void event(Game& g, const Event& e) override
    {
        if(!verbose) return;
        switch(e.type)
        {
        case EV_TURN: printf("== Turn %d (P%d)  life %d/%d\n", e.amount, e.player, g.pl[0].life, g.pl[1].life); break;
        case EV_PHASE: break;
        case EV_DRAW: break;
        case EV_MESSAGE: case EV_CAST: case EV_DAMAGE: case EV_LIFE: case EV_BLOCK:
            if(e.text && e.text[0]) printf("   %s\n", e.text);
            break;
        default: break;
        }
    }
};

static uint32_t rng = 1;
static uint32_t rnd() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }

static int basic_for(int color)
{
    static const char* names[] = { "Plains", "Island", "Swamp", "Mountain", "Forest" };
    return find_card(names[color]);
}

// Random 60-card deck in two colors, only playable cards.
static int build_random_deck(int16_t* deck, int c1, int c2)
{
    int n = 0;
    uint8_t mask = uint8_t((1 << c1) | (1 << c2));
    static int16_t pool[4000];
    int np = 0;
    for(int i = 0; i < g_card_count; ++i)
    {
        const CardDef& d = g_cards[i];
        if(!(d.flags & CDF_PLAYABLE) || (d.types & TY_LAND) || (d.flags & CDF_ANTE)) continue;
        if(d.colors & ~mask) continue;
        if(d.cmc > 6) continue;
        pool[np++] = int16_t(i);
    }
    // nonbasic lands sometimes
    for(int k = 0; k < 36 && np; ++k) deck[n++] = pool[rnd() % np];
    for(int k = 0; k < 12; ++k) deck[n++] = int16_t(basic_for(c1));
    for(int k = 0; k < 12; ++k) deck[n++] = int16_t(basic_for(c2));
    return n;
}

int main(int argc, char** argv)
{
    int games = argc > 1 ? atoi(argv[1]) : 200;
    rng = argc > 2 ? uint32_t(atoi(argv[2])) : 12345u;
    bool verbose = argc > 3 && !strcmp(argv[3], "-v");
    printf("cards %d playable %d\n", g_card_count, g_playable_count);

    static Game g;
    AiController ai0, ai1;
    Printer pr;
    pr.verbose = verbose;
    int wins[3] = {};
    long turns = 0;
    int16_t d0[MAX_DECK], d1[MAX_DECK];
    for(int i = 0; i < games; ++i)
    {
        int n0, n1;
        if(i % 4 == 0)
        {
            n0 = deck_list(DECK_PLAYER_STARTER, d0, MAX_DECK);
            n1 = deck_list(DECK_RIVAL_1, d1, MAX_DECK);
        }
        else
        {
            int a = rnd() % 5, b = rnd() % 5, c = rnd() % 5, e = rnd() % 5;
            n0 = build_random_deck(d0, a, b);
            n1 = build_random_deck(d1, c, e);
        }
        g.setup(d0, n0, d1, n1, rnd(), i & 1);
        g.ctl[0] = &ai0;
        g.ctl[1] = &ai1;
        g.obs = &pr;
        g.max_turns = 120;
        g.run();
        wins[g.winner + 1]++;
        turns += g.turn;
        if(verbose) printf("game %d winner %d turns %d\n", i, g.winner, g.turn);
    }
    printf("games %d  P0 wins %d  P1 wins %d  draws %d  avg turns %.1f\n", games, wins[1], wins[2], wins[0],
           double(turns) / games);
    return 0;
}
