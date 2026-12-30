#pragma once
#include "game.hpp"
#include "network.hpp"
#include "themes.hpp"
#include <SDL2/SDL.h>
#include <cairo/cairo.h>
#include <random>
#include <string>
#include <vector>

struct OptionsView {
    bool open = false;
    int cursor = 0;
    int theme_idx = 0;
    bool show_ghost = true;
    bool sfx_enabled = true;
    int bgm_mode = 0; // 0=Chiptune, 1=Piano, 2=Off
    bool shake_enabled = true;
    bool rumble_enabled = true;
    bool swap_rotate = false;
    bool up_hard_drop = false;
    bool fullscreen = false;
    bool wide_screen = true;
    int start_level = 1;
    int cpu_difficulty = 1; // 0=Easy, 1=Medium, 2=Hard
};

struct LanView {
    bool menu_open = false;
    int cursor = 0;
    bool editing_ip = false;
    std::string join_ip = "127.0.0.1";
    NetStatus status = NetStatus::Offline;
    std::string status_msg;
    bool vs_cpu = false;
    std::string opponent_label = "OPPONENT (LAN)";
    OpponentState opponent{};
};

class Renderer {
public:
    Renderer(SDL_Renderer* sdl_renderer, int width, int height);
    ~Renderer();

    void resize(int width, int height);
    void render(const Game& game, const OptionsView& opts, const LanView& lan,
                int main_cursor, bool cpu_menu_open, int cpu_menu_cursor,
                bool solo_menu_open, int solo_menu_cursor,
                bool about_open, int about_cursor,
                bool stats_open, int stats_cursor,
                bool achievements_open, int ach_cursor, int ach_reset_stage,
                const std::string& update_tag, int pad_type,
                bool local_2p, const Game* game2, double time_sec);

    // Hit-test menu rows in drawable pixel coordinates.
    // Returns true if (mx, my) is inside the active menu card; out_row is -1 if not on a row.
    // out_side is -1 (left half) or +1 (right half).
    bool hit_test_menu(double mx, double my, int& out_row, int& out_side) const;

private:
    struct RectD {
        double x = 0, y = 0, w = 0, h = 0;
        bool contains(double px, double py) const {
            return px >= x && px <= x + w && py >= y && py <= y + h;
        }
    };
    RectD active_card_{};
    std::vector<RectD> menu_rows_;

    struct BgPiece {
        double x_frac = 0.5;
        double y_frac = 0.0;
        double speed = 0.08;
        int type = 0;
        int rot = 0;
        double scale = 0.7;
        double alpha = 0.25;
    };
    std::vector<BgPiece> bg_pieces_;
    std::mt19937 bg_rng_{std::random_device{}()};
    double prev_time_sec_ = -1.0;
    void update_and_draw_bg_pieces(double lcd_x, double lcd_y, double lcd_w, double lcd_h,
                                   double cell, const Theme& t, double time_sec);
    SDL_Renderer* sdl_renderer_ = nullptr;
    SDL_Texture* texture_ = nullptr;
    cairo_surface_t* surface_ = nullptr;
    cairo_t* cr_ = nullptr;
    int width_ = 0;
    int height_ = 0;

    void recreate_buffers(int width, int height);

    void set_color(const Color& c, double alpha_mul = 1.0);
    void rounded_rect(double x, double y, double w, double h, double r);
    void draw_text(const char* text, double x, double y, double size_px,
                   const Color& c, bool bold = false, int align = 0, double alpha_mul = 1.0);
    void draw_block(double x, double y, double cell, int color_idx, const Theme& t,
                    float flash = 0.0f, double alpha = 1.0);
    void draw_ghost_block(double x, double y, double cell, const Theme& t);
    void draw_mini_piece(PieceType type, double cx, double cy, double cell,
                         const Theme& t, double alpha = 1.0);
    void draw_app_logo(double cx, double cy, double size);
    void draw_achievement_icon(int id, double cx, double cy, double size,
                               bool unlocked, const Theme& t);
};
