// Duel Days '98 - visual-novel style dialogue box with portraits.
#ifndef DD_DIALOGUE_H
#define DD_DIALOGUE_H

#include "bn_optional.h"
#include "bn_sprite_ptr.h"
#include "bn_sprite_animate_actions.h"
#include "dd_bg_layer.h"

namespace dd
{

enum Portrait : int8_t { P_NONE = -1, P_HATTORI, P_TETSU, P_RIN };
enum Expr : uint8_t { E_NEUTRAL, E_HAPPY, E_FIRED };

class Dialogue
{
public:
    // Layers are owned by the caller (they share the scene's palette).
    Dialogue(BgLayer& frame, BgLayer& text);

    void say(const char* name, Portrait portrait, Expr expr, const char* text, bool right = false);
    void narrate(const char* text);
    int choose(const char* const* options, int count, int initial = 0);
    bool ask_yes_no(const char* yes = "Yes", const char* no = "No");
    void close();

private:
    BgLayer& frame_;
    BgLayer& text_;
    bn::optional<bn::sprite_ptr> top_;
    bn::optional<bn::sprite_ptr> bottom_;
    bn::optional<bn::sprite_ptr> arrow_;
    Portrait shown_ = P_NONE;

    void show_portrait(Portrait p, Expr e, bool right);
    void draw_box(const char* name);
    void type_page(char lines[][28], int first, int count);
    void wait_advance();
};

// Waits `frames` frames (calls bn::core::update()).
void wait_frames(int frames);

}

#endif
