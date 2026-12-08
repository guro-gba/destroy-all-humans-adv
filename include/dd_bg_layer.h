// Duel Days '98 - dynamic tile layer used for text, windows and cards.
#ifndef DD_BG_LAYER_H
#define DD_BG_LAYER_H

#include "bn_regular_bg_ptr.h"
#include "bn_regular_bg_map_ptr.h"
#include "bn_regular_bg_map_item.h"
#include "bn_regular_bg_map_cell.h"
#include "bn_bg_palette_item.h"
#include "bn_optional.h"

namespace dd
{

class BgLayer
{
public:
    static constexpr int COLS = 32;
    static constexpr int ROWS = 32;

    BgLayer(const bn::bg_palette_item& palette, int priority, int z_order = 0);

    void clear(int tile = 0, int pal = 0);
    void set(int x, int y, int tile, int pal, bool hflip = false, bool vflip = false);
    int text(int x, int y, const char* s, int pal, int max_chars = 64);
    void fill(int x, int y, int w, int h, int tile, int pal);
    void window(int x, int y, int w, int h);
    void commit();
    void set_visible(bool v) { bg_->set_visible(v); }
    bn::regular_bg_ptr& bg() { return *bg_; }

private:
    alignas(int) bn::regular_bg_map_cell cells_[COLS * ROWS];
    bn::regular_bg_map_item map_item_;
    bn::optional<bn::regular_bg_ptr> bg_;
    bn::optional<bn::regular_bg_map_ptr> map_;
    bool dirty_ = true;
};

// Word-wrap `src` to lines of at most `width` chars. Writes up to max_lines
// lines into dst (each line NUL-terminated, stride `width + 1`). Returns count.
int wrap_text(const char* src, int width, char* dst, int max_lines);

}

#endif
