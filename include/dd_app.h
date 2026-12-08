// Duel Days '98 - global game state shared between scenes.
#ifndef DD_APP_H
#define DD_APP_H

#include <stdint.h>

namespace dd
{

enum class SceneId : uint8_t { TITLE, INTRO, OVERWORLD, BATTLE, BINDER };

enum Flag : uint16_t
{
    FLAG_INTRO_DONE = 1, FLAG_MET_HATTORI = 2, FLAG_MET_TETSU = 4, FLAG_BEAT_TETSU = 8,
    FLAG_MET_RIN = 16, FLAG_LOST_TO_TETSU = 32
};

enum Opponent : uint8_t { OPP_NONE, OPP_TETSU, OPP_RIN };

struct SaveData
{
    uint32_t magic;
    uint8_t map;
    uint8_t x;
    uint8_t y;
    uint8_t facing;
    uint16_t flags;
    uint16_t wins;
    uint16_t losses;
    uint16_t pad;
};

struct AppState
{
    SaveData save;
    SceneId next = SceneId::TITLE;
    Opponent pending_battle = OPP_NONE;
    Opponent last_opponent = OPP_NONE;
    int8_t last_result = -2;   // -2 none, 0 player won, 1 player lost, -1 draw
    uint8_t binder_mode = 0;   // 0 all cards, 1 your deck
    uint32_t seed = 1;         // mixed with frame counts for shuffles
};

extern AppState app;

bool has_flag(uint16_t f);
void set_flag(uint16_t f);
void save_game();
bool load_game();
void new_game();

// Scenes (each runs its own loop and returns when the scene changes)
void run_title();
void run_intro();
void run_overworld();
void run_battle();
void run_binder();

}

#endif
