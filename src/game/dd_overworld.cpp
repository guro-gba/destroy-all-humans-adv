// Overworld: grid movement, camera, NPCs, warps, scripts and the START menu.
#include "bn_core.h"
#include "bn_keypad.h"
#include "bn_camera_ptr.h"
#include "bn_sprite_ptr.h"
#include "bn_regular_bg_ptr.h"
#include "bn_unique_ptr.h"
#include "bn_vector.h"
#include "bn_optional.h"
#include "bn_regular_bg_items_town_map.h"
#include "bn_regular_bg_items_shop_map.h"
#include "bn_sprite_items_walk_player.h"
#include "bn_sprite_items_walk_tetsu.h"
#include "bn_sprite_items_walk_rin.h"
#include "bn_sprite_items_walk_hattori.h"
#include "bn_sprite_items_walk_kid.h"
#include "bn_sprite_items_walk_neighbor.h"
#include "bn_bg_palette_items_dialog_palette.h"
#include "dd_app.h"
#include "dd_bg_layer.h"
#include "dd_dialogue.h"
#include "dd_world_data.h"
#include "dd_ui_tiles.h"
#include "dd_game.h"
#include "bn_log.h"

namespace dd
{

void run_script(world::ScriptId id, Dialogue& dlg, int npc_index);

namespace
{
    using namespace world;

    enum Facing : uint8_t { F_DOWN, F_UP, F_LEFT, F_RIGHT };
    constexpr int DX[4] = { 0, 0, -1, 1 };
    constexpr int DY[4] = { 1, -1, 0, 0 };
    constexpr int WALK_SEQ[4] = { 0, 1, 0, 2 };

    const bn::sprite_item& sheet_item(int sheet)
    {
        switch(sheet)
        {
        case SHEET_TETSU: return bn::sprite_items::walk_tetsu;
        case SHEET_RIN: return bn::sprite_items::walk_rin;
        case SHEET_HATTORI: return bn::sprite_items::walk_hattori;
        case SHEET_KID: return bn::sprite_items::walk_kid;
        case SHEET_NEIGHBOR: return bn::sprite_items::walk_neighbor;
        default: return bn::sprite_items::walk_player;
        }
    }

    struct Walker
    {
        bn::sprite_ptr spr;
        const bn::sprite_item* item;
        int tx, ty;
        int facing;
        int def_index;   // index in world::npcs, -1 for the player

        void show(int frame)
        {
            int base = facing == F_RIGHT ? 6 : facing * 3;
            spr.set_tiles(item->tiles_item(), base + WALK_SEQ[frame & 3]);
            spr.set_horizontal_flip(facing == F_RIGHT);
        }
        void place(int px, int py)
        {
            spr.set_position(px + 8, py);
            spr.set_z_order(-py);
        }
    };

    bool dir_held(int dir)
    {
        switch(dir)
        {
        case F_DOWN: return bn::keypad::down_held();
        case F_UP: return bn::keypad::up_held();
        case F_LEFT: return bn::keypad::left_held();
        default: return bn::keypad::right_held();
        }
    }

    struct MapInfo
    {
        int w, h;
        const uint8_t* solid;
    };

    MapInfo map_info(int map)
    {
        if(map == MAP_SHOP) return { shop_w, shop_h, shop_solid };
        return { town_w, town_h, town_solid };
    }

    class Overworld
    {
    public:
        Overworld() :
            camera_(bn::camera_ptr::create(0, 0)),
            frame_(bn::make_unique<BgLayer>(bn::bg_palette_items::dialog_palette, 1)),
            text_(bn::make_unique<BgLayer>(bn::bg_palette_items::dialog_palette, 0)),
            dlg_(*frame_, *text_)
        {
            load_map(app.save.map, app.save.x, app.save.y, app.save.facing);
        }

        void run();

    private:
        bn::camera_ptr camera_;
        bn::unique_ptr<BgLayer> frame_;
        bn::unique_ptr<BgLayer> text_;
        Dialogue dlg_;
        bn::optional<bn::regular_bg_ptr> bg_;
        bn::optional<Walker> player_;
        bn::vector<Walker, 8> npcs_;
        MapInfo info_ {};
        int map_ = 0;

        void load_map(int map, int x, int y, int facing);
        bool blocked(int x, int y) const;
        int npc_at(int x, int y) const;
        int object_at(int x, int y) const;
        void update_camera(int px, int py);
        void step(int dir, bool run);
        void interact();
        bool check_warp();
        void start_menu();
        void sync_save();
    };

    void Overworld::load_map(int map, int x, int y, int facing)
    {
        map_ = map;
        info_ = map_info(map);
        npcs_.clear();
        player_.reset();
        bg_.reset();
        const bn::regular_bg_item& item = map == MAP_SHOP ? bn::regular_bg_items::shop_map : bn::regular_bg_items::town_map;
        bg_ = item.create_bg(info_.w * 8, info_.h * 8);
        bg_->set_camera(camera_);
        bg_->set_priority(3);
        for(int i = 0; i < npc_count; ++i)
        {
            const NpcDef& n = npcs[i];
            if(n.map != map) continue;
            const bn::sprite_item& it = sheet_item(n.sheet);
            Walker w { it.create_sprite(0, 0), &it, n.x, n.y, n.facing, i };
            w.spr.set_camera(camera_);
            w.spr.set_bg_priority(2);
            w.show(0);
            w.place(n.x * 16, n.y * 16);
            npcs_.push_back(bn::move(w));
        }
        const bn::sprite_item& pit = bn::sprite_items::walk_player;
        player_ = Walker { pit.create_sprite(0, 0), &pit, x, y, facing, -1 };
        player_->spr.set_camera(camera_);
        player_->spr.set_bg_priority(2);
        player_->show(0);
        player_->place(x * 16, y * 16);
        update_camera(x * 16, y * 16);
        sync_save();
    }

    void Overworld::sync_save()
    {
        app.save.map = uint8_t(map_);
        app.save.x = uint8_t(player_->tx);
        app.save.y = uint8_t(player_->ty);
        app.save.facing = uint8_t(player_->facing);
    }

    bool Overworld::blocked(int x, int y) const
    {
        if(x < 0 || y < 0 || x >= info_.w || y >= info_.h) return true;
        if(info_.solid[y * info_.w + x]) return true;
        return npc_at(x, y) >= 0;
    }

    int Overworld::npc_at(int x, int y) const
    {
        for(int i = 0; i < npcs_.size(); ++i)
            if(npcs_[i].tx == x && npcs_[i].ty == y) return i;
        return -1;
    }

    int Overworld::object_at(int x, int y) const
    {
        for(int i = 0; i < object_count; ++i)
            if(objects[i].map == map_ && objects[i].x == x && objects[i].y == y) return i;
        return -1;
    }

    void Overworld::update_camera(int px, int py)
    {
        int cx = px + 8;
        int cy = py + 8;
        int mw = info_.w * 16;
        int mh = info_.h * 16;
        if(mw <= 240) cx = mw / 2;
        else cx = bn::max(120, bn::min(mw - 120, cx));
        if(mh <= 160) cy = mh / 2;
        else cy = bn::max(80, bn::min(mh - 80, cy));
        camera_.set_position(cx, cy);
    }

    void Overworld::step(int dir, bool run)
    {
        Walker& p = *player_;
        if(p.facing != dir)
        {
            p.facing = dir;
            p.show(0);
            // a short turn delay lets the player turn in place with a tap
            for(int i = 0; i < 4; ++i)
            {
                bn::core::update();
                if(!dir_held(dir)) return;
            }
        }
        int nx = p.tx + DX[dir];
        int ny = p.ty + DY[dir];
        if(blocked(nx, ny))
        {
            p.show(0);
            bn::core::update();
            return;
        }
        int speed = run ? 4 : 2;
        int frames = 16 / speed;
        for(int f = 1; f <= frames; ++f)
        {
            int px = p.tx * 16 + DX[dir] * f * speed;
            int py = p.ty * 16 + DY[dir] * f * speed;
            p.place(px, py);
            p.show(f <= frames / 2 ? ((p.tx + p.ty) % 2 ? 1 : 3) : 0);
            update_camera(px, py);
            bn::core::update();
        }
        p.tx = nx;
        p.ty = ny;
        p.show(0);
        sync_save();
        check_warp();
    }

    bool Overworld::check_warp()
    {
        for(int i = 0; i < warp_count; ++i)
        {
            const WarpDef& w = warps[i];
            if(w.map == map_ && w.x == player_->tx && w.y == player_->ty)
            {
                for(int k = 0; k < 6; ++k) bn::core::update();
                load_map(w.to_map, w.to_x, w.to_y, w.facing);
                return true;
            }
        }
        return false;
    }

    void Overworld::interact()
    {
        Walker& p = *player_;
        int fx = p.tx + DX[p.facing];
        int fy = p.ty + DY[p.facing];
        int n = npc_at(fx, fy);
        if(n < 0)
        {
            // counters: talk across a solid tile (shopkeeper behind the counter)
            int fx2 = fx + DX[p.facing], fy2 = fy + DY[p.facing];
            if(fx2 >= 0 && fy2 >= 0 && fx2 < info_.w && fy2 < info_.h && info_.solid[fy * info_.w + fx]
               && object_at(fx, fy) < 0)
                n = npc_at(fx2, fy2);
        }
        if(n >= 0)
        {
            Walker& w = npcs_[n];
            int old = w.facing;
            w.facing = p.facing == F_DOWN ? F_UP : p.facing == F_UP ? F_DOWN : p.facing == F_LEFT ? F_RIGHT : F_LEFT;
            w.show(0);
            bn::core::update();
            run_script(ScriptId(npcs[w.def_index].script), dlg_, w.def_index);
            dlg_.close();
            w.facing = old;
            w.show(0);
            return;
        }
        int o = object_at(fx, fy);
        if(o >= 0)
        {
            run_script(ScriptId(objects[o].script), dlg_, -1);
            dlg_.close();
        }
    }

    void Overworld::start_menu()
    {
        const char* opts[5] = { "My Deck", "Card Binder", "Record", "Save", "Close" };
        int c = dlg_.choose(opts, 5);
        if(c == 0 || c == 1)
        {
            if(c == 0 && !has_flag(FLAG_MET_HATTORI))
            {
                dlg_.narrate("You don't have a deck yet. Maybe the card shop can help.");
                dlg_.close();
                return;
            }
            app.binder_mode = c == 0 ? 1 : 0;
            app.next = SceneId::BINDER;
        }
        else if(c == 2)
        {
            char buf[64] = "Wins: ";
            str_cat_int(buf, app.save.wins, 64);
            str_cat(buf, "   Losses: ", 64);
            str_cat_int(buf, app.save.losses, 64);
            dlg_.narrate(buf);
            dlg_.close();
        }
        else if(c == 3)
        {
            sync_save();
            save_game();
            dlg_.narrate("Game saved.");
            dlg_.close();
        }
    }

    void Overworld::run()
    {
        // post-battle scene
        if(app.last_result != -2 && app.last_opponent != OPP_NONE)
        {
            run_script(SCRIPT_TETSU, dlg_, -2);
            dlg_.close();
            app.last_result = -2;
            app.last_opponent = OPP_NONE;
        }
        while(app.next == SceneId::OVERWORLD)
        {
            if(app.pending_battle != OPP_NONE)
            {
                app.next = SceneId::BATTLE;
                break;
            }
            app.seed = app.seed * 1664525u + 1013904223u + uint32_t(player_->tx);
            bool run = bn::keypad::b_held();
            if(bn::keypad::a_pressed())
            {
                interact();
                bn::core::update();
                continue;
            }
            if(bn::keypad::start_pressed())
            {
                start_menu();
                bn::core::update();
                continue;
            }
            if(bn::keypad::down_held()) step(F_DOWN, run);
            else if(bn::keypad::up_held()) step(F_UP, run);
            else if(bn::keypad::left_held()) step(F_LEFT, run);
            else if(bn::keypad::right_held()) step(F_RIGHT, run);
            else bn::core::update();
        }
        sync_save();
    }
}

void run_overworld()
{
    auto ow = bn::make_unique<Overworld>();
    ow->run();
}

}
