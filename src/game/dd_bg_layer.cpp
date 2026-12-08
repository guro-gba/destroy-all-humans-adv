#include "dd_bg_layer.h"

#include "bn_bg_tiles.h"
#include "bn_memory.h"
#include "bn_regular_bg_item.h"
#include "bn_regular_bg_map_ptr.h"
#include "bn_regular_bg_map_cell_info.h"
#include "bn_regular_bg_tiles_items_ui_tiles.h"
#include "dd_ui_tiles.h"

namespace dd
{

BgLayer::BgLayer(const bn::bg_palette_item& palette, int priority, int z_order) :
    map_item_(cells_[0], bn::size(COLS, ROWS))
{
    bn::memory::clear(cells_);
    bn::bg_tiles::set_allow_offset(false);
    bn::regular_bg_item item(bn::regular_bg_tiles_items::ui_tiles, palette, map_item_);
    bg_ = item.create_bg(8, 48);
    map_ = bg_->map();
    map_->reload_cells_ref();   // a new layer can reuse a freed map at the same address
    bn::bg_tiles::set_allow_offset(true);
    bg_->set_priority(priority);
    bg_->set_z_order(z_order);
}

void BgLayer::clear(int tile, int pal)
{
    fill(0, 0, COLS, ROWS, tile, pal);
}

void BgLayer::set(int x, int y, int tile, int pal, bool hflip, bool vflip)
{
    if(x < 0 || y < 0 || x >= COLS || y >= ROWS) return;
    bn::regular_bg_map_cell& cell = cells_[map_item_.cell_index(x, y)];
    bn::regular_bg_map_cell_info info(cell);
    info.set_tile_index(tile);
    info.set_palette_id(pal);
    info.set_horizontal_flip(hflip);
    info.set_vertical_flip(vflip);
    cell = info.cell();
    dirty_ = true;
}

int BgLayer::text(int x, int y, const char* s, int pal, int max_chars)
{
    int n = 0;
    for(; s && *s && n < max_chars; ++s, ++n)
    {
        unsigned char c = static_cast<unsigned char>(*s);
        int tile = (c > 32 && c < 127) ? c - 32 : 0;
        set(x + n, y, tile, pal);
    }
    return n;
}

void BgLayer::fill(int x, int y, int w, int h, int tile, int pal)
{
    for(int yy = y; yy < y + h; ++yy)
        for(int xx = x; xx < x + w; ++xx) set(xx, yy, tile, pal);
}

void BgLayer::window(int x, int y, int w, int h)
{
    using namespace ui;
    for(int yy = 0; yy < h; ++yy)
    {
        for(int xx = 0; xx < w; ++xx)
        {
            int t = T_WIN_C;
            bool top = yy == 0, bot = yy == h - 1, left = xx == 0, right = xx == w - 1;
            if(top && left) t = T_WIN_TL;
            else if(top && right) t = T_WIN_TR;
            else if(bot && left) t = T_WIN_BL;
            else if(bot && right) t = T_WIN_BR;
            else if(top) t = T_WIN_T;
            else if(bot) t = T_WIN_B;
            else if(left) t = T_WIN_L;
            else if(right) t = T_WIN_R;
            set(x + xx, y + yy, t, 0);
        }
    }
}

void BgLayer::commit()
{
    if(dirty_)
    {
        map_->reload_cells_ref();
        dirty_ = false;
    }
}

int wrap_text(const char* src, int width, char* dst, int max_lines)
{
    int lines = 0;
    const char* p = src;
    while(*p && lines < max_lines)
    {
        char* line = dst + lines * (width + 1);
        int len = 0;
        int last_space = -1;
        const char* line_start = p;
        while(*p && *p != '\n' && len < width)
        {
            if(*p == ' ') last_space = len;
            line[len++] = *p++;
        }
        if(*p && *p != '\n' && *p != ' ' && last_space > 0)
        {
            // back up to last space
            p = line_start + last_space + 1;
            len = last_space;
        }
        else if(*p == ' ' || *p == '\n')
        {
            ++p;
        }
        line[len] = 0;
        ++lines;
    }
    return lines;
}

}
