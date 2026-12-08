#include "dd_app.h"

#include "bn_sram.h"

namespace dd
{

AppState app;

namespace
{
    constexpr uint32_t SAVE_MAGIC = 0x44443938;   // "DD98"
}

bool has_flag(uint16_t f) { return (app.save.flags & f) != 0; }
void set_flag(uint16_t f) { app.save.flags |= f; }

void new_game()
{
    app.save = SaveData();
    app.save.magic = SAVE_MAGIC;
    app.save.map = 0;
    app.save.x = 6;
    app.save.y = 5;
    app.save.facing = 0;
}

void save_game()
{
    app.save.magic = SAVE_MAGIC;
    bn::sram::write(app.save);
}

bool load_game()
{
    SaveData s;
    bn::sram::read(s);
    if(s.magic != SAVE_MAGIC) return false;
    app.save = s;
    return true;
}

}
