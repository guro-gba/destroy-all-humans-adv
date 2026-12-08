// Duel Days '98 - heuristic AI controller.
#ifndef DD_AI_H
#define DD_AI_H

#include "dd_game.h"

namespace dd
{

class AiController : public Controller
{
public:
    int skill = 2;   // 0 = careless, 2 = normal

    int choose(Game& g, const Decision& d, int* out) override;

    // Exposed so the UI can offer "suggested" targets to the player.
    static int target_score(const Game& g, int me, int ability, int slot, int16_t tgt);

private:
    int choose_priority(Game& g, const Decision& d);
    int choose_target(Game& g, const Decision& d);
    int choose_card(Game& g, const Decision& d);
    int choose_mode(Game& g, const Decision& d);
    int choose_color(Game& g, const Decision& d);
    void choose_attackers(Game& g, const Decision& d, int* out);
    void choose_blockers(Game& g, const Decision& d, int* out);
    bool mulligan(Game& g, const Decision& d);
    int score_option(Game& g, int me, const Option& op);
    int score_spell_ability(Game& g, int me, int src, int ability);
    int last_turn_ = -1;
    int activations_[MAX_OBJ];
};

}

#endif
