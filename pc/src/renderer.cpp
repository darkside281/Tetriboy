#include "renderer.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <pango/pangocairo.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

Renderer::Renderer(SDL_Renderer* sdl_renderer, int width, int height)
    : sdl_renderer_(sdl_renderer) {
    recreate_buffers(width, height);
}

Renderer::~Renderer() {
    if (cr_) cairo_destroy(cr_);
    if (surface_) cairo_surface_destroy(surface_);
    if (texture_) SDL_DestroyTexture(texture_);
}

void Renderer::resize(int width, int height) {
    if (width <= 0 || height <= 0) return;
    if (width == width_ && height == height_) return;
    recreate_buffers(width, height);
}

void Renderer::recreate_buffers(int width, int height) {
    if (cr_) cairo_destroy(cr_);
    if (surface_) cairo_surface_destroy(surface_);
    if (texture_) SDL_DestroyTexture(texture_);

    width_ = width;
    height_ = height;

    surface_ = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width_, height_);
    cr_ = cairo_create(surface_);
    texture_ = SDL_CreateTexture(
        sdl_renderer_,
        SDL_PIXELFORMAT_ARGB8888,
        SDL_TEXTUREACCESS_STREAMING,
        width_,
        height_
    );
}

void Renderer::set_color(const Color& c, double alpha_mul) {
    cairo_set_source_rgba(cr_, c.r, c.g, c.b, c.a * alpha_mul);
}

void Renderer::rounded_rect(double x, double y, double w, double h, double r) {
    r = std::min(r, std::min(w, h) * 0.5);
    cairo_new_sub_path(cr_);
    cairo_arc(cr_, x + w - r, y + r, r, -M_PI / 2.0, 0.0);
    cairo_arc(cr_, x + w - r, y + h - r, r, 0.0, M_PI / 2.0);
    cairo_arc(cr_, x + r, y + h - r, r, M_PI / 2.0, M_PI);
    cairo_arc(cr_, x + r, y + r, r, M_PI, 3.0 * M_PI / 2.0);
    cairo_close_path(cr_);
}

void Renderer::draw_text(const char* text, double x, double y, double size_px,
                         const Color& c, bool bold, int align, double alpha_mul) {
    PangoLayout* layout = pango_cairo_create_layout(cr_);
    pango_layout_set_text(layout, text, -1);

    PangoFontDescription* desc = pango_font_description_new();
    pango_font_description_set_family(desc, "DejaVu Sans Mono, Ubuntu Mono, Liberation Mono, monospace");
    pango_font_description_set_absolute_size(desc, size_px * PANGO_SCALE);
    pango_font_description_set_weight(desc, bold ? PANGO_WEIGHT_BOLD : PANGO_WEIGHT_NORMAL);
    pango_layout_set_font_description(layout, desc);

    int tw = 0, th = 0;
    pango_layout_get_pixel_size(layout, &tw, &th);

    double draw_x = x;
    if (align == 1) draw_x -= tw * 0.5;       // center
    else if (align == 2) draw_x -= tw;        // right

    cairo_save(cr_);
    set_color(c, alpha_mul);
    cairo_move_to(cr_, draw_x, y);
    pango_cairo_show_layout(cr_, layout);
    cairo_restore(cr_);

    pango_font_description_free(desc);
    g_object_unref(layout);
}

void Renderer::draw_block(double x, double y, double cell, int color_idx, const Theme& t,
                          float flash, double alpha) {
    if (color_idx < 0 || color_idx > 7) return;
    double pad = std::max(1.0, cell * 0.055);
    double bx = x + pad;
    double by = y + pad;
    double bs = cell - pad * 2.0;
    double r = std::max(2.0, bs * 0.16);

    auto lerp = [](double a, double b, double f) { return a + (b - a) * f; };
    Color fill = (color_idx == 7) ? Color{0.34, 0.36, 0.42, 1.0} : t.piece_fill[color_idx];
    Color hi   = (color_idx == 7) ? Color{0.56, 0.58, 0.65, 1.0} : t.piece_hi[color_idx];
    Color lo   = (color_idx == 7) ? Color{0.16, 0.17, 0.22, 1.0} : t.piece_lo[color_idx];
    if (flash > 0.0f) {
        fill = {lerp(fill.r, 1.0, flash * 0.75), lerp(fill.g, 1.0, flash * 0.75), lerp(fill.b, 1.0, flash * 0.75), fill.a};
        hi = {lerp(hi.r, 1.0, flash * 0.8), lerp(hi.g, 1.0, flash * 0.8), lerp(hi.b, 1.0, flash * 0.8), hi.a};
    }

    // Main body
    rounded_rect(bx, by, bs, bs, r);
    set_color(fill, alpha);
    cairo_fill(cr_);

    // Top-left bevel highlight
    double bw = std::max(1.5, bs * 0.12);
    cairo_save(cr_);
    rounded_rect(bx, by, bs, bs, r);
    cairo_clip(cr_);

    set_color(hi, alpha * 0.85);
    cairo_move_to(cr_, bx, by);
    cairo_line_to(cr_, bx + bs, by);
    cairo_line_to(cr_, bx + bs - bw, by + bw);
    cairo_line_to(cr_, bx + bw, by + bw);
    cairo_line_to(cr_, bx + bw, by + bs - bw);
    cairo_line_to(cr_, bx, by + bs);
    cairo_close_path(cr_);
    cairo_fill(cr_);

    // Bottom-right bevel shadow
    set_color(lo, alpha * 0.90);
    cairo_move_to(cr_, bx + bs, by + bs);
    cairo_line_to(cr_, bx, by + bs);
    cairo_line_to(cr_, bx + bw, by + bs - bw);
    cairo_line_to(cr_, bx + bs - bw, by + bs - bw);
    cairo_line_to(cr_, bx + bs - bw, by + bw);
    cairo_line_to(cr_, bx + bs, by);
    cairo_close_path(cr_);
    cairo_fill(cr_);

    // Retro handheld inner recessed square motif
    double inset = bs * 0.28;
    double inner_s = bs - inset * 2.0;
    if (inner_s > 2.0) {
        rounded_rect(bx + inset, by + inset, inner_s, inner_s, r * 0.45);
        set_color(hi, alpha * 0.25);
        cairo_fill_preserve(cr_);
        set_color(lo, alpha * 0.45);
        cairo_set_line_width(cr_, std::max(1.0, bs * 0.05));
        cairo_stroke(cr_);
    }

    cairo_restore(cr_);
}

void Renderer::draw_ghost_block(double x, double y, double cell, const Theme& t) {
    double pad = std::max(1.5, cell * 0.08);
    double bx = x + pad;
    double by = y + pad;
    double bs = cell - pad * 2.0;
    double r = std::max(2.0, bs * 0.16);

    rounded_rect(bx, by, bs, bs, r);
    set_color(t.ghost_fill);
    cairo_fill_preserve(cr_);
    set_color(t.ghost_stroke);
    cairo_set_line_width(cr_, std::max(1.2, cell * 0.06));
    cairo_stroke(cr_);
}

void Renderer::draw_mini_piece(PieceType type, double cx, double cy, double cell,
                               const Theme& t, double alpha) {
    if (type == PieceType::None) return;
    auto cells = Game::piece_cells(type, 0);
    int min_x = 4, max_x = -1, min_y = 4, max_y = -1;
    for (auto [dx, dy] : cells) {
        min_x = std::min(min_x, dx);
        max_x = std::max(max_x, dx);
        min_y = std::min(min_y, dy);
        max_y = std::max(max_y, dy);
    }
    double pw = (max_x - min_x + 1) * cell;
    double ph = (max_y - min_y + 1) * cell;
    double ox = cx - pw * 0.5 - min_x * cell;
    double oy = cy - ph * 0.5 - min_y * cell;

    int cidx = static_cast<int>(type);
    for (auto [dx, dy] : cells) {
        draw_block(ox + dx * cell, oy + dy * cell, cell, cidx, t, 0.0f, alpha);
    }
}

void Renderer::update_and_draw_bg_pieces(double lcd_x, double lcd_y, double lcd_w, double lcd_h,
                                         double cell, const Theme& t, double time_sec) {
    auto randomize_piece = [&](BgPiece& bp, bool initial) {
        std::uniform_real_distribution<double> x_dist(0.03, 0.91);
        std::uniform_real_distribution<double> spd_dist(0.06, 0.13);
        std::uniform_real_distribution<double> scl_dist(0.58, 0.78);
        std::uniform_real_distribution<double> alp_dist(0.22, 0.36);
        std::uniform_int_distribution<int> type_dist(0, 6);
        std::uniform_int_distribution<int> rot_dist(0, 3);
        std::uniform_real_distribution<double> y_init(-0.18, 1.05);

        bp.x_frac = x_dist(bg_rng_);
        bp.y_frac = initial ? y_init(bg_rng_) : -0.20;
        bp.speed = spd_dist(bg_rng_);
        bp.type = type_dist(bg_rng_);
        bp.rot = rot_dist(bg_rng_);
        bp.scale = scl_dist(bg_rng_);
        bp.alpha = alp_dist(bg_rng_);
    };

    if (bg_pieces_.empty()) {
        bg_pieces_.resize(18);
        for (auto& bp : bg_pieces_) {
            randomize_piece(bp, true);
        }
    }

    double dt = (prev_time_sec_ >= 0.0) ? std::min(0.05, std::max(0.0, time_sec - prev_time_sec_)) : 0.0;
    prev_time_sec_ = time_sec;

    for (auto& bp : bg_pieces_) {
        bp.y_frac += bp.speed * dt;
        if (bp.y_frac > 1.12) {
            randomize_piece(bp, false);
        }
        double px = lcd_x + bp.x_frac * lcd_w;
        double py = lcd_y + bp.y_frac * lcd_h;
        double bcell = cell * bp.scale;
        auto cells = Game::piece_cells(static_cast<PieceType>(bp.type), bp.rot);
        for (auto [dx, dy] : cells) {
            draw_block(px + dx * bcell, py + dy * bcell, bcell, bp.type, t, 0.0f, bp.alpha);
        }
    }
}

void Renderer::render(const Game& game, const OptionsView& opts, const LanView& lan,
                      int main_cursor, bool cpu_menu_open, int cpu_menu_cursor,
                      bool solo_menu_open, int solo_menu_cursor,
                      bool about_open, int about_cursor,
                      bool stats_open, int stats_cursor,
                      bool achievements_open, int ach_cursor, int ach_reset_stage,
                      const std::string& update_tag, int pad_type,
                      bool local_2p, const Game* game2, double time_sec) {
    const Theme& t = THEMES[opts.theme_idx % THEMES.size()];

    // 1. Outer window background
    set_color(t.shell_bg);
    cairo_paint(cr_);

    // Compute responsive handheld-screen geometry
    double margin = std::min(width_, height_) * (opts.wide_screen ? 0.006 : 0.040);
    double avail_w = width_ - margin * 2.0;
    double avail_h = height_ - margin * 2.0;

    // Aspect ratio: Wide Fill (up to 1.85:1 for 16:9 handhelds like ROG Ally X) or Classic (1.32:1)
    double max_aspect = opts.wide_screen ? 1.85 : 1.32;
    double bezel_w = std::min(avail_w, avail_h * max_aspect);
    double bezel_h = std::min(avail_h, bezel_w / max_aspect);
    if (opts.wide_screen) {
        bezel_w = avail_w;
        bezel_h = avail_h;
    }
    double bezel_x = (width_ - bezel_w) * 0.5;
    double bezel_y = (height_ - bezel_h) * 0.5;

    // Subtle drop shadow under bezel
    rounded_rect(bezel_x + 4, bezel_y + 8, bezel_w, bezel_h, bezel_h * 0.045);
    cairo_set_source_rgba(cr_, 0.0, 0.0, 0.0, 0.45);
    cairo_fill(cr_);

    // Handheld Bezel
    rounded_rect(bezel_x, bezel_y, bezel_w, bezel_h, bezel_h * 0.045);
    set_color(t.shell_bezel);
    cairo_fill_preserve(cr_);
    set_color(t.shell_border);
    cairo_set_line_width(cr_, 2.0);
    cairo_stroke(cr_);

    // Top bezel header bar (retro dual-line motif + Power LED)
    double header_h = bezel_h * (opts.wide_screen ? 0.044 : 0.085);
    double led_x = bezel_x + bezel_w * 0.030;
    double led_y = bezel_y + header_h * 0.52;
    double led_pulse = 0.78 + 0.22 * std::sin(time_sec * 3.0);

    // LED glow
    cairo_arc(cr_, led_x, led_y, header_h * 0.22, 0, 2 * M_PI);
    set_color(t.shell_accent, 0.25 * led_pulse);
    cairo_fill(cr_);
    cairo_arc(cr_, led_x, led_y, header_h * 0.11, 0, 2 * M_PI);
    set_color(t.shell_accent, 0.95 * led_pulse);
    cairo_fill(cr_);

    draw_text("BATTERY", led_x + header_h * 0.26, led_y - header_h * 0.14,
              header_h * 0.24, Color{0.65, 0.68, 0.74, 0.85}, true, 0);

    // Decorative accent lines across top bezel
    double line_x1 = led_x + bezel_w * 0.14;
    double line_x2 = bezel_x + bezel_w * 0.95;
    double line_y1 = led_y - header_h * 0.09;
    double line_y2 = led_y + header_h * 0.09;
    set_color(t.shell_accent, 0.75);
    cairo_set_line_width(cr_, 2.0);
    cairo_move_to(cr_, line_x1, line_y1);
    cairo_line_to(cr_, line_x1 + (line_x2 - line_x1) * 0.42, line_y1);
    cairo_stroke(cr_);
    set_color(t.shell_border, 0.85);
    cairo_move_to(cr_, line_x1, line_y2);
    cairo_line_to(cr_, line_x1 + (line_x2 - line_x1) * 0.42, line_y2);
    cairo_stroke(cr_);

    draw_text("TETRIBOY NEO  •  DOT MATRIX STEREO", line_x2, led_y - header_h * 0.16,
              header_h * 0.25, Color{0.72, 0.75, 0.80, 0.90}, true, 2);

    // Inner LCD Screen area
    double lcd_pad_x = bezel_w * (opts.wide_screen ? 0.010 : 0.042);
    double lcd_pad_b = bezel_h * (opts.wide_screen ? 0.012 : 0.050);
    double lcd_x = bezel_x + lcd_pad_x;
    double lcd_y = bezel_y + header_h;
    double lcd_w = bezel_w - lcd_pad_x * 2.0;
    double lcd_h = bezel_h - header_h - lcd_pad_b;

    rounded_rect(lcd_x, lcd_y, lcd_w, lcd_h, lcd_h * 0.025);
    set_color(t.lcd_bg_inner);
    cairo_fill(cr_);

    // Clip everything inside the LCD screen
    cairo_save(cr_);
    rounded_rect(lcd_x, lcd_y, lcd_w, lcd_h, lcd_h * 0.025);
    cairo_clip(cr_);

    // Radial backlight gradient
    cairo_pattern_t* pat = cairo_pattern_create_radial(
        lcd_x + lcd_w * 0.5, lcd_y + lcd_h * 0.45, lcd_w * 0.05,
        lcd_x + lcd_w * 0.5, lcd_y + lcd_h * 0.5, lcd_w * 0.72
    );
    cairo_pattern_add_color_stop_rgba(pat, 0.0, t.lcd_bg.r, t.lcd_bg.g, t.lcd_bg.b, 1.0);
    cairo_pattern_add_color_stop_rgba(pat, 1.0, t.lcd_bg_inner.r, t.lcd_bg_inner.g, t.lcd_bg_inner.b, 1.0);
    cairo_set_source(cr_, pat);
    cairo_paint(cr_);
    cairo_pattern_destroy(pat);

    // Playfield dimensions (10x20 centered inside LCD)
    double cell = std::floor((lcd_h * (opts.wide_screen ? 0.985 : 0.90)) / 20.0);
    double board_w = cell * Game::COLS;
    double board_h = cell * 20.0;
    double board_x = lcd_x + (lcd_w - board_w) * 0.5 + game.shake_offset_x() * cell;
    double board_y = lcd_y + (lcd_h - board_h) * 0.5 + game.shake_offset_y() * cell;

    bool show_game_ui = (game.state() != GameState::Title);

    auto draw_single_board = [&](const Game& g, double bx0, double by0, double c) {
        double bw0 = c * Game::COLS;
        double bh0 = c * 20.0;
        rounded_rect(bx0 - 4, by0 - 4, bw0 + 8, bh0 + 8, 6);
        set_color(t.lcd_glow);
        cairo_fill(cr_);

        rounded_rect(bx0, by0, bw0, bh0, 4);
        set_color(t.lcd_bg_inner, 0.55);
        cairo_fill_preserve(cr_);
        set_color(t.text_primary, 0.45);
        cairo_set_line_width(cr_, 2.0);
        cairo_stroke(cr_);

        set_color(t.lcd_grid);
        cairo_set_line_width(cr_, 1.0);
        for (int col = 1; col < Game::COLS; ++col) {
            double gx = bx0 + col * c;
            cairo_move_to(cr_, gx, by0);
            cairo_line_to(cr_, gx, by0 + bh0);
        }
        for (int row = 1; row < 20; ++row) {
            double gy = by0 + row * c;
            cairo_move_to(cr_, bx0, gy);
            cairo_line_to(cr_, bx0 + bw0, gy);
        }
        cairo_stroke(cr_);

        const auto& b = g.board();
        const auto& clr = g.clearing_rows();
        double cp = g.clear_progress();
        for (int r = Game::VISIBLE_START; r < Game::ROWS; ++r) {
            bool is_cl = std::find(clr.begin(), clr.end(), r) != clr.end();
            double ra = is_cl ? (1.0 - cp * 0.85) : 1.0;
            float rf = is_cl ? static_cast<float>(std::sin(cp * M_PI)) : 0.0f;
            for (int col = 0; col < Game::COLS; ++col) {
                if (b[r][col].type >= 0) {
                    if (g.solo_mode() == SoloMode::Invisible && !is_cl && b[r][col].flash <= 0.01f) continue;
                    draw_block(bx0 + col * c, by0 + (r - Game::VISIBLE_START) * c, c, b[r][col].type, t,
                               std::max(b[r][col].flash, rf), ra);
                }
            }
        }

        if (g.state() == GameState::Playing || g.state() == GameState::Paused) {
            const auto& act = g.active();
            if (act.type != PieceType::None) {
                if (opts.show_ghost) {
                    int gy = g.ghost_y();
                    for (auto [dx, dy] : Game::piece_cells(act.type, act.rot)) {
                        int r = gy + dy;
                        if (r >= Game::VISIBLE_START) {
                            draw_ghost_block(bx0 + (act.x + dx) * c, by0 + (r - Game::VISIBLE_START) * c, c, t);
                        }
                    }
                }
                int cidx = static_cast<int>(act.type);
                for (auto [dx, dy] : Game::piece_cells(act.type, act.rot)) {
                    int r = act.y + dy;
                    if (r >= Game::VISIBLE_START) {
                        draw_block(bx0 + (act.x + dx) * c, by0 + (r - Game::VISIBLE_START) * c, c, cidx, t);
                    }
                }
            }
        }

        if (g.pending_garbage() > 0) {
            int pg = std::min(20, g.pending_garbage());
            double bar_w = std::max(4.0, c * 0.26);
            double bar_h = pg * c;
            double bar_x = bx0 - bar_w - 5.0;
            double bar_y = by0 + bh0 - bar_h;
            double pulse = 0.65 + 0.35 * std::sin(time_sec * 10.0);
            rounded_rect(bar_x, bar_y, bar_w, bar_h, 3.0);
            cairo_set_source_rgba(cr_, 1.0, 0.15, 0.38, 0.90 * pulse);
            cairo_fill(cr_);
        }

        for (const auto& p : g.particles()) {
            double alpha = std::max(0.0, p.life / p.max_life);
            double px = bx0 + p.x * c;
            double py = by0 + (p.y - Game::VISIBLE_START) * c;
            double ps = p.size * c * (0.5 + 0.5 * alpha);
            set_color((p.color_idx >= 0 && p.color_idx < 7) ? t.piece_hi[p.color_idx] : t.text_highlight, alpha);
            rounded_rect(px - ps * 0.5, py - ps * 0.5, ps, ps, ps * 0.25);
            cairo_fill(cr_);
        }

        for (const auto& pop : g.popups()) {
            double alpha = std::min(1.0, (pop.life / pop.max_life) * 1.6);
            draw_text(pop.text.c_str(), bx0 + pop.x * c, by0 + (pop.y - Game::VISIBLE_START) * c,
                      c * (pop.highlight ? 0.60 : 0.46),
                      pop.highlight ? t.text_highlight : t.text_primary, true, 1, alpha);
        }
    };

    if (!show_game_ui) {
        update_and_draw_bg_pieces(lcd_x, lcd_y, lcd_w, lcd_h, cell, t, time_sec);
    } else if (local_2p && game2 != nullptr) {
        double c2 = std::floor(std::min((lcd_h * 0.94) / 20.0, (lcd_w * 0.26) / 10.0));
        double bw2 = c2 * Game::COLS;
        double bh2 = c2 * 20.0;
        double by2 = lcd_y + (lcd_h - bh2) * 0.5;
        double p1_bx = lcd_x + lcd_w * 0.5 - c2 * 1.2 - bw2 + game.shake_offset_x() * c2;
        double p2_bx = lcd_x + lcd_w * 0.5 + c2 * 1.2 + game2->shake_offset_x() * c2;

        draw_single_board(game, p1_bx, by2 + game.shake_offset_y() * c2, c2);
        draw_single_board(*game2, p2_bx, by2 + game2->shake_offset_y() * c2, c2);

        auto draw_2p_side = [&](const Game& g, const char* title, double sx, double sw) {
            rounded_rect(sx, by2, sw, bh2, 6);
            set_color(t.lcd_bg_inner, 0.45);
            cairo_fill_preserve(cr_);
            set_color(t.text_primary, 0.30);
            cairo_set_line_width(cr_, 1.5);
            cairo_stroke(cr_);

            draw_text(title, sx + sw * 0.5, by2 + c2 * 0.4, c2 * 0.52, t.text_highlight, true, 1);
            draw_text("HOLD", sx + sw * 0.5, by2 + c2 * 1.4, c2 * 0.38, t.text_secondary, true, 1);
            draw_mini_piece(g.hold_type(), sx + sw * 0.5, by2 + c2 * 3.0, c2 * 0.65, t, g.can_hold() ? 1.0 : 0.35);
            draw_text("NEXT", sx + sw * 0.5, by2 + c2 * 4.8, c2 * 0.38, t.text_secondary, true, 1);
            auto nx = g.next_pieces();
            draw_mini_piece(nx[0], sx + sw * 0.5, by2 + c2 * 6.5, c2 * 0.68, t, 1.0);
            draw_mini_piece(nx[1], sx + sw * 0.5, by2 + c2 * 8.9, c2 * 0.54, t, 0.80);

            char sb[32], lb[32];
            std::snprintf(sb, sizeof(sb), "%d", g.score());
            std::snprintf(lb, sizeof(lb), "%d", g.lines());
            draw_text("SCORE", sx + sw * 0.5, by2 + c2 * 12.2, c2 * 0.38, t.text_secondary, true, 1);
            draw_text(sb, sx + sw * 0.5, by2 + c2 * 12.9, c2 * 0.62, t.text_primary, true, 1);
            draw_text("LINES", sx + sw * 0.5, by2 + c2 * 15.0, c2 * 0.38, t.text_secondary, true, 1);
            draw_text(lb, sx + sw * 0.5, by2 + c2 * 15.7, c2 * 0.62, t.text_primary, true, 1);
        };

        double side2_w = std::max(c2 * 4.5, (p1_bx - lcd_x) - c2 * 1.0);
        draw_2p_side(game, "PLAYER 1", p1_bx - c2 * 0.5 - side2_w, side2_w);
        draw_2p_side(*game2, "PLAYER 2", p2_bx + bw2 + c2 * 0.5, side2_w);
    } else {
        draw_single_board(game, board_x, board_y, cell);

        // ---------------- LEFT HUD PANEL ----------------
        double hud_gap = cell * 0.50;
        double max_side = (board_x - lcd_x) - hud_gap - lcd_w * 0.016;
        double side_w = opts.wide_screen ? max_side : std::min(max_side, cell * 8.2);
        double left_x = board_x - hud_gap - side_w;
        double panel_pad = cell * 0.45;
        double box_r = 6.0;

        // HOLD box
        double hold_h = cell * 3.8;
        rounded_rect(left_x, board_y, side_w, hold_h, box_r);
        set_color(t.lcd_bg_inner, 0.45);
        cairo_fill_preserve(cr_);
        set_color(t.text_primary, 0.30);
        cairo_set_line_width(cr_, 1.5);
        cairo_stroke(cr_);

        const char* hold_lbl = (pad_type == 2)
            ? "HOLD [△/L1]"
            : ((pad_type == 1) ? "HOLD [Y/LB]" : "HOLD [C]");
        draw_text(hold_lbl, left_x + side_w * 0.5, board_y + cell * 0.28,
                  cell * 0.46, t.text_secondary, true, 1);
        draw_mini_piece(game.hold_type(), left_x + side_w * 0.5, board_y + cell * 2.25,
                        cell * 0.72, t, game.can_hold() ? 1.0 : 0.35);

        // STATS card
        double stats_y = board_y + hold_h + panel_pad;
        double stats_h = board_h - hold_h - panel_pad;
        rounded_rect(left_x, stats_y, side_w, stats_h, box_r);
        set_color(t.lcd_bg_inner, 0.45);
        cairo_fill_preserve(cr_);
        set_color(t.text_primary, 0.30);
        cairo_set_line_width(cr_, 1.5);
        cairo_stroke(cr_);

        auto draw_stat = [&](const char* lbl, int val, double sy) {
            draw_text(lbl, left_x + cell * 0.45, sy, cell * 0.42, t.text_secondary, true, 0);
            char buf[32];
            std::snprintf(buf, sizeof(buf), "%d", val);
            draw_text(buf, left_x + side_w - cell * 0.45, sy + cell * 0.52,
                      cell * 0.70, t.text_primary, true, 2);
        };

        draw_stat("SCORE", game.score(), stats_y + cell * 0.55);
        if (game.solo_mode() == SoloMode::Sprint40 && game.best_sprint_time() > 0.0) {
            int ds = static_cast<int>(game.best_sprint_time() * 10.0);
            char bbuf[32];
            std::snprintf(bbuf, sizeof(bbuf), "%d:%02d.%d", ds / 600, (ds / 10) % 60, ds % 10);
            draw_text("BEST", left_x + cell * 0.45, stats_y + cell * 2.65, cell * 0.42, t.text_secondary, true, 0);
            draw_text(bbuf, left_x + side_w - cell * 0.45, stats_y + cell * 3.17, cell * 0.62, t.text_primary, true, 2);
        } else if (game.solo_mode() == SoloMode::Ultra2m) {
            draw_stat("BEST", game.best_ultra_score(), stats_y + cell * 2.65);
        } else if (game.solo_mode() == SoloMode::Survival && game.best_survival_time() > 0.0) {
            int ds = static_cast<int>(game.best_survival_time() * 10.0);
            char bbuf[32];
            std::snprintf(bbuf, sizeof(bbuf), "%d:%02d.%d", ds / 600, (ds / 10) % 60, ds % 10);
            draw_text("BEST", left_x + cell * 0.45, stats_y + cell * 2.65, cell * 0.42, t.text_secondary, true, 0);
            draw_text(bbuf, left_x + side_w - cell * 0.45, stats_y + cell * 3.17, cell * 0.62, t.text_primary, true, 2);
        } else {
            draw_stat("HIGH", game.high_score(), stats_y + cell * 2.65);
        }
        draw_stat("LEVEL", game.level(), stats_y + cell * 4.75);
        if (game.solo_mode() == SoloMode::Sprint40) {
            draw_stat("LEFT", std::max(0, 40 - game.lines()), stats_y + cell * 6.85);
        } else {
            draw_stat("LINES", game.lines(), stats_y + cell * 6.85);
        }
        if (game.solo_mode() == SoloMode::Sprint40 ||
            game.solo_mode() == SoloMode::Ultra2m ||
            game.solo_mode() == SoloMode::Survival) {
            int tot_ds = static_cast<int>(game.mode_timer() * 10.0);
            int mins = tot_ds / 600;
            int secs = (tot_ds / 10) % 60;
            int ds = tot_ds % 10;
            char tbuf[32];
            std::snprintf(tbuf, sizeof(tbuf), "%d:%02d.%d", mins, secs, ds);
            draw_text("TIME", left_x + cell * 0.45, stats_y + cell * 8.95, cell * 0.40, t.text_secondary, true, 0);
            draw_text(tbuf, left_x + side_w - cell * 0.45, stats_y + cell * 9.45,
                      cell * 0.62, t.text_highlight, true, 2);
        }

        if (game.combo() > 0) {
            char cbuf[32];
            std::snprintf(cbuf, sizeof(cbuf), "COMBO x%d", game.combo());
            draw_text(cbuf, left_x + side_w * 0.5, stats_y + cell * 9.2,
                      cell * 0.46, t.text_highlight, true, 1);
        }
        if (game.back_to_back()) {
            draw_text("B2B ACTIVE", left_x + side_w * 0.5, stats_y + cell * 10.1,
                      cell * 0.42, t.text_highlight, true, 1);
        }

        // Theme badge at bottom of left panel
        draw_text(t.name, left_x + side_w * 0.5, stats_y + stats_h - cell * 1.35,
                  cell * 0.42, t.text_primary, true, 1);
        draw_text(t.subtitle, left_x + side_w * 0.5, stats_y + stats_h - cell * 0.78,
                  cell * 0.32, t.text_secondary, false, 1);

    // ---------------- RIGHT HUD PANEL ----------------
        double right_x = board_x + board_w + hud_gap;
        double right_w = side_w;

        // NEXT queue box
        double next_h = cell * 9.4;
        rounded_rect(right_x, board_y, right_w, next_h, box_r);
        set_color(t.lcd_bg_inner, 0.45);
        cairo_fill_preserve(cr_);
        set_color(t.text_primary, 0.30);
        cairo_set_line_width(cr_, 1.5);
        cairo_stroke(cr_);

        draw_text("NEXT", right_x + right_w * 0.5, board_y + cell * 0.28,
                  cell * 0.46, t.text_secondary, true, 1);

        auto nexts = game.next_pieces();
        draw_mini_piece(nexts[0], right_x + right_w * 0.5, board_y + cell * 2.35, cell * 0.76, t, 1.0);
        draw_mini_piece(nexts[1], right_x + right_w * 0.5, board_y + cell * 5.15, cell * 0.62, t, 0.85);
        draw_mini_piece(nexts[2], right_x + right_w * 0.5, board_y + cell * 7.65, cell * 0.58, t, 0.70);

        // CONTROLS & TOGGLES (or OPPONENT LIVE BOARD when connected in LAN / VS CPU mode)
        double ctrl_y = board_y + next_h + panel_pad;
        double ctrl_h = board_h - next_h - panel_pad;
        rounded_rect(right_x, ctrl_y, right_w, ctrl_h, box_r);
        set_color(t.lcd_bg_inner, 0.45);
        cairo_fill_preserve(cr_);
        set_color(t.text_primary, 0.30);
        cairo_set_line_width(cr_, 1.5);
        cairo_stroke(cr_);

        if (lan.status == NetStatus::Connected || lan.vs_cpu) {
            draw_text(lan.opponent_label.c_str(), right_x + right_w * 0.5, ctrl_y + cell * 0.25,
                      cell * 0.38, t.text_highlight, true, 1);

            double mcell = std::floor(std::min((right_w * 0.72) / 10.0, (ctrl_h * 0.62) / 20.0));
            double mw = mcell * 10.0;
            double mh = mcell * 20.0;
            double mx = right_x + (right_w - mw) * 0.5;
            double my = ctrl_y + cell * 0.95;

            rounded_rect(mx - 2, my - 2, mw + 4, mh + 4, 3);
            set_color(t.lcd_bg, 0.35);
            cairo_fill_preserve(cr_);
            set_color(t.text_primary, 0.35);
            cairo_set_line_width(cr_, 1.0);
            cairo_stroke(cr_);

            if (lan.opponent.valid) {
                for (int r = 0; r < 20; ++r) {
                    for (int c = 0; c < 10; ++c) {
                        int cidx = lan.opponent.cells[r * 10 + c];
                        if (cidx >= 0) {
                            Color mc = (cidx == 7) ? Color{0.40, 0.42, 0.48, 1.0} : t.piece_fill[cidx];
                            set_color(mc, 0.95);
                            cairo_rectangle(cr_, mx + c * mcell + 0.5, my + r * mcell + 0.5,
                                            std::max(1.0, mcell - 1.0), std::max(1.0, mcell - 1.0));
                            cairo_fill(cr_);
                        }
                    }
                }
            }
            if (lan.opponent.game_over) {
                draw_text("TOPPED OUT!", right_x + right_w * 0.5, my + mh * 0.45,
                          cell * 0.42, t.text_highlight, true, 1);
            }

            char opp_buf[64];
            std::snprintf(opp_buf, sizeof(opp_buf), "SCR:%d  L:%d", lan.opponent.score, lan.opponent.lines);
            draw_text(opp_buf, right_x + right_w * 0.5, ctrl_y + ctrl_h - cell * 0.80,
                      cell * 0.32, t.text_primary, true, 1);
        } else {
            const char* mode_names[] = {
                "MARATHON", "40-LINE SPRINT", "ULTRA (2 MIN)",
                "GARBAGE SURVIVAL", "INVISIBLE", "ZEN / CHILL"
            };
            int midx = std::clamp(static_cast<int>(game.solo_mode()), 0, 5);
            draw_text("MODE", right_x + cell * 0.45, ctrl_y + cell * 0.50,
                      cell * 0.38, t.text_secondary, true, 0);
            draw_text(mode_names[midx], right_x + right_w * 0.5, ctrl_y + cell * 1.10,
                      cell * 0.42, t.text_highlight, true, 1);

            char pps_buf[32], lpm_buf[32];
            std::snprintf(pps_buf, sizeof(pps_buf), "%.2f", game.pps());
            std::snprintf(lpm_buf, sizeof(lpm_buf), "%.1f", game.lpm());
            draw_text("PACE (PPS)", right_x + cell * 0.45, ctrl_y + cell * 2.40,
                      cell * 0.38, t.text_secondary, true, 0);
            draw_text(pps_buf, right_x + right_w - cell * 0.45, ctrl_y + cell * 2.95,
                      cell * 0.62, t.text_primary, true, 2);

            draw_text("LINES / MIN", right_x + cell * 0.45, ctrl_y + cell * 4.25,
                      cell * 0.38, t.text_secondary, true, 0);
            draw_text(lpm_buf, right_x + right_w - cell * 0.45, ctrl_y + cell * 4.80,
                      cell * 0.62, t.text_primary, true, 2);

            // Audio & ghost status pills
            const char* bgm_shorts[] = {"CHI1", "CHI2", "CHI3", "MIX", "PIA", "OFF"};
            const char* bgm_short = bgm_shorts[std::clamp(opts.bgm_mode, 0, 5)];
            char audio_buf[64];
            std::snprintf(audio_buf, sizeof(audio_buf), "SFX %s  •  BGM %s",
                          opts.sfx_enabled ? "ON" : "OFF", bgm_short);
            draw_text(audio_buf, right_x + right_w * 0.5, ctrl_y + ctrl_h - cell * 1.25,
                      cell * 0.32, t.text_secondary, true, 1);
            char ghost_buf[32];
            std::snprintf(ghost_buf, sizeof(ghost_buf), "GHOST %s", opts.show_ghost ? "ON" : "OFF");
            draw_text(ghost_buf, right_x + right_w * 0.5, ctrl_y + ctrl_h - cell * 0.70,
                      cell * 0.32, t.text_secondary, true, 1);
        }
    }

    // ---------------- OVERLAYS ----------------
    menu_rows_.clear();
    active_card_ = RectD{};
    auto draw_overlay_card = [&](double card_h) {
        if (show_game_ui) {
            rounded_rect(board_x, board_y, board_w, board_h, 4);
            set_color(t.lcd_bg_inner, 0.80);
            cairo_fill(cr_);
        }

        double cw = board_w * 0.88;
        double cx = board_x + (board_w - cw) * 0.5;
        double cy = board_y + (board_h - card_h) * 0.5;
        active_card_ = {cx, cy, cw, card_h};
        rounded_rect(cx, cy, cw, card_h, 8);
        set_color(t.lcd_bg, 0.96);
        cairo_fill_preserve(cr_);
        set_color(t.text_primary, 0.80);
        cairo_set_line_width(cr_, 2.0);
        cairo_stroke(cr_);
        return std::make_pair(cx + cw * 0.5, cy);
    };

    if (lan.menu_open) {
        auto [mid_x, top_y] = draw_overlay_card(cell * 13.0);
        double cw = board_w * 0.88;
        double left_edge = mid_x - cw * 0.5 + cell * 0.50;
        double right_edge = mid_x + cw * 0.5 - cell * 0.50;

        draw_text("LAN CO-OP / VS", mid_x, top_y + cell * 0.70, cell * 0.85, t.text_primary, true, 1);
        draw_text("BIG CLEARS SEND LINES!", mid_x, top_y + cell * 1.75, cell * 0.34, t.text_secondary, true, 1);

        std::string ip_disp = lan.join_ip + (lan.editing_ip ? "_" : "");
        std::array<std::pair<std::string, std::string>, 5> rows = {{
            {"HOST GAME (PORT 7890)", ""},
            {"JOIN IP:", ip_disp},
            {"CONNECT TO HOST", ""},
            {"DISCONNECT / SOLO", ""},
            {"BACK", ""}
        }};

        double ry = top_y + cell * 2.85;
        double row_h = cell * 1.32;
        for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
            RectD row_rect{left_edge - cell * 0.25, ry - cell * 0.16,
                           cw - cell * 0.50, row_h * 0.86};
            menu_rows_.push_back(row_rect);
            bool sel = (lan.cursor == i);
            if (sel) {
                rounded_rect(row_rect.x, row_rect.y, row_rect.w, row_rect.h, 5);
                set_color(t.text_primary, 0.14);
                cairo_fill_preserve(cr_);
                set_color(t.text_primary, 0.55);
                cairo_set_line_width(cr_, 1.2);
                cairo_stroke(cr_);
            }
            if (rows[i].second.empty()) {
                std::string lbl = sel ? ("▶ " + rows[i].first + " ◀") : rows[i].first;
                draw_text(lbl.c_str(), mid_x, ry + cell * 0.10, cell * 0.42,
                          sel ? t.text_highlight : t.text_primary, true, 1);
            } else {
                std::string lbl = (sel ? "▶ " : "  ") + rows[i].first;
                draw_text(lbl.c_str(), left_edge, ry + cell * 0.10, cell * 0.38,
                          sel ? t.text_primary : t.text_secondary, sel, 0);
                draw_text(rows[i].second.c_str(), right_edge, ry + cell * 0.10, cell * 0.40,
                          lan.editing_ip ? t.text_highlight : t.text_primary, true, 2);
            }
            ry += row_h;
        }

        if (!lan.status_msg.empty()) {
            draw_text(lan.status_msg.c_str(), mid_x, top_y + cell * 10.1,
                      cell * 0.36, t.text_highlight, true, 1);
        }
        const char* lan_nav = (pad_type != 0)
            ? ((pad_type == 2) ? "D-PAD SELECT   [✕] ACTION" : "D-PAD SELECT   [A] ACTION")
            : "↑/↓ SELECT   ENTER ACTION";
        const char* lan_close = (pad_type != 0)
            ? ((pad_type == 2) ? "[○] TO CLOSE" : "[B] TO CLOSE")
            : "ESC OR [L] TO CLOSE";
        draw_text(lan_nav, mid_x, top_y + cell * 11.4,
                  cell * 0.33, t.text_secondary, true, 1);
        draw_text(lan_close, mid_x, top_y + cell * 12.0,
                  cell * 0.31, t.text_secondary, false, 1);
    } else if (opts.open) {
        auto [mid_x, top_y] = draw_overlay_card(cell * 17.6);
        double cw = board_w * 0.88;
        double left_edge = mid_x - cw * 0.5 + cell * 0.55;
        double right_edge = mid_x + cw * 0.5 - cell * 0.55;

        draw_text("OPTIONS", mid_x, top_y + cell * 0.55, cell * 0.85, t.text_primary, true, 1);

        struct Row {
            const char* label;
            std::string val;
        };
        char lvl_buf[16];
        std::snprintf(lvl_buf, sizeof(lvl_buf), "%d", opts.start_level);
        const char* bgm_names[] = {"CHIPTUNE 1", "CHIPTUNE 2", "CHIPTUNE 3", "CHIPTUNE MIX", "PIANO", "OFF"};
        const char* bgm_str = bgm_names[std::clamp(opts.bgm_mode, 0, 5)];
        std::array<Row, 12> rows = {{
            {"THEME",       t.name},
            {"GHOST PIECE", opts.show_ghost ? "ON" : "OFF"},
            {"SOUND (SFX)", opts.sfx_enabled ? "ON" : "OFF"},
            {"MUSIC (BGM)", bgm_str},
            {"START LEVEL", lvl_buf},
            {"SCREEN SHAKE",opts.shake_enabled ? "ON" : "OFF"},
            {"RUMBLE",      opts.rumble_enabled ? "ON" : "OFF"},
            {"SWAP ROTATE", opts.swap_rotate ? "ON" : "OFF"},
            {"UP BUTTON",   opts.up_hard_drop ? "HARD DROP" : "ROTATE CW"},
            {"FULLSCREEN",  opts.fullscreen ? "ON" : "OFF"},
            {"SCREEN FIT",  opts.wide_screen ? "WIDE FILL" : "CLASSIC"},
            {"BACK",        ""}
        }};

        double ry = top_y + cell * 1.95;
        double row_h = cell * 1.12;
        for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
            RectD row_rect{left_edge - cell * 0.25, ry - cell * 0.12,
                           cw - cell * 0.60, row_h * 0.86};
            menu_rows_.push_back(row_rect);
            bool sel = (opts.cursor == i);
            if (sel) {
                rounded_rect(row_rect.x, row_rect.y, row_rect.w, row_rect.h, 5);
                set_color(t.text_primary, 0.14);
                cairo_fill_preserve(cr_);
                set_color(t.text_primary, 0.55);
                cairo_set_line_width(cr_, 1.2);
                cairo_stroke(cr_);
            }

            if (i == 11) {
                std::string back_lbl = sel ? "▶ DONE / BACK ◀" : "DONE / BACK";
                draw_text(back_lbl.c_str(), mid_x, ry + cell * 0.06, cell * 0.44,
                          sel ? t.text_highlight : t.text_secondary, true, 1);
            } else {
                std::string lbl = (sel ? "▶ " : "  ") + std::string(rows[i].label);
                draw_text(lbl.c_str(), left_edge, ry + cell * 0.08, cell * 0.37,
                          sel ? t.text_primary : t.text_secondary, sel, 0);

                std::string val_str = sel ? ("< " + rows[i].val + " >") : rows[i].val;
                draw_text(val_str.c_str(), right_edge, ry + cell * 0.08, cell * 0.37,
                          sel ? t.text_highlight : t.text_primary, true, 2);
            }
            ry += row_h;
        }

        const char* opt_nav = (pad_type != 0)
            ? "D-PAD SELECT   ←/→ CHANGE"
            : "↑/↓ SELECT   ←/→ CHANGE";
        const char* opt_close = (pad_type != 0)
            ? ((pad_type == 2) ? "[○] TO CLOSE" : "[B] TO CLOSE")
            : "ESC OR [O] TO CLOSE";
        draw_text(opt_nav, mid_x, top_y + cell * 15.85,
                  cell * 0.32, t.text_secondary, true, 1);
        draw_text(opt_close, mid_x, top_y + cell * 16.45,
                  cell * 0.30, t.text_secondary, false, 1);
    } else if (solo_menu_open) {
        auto [mid_x, top_y] = draw_overlay_card(cell * 13.8);
        double cw = board_w * 0.88;
        draw_text("SOLO MODES", mid_x, top_y + cell * 0.65, cell * 0.95, t.text_primary, true, 1);

        const char* items[] = {
            "MARATHON",
            "40-LINE SPRINT",
            "ULTRA (2 MIN)",
            "GARBAGE SURVIVAL",
            "INVISIBLE",
            "ZEN / CHILL",
            "BACK"
        };
        double by = top_y + cell * 2.25;
        double bh = cell * 1.48;
        double bw = cw - cell * 1.00;
        double bx = mid_x - bw * 0.5;
        for (int i = 0; i < 7; ++i) {
            RectD r{bx, by, bw, bh * 0.84};
            menu_rows_.push_back(r);
            bool sel = (solo_menu_cursor == i);
            rounded_rect(r.x, r.y, r.w, r.h, 6);
            set_color(t.text_primary, sel ? 0.20 : 0.07);
            cairo_fill_preserve(cr_);
            set_color(sel ? t.text_highlight : t.text_primary, sel ? 0.85 : 0.35);
            cairo_set_line_width(cr_, sel ? 1.8 : 1.0);
            cairo_stroke(cr_);

            std::string lbl = sel ? ("▶ " + std::string(items[i]) + " ◀") : items[i];
            draw_text(lbl.c_str(), mid_x, by + cell * 0.20, cell * 0.40,
                      sel ? t.text_highlight : t.text_primary, true, 1);
            by += bh;
        }
    } else if (cpu_menu_open) {
        auto [mid_x, top_y] = draw_overlay_card(cell * 9.8);
        double cw = board_w * 0.88;
        draw_text("VS CPU", mid_x, top_y + cell * 0.70, cell * 1.05, t.text_primary, true, 1);
        draw_text("SELECT DIFFICULTY", mid_x, top_y + cell * 2.00, cell * 0.36, t.text_secondary, true, 1);

        const char* items[] = {"EASY", "MEDIUM", "HARD", "BACK"};
        double by = top_y + cell * 3.10;
        double bh = cell * 1.38;
        double bw = cw - cell * 1.10;
        double bx = mid_x - bw * 0.5;
        for (int i = 0; i < 4; ++i) {
            RectD r{bx, by, bw, bh * 0.84};
            menu_rows_.push_back(r);
            bool sel = (cpu_menu_cursor == i);
            rounded_rect(r.x, r.y, r.w, r.h, 6);
            set_color(t.text_primary, sel ? 0.20 : 0.07);
            cairo_fill_preserve(cr_);
            set_color(sel ? t.text_highlight : t.text_primary, sel ? 0.85 : 0.35);
            cairo_set_line_width(cr_, sel ? 1.8 : 1.0);
            cairo_stroke(cr_);

            std::string lbl = sel ? ("▶ " + std::string(items[i]) + " ◀") : items[i];
            draw_text(lbl.c_str(), mid_x, by + cell * 0.20, cell * 0.44,
                      sel ? t.text_highlight : t.text_primary, true, 1);
            by += bh;
        }
    } else if (achievements_open) {
        auto [mid_x, top_y] = draw_overlay_card(cell * 16.4);
        double cw = board_w * 0.88;
        double left_edge = mid_x - cw * 0.5 + cell * 0.35;
        double right_edge = mid_x + cw * 0.5 - cell * 0.35;

        int unlocked_cnt = game.unlocked_achievement_count();
        draw_text("ACHIEVEMENTS", mid_x, top_y + cell * 0.50, cell * 0.82, t.text_primary, true, 1);

        char prog_buf[48];
        std::snprintf(prog_buf, sizeof(prog_buf), "UNLOCKED: %d / 10  (%d%%)", unlocked_cnt, unlocked_cnt * 10);
        draw_text(prog_buf, mid_x, top_y + cell * 1.45, cell * 0.32, t.text_highlight, true, 1);

        // Progress bar
        double pb_w = cw - cell * 0.90;
        double pb_x = mid_x - pb_w * 0.5;
        double pb_y = top_y + cell * 1.95;
        rounded_rect(pb_x, pb_y, pb_w, cell * 0.26, 3);
        set_color(t.text_primary, 0.14);
        cairo_fill(cr_);
        if (unlocked_cnt > 0) {
            rounded_rect(pb_x, pb_y, pb_w * (unlocked_cnt / 10.0), cell * 0.26, 3);
            set_color(t.text_highlight, 0.88);
            cairo_fill(cr_);
        }

        struct AchMeta { const char* title; const char* desc; };
        static constexpr AchMeta ACHS[10] = {
            {"FIRST CLEAR",    "Clear your first line"},
            {"FOUR-LINE PRO",  "Score a 4-line Tetris"},
            {"T-SPIN WIZARD",  "Clear lines with a T-Spin"},
            {"COMBO CHAIN",    "Reach a 4x combo or higher"},
            {"B2B STREAK",     "Back-to-Back Tetris or T-Spin"},
            {"10K CLUB",       "Score 10,000+ in one game"},
            {"LINE CENTURION", "Clear 100 lifetime lines"},
            {"SPRINT FINISHER","Finish 40-Line Sprint"},
            {"SURVIVOR",       "Last 60s in Survival mode"},
            {"ARENA VICTOR",   "Win a 2P, CPU or LAN match"}
        };

        double ry = top_y + cell * 2.35;
        double row_h = cell * 1.06;
        uint32_t mask = game.achievements_mask();
        for (int i = 0; i < 10; ++i) {
            bool unl = (mask & (1u << i)) != 0;
            rounded_rect(left_edge, ry, cw - cell * 0.70, row_h * 0.88, 5);
            set_color(t.text_primary, unl ? 0.14 : 0.04);
            cairo_fill_preserve(cr_);
            set_color(unl ? t.text_highlight : t.text_primary, unl ? 0.55 : 0.18);
            cairo_set_line_width(cr_, 1.0);
            cairo_stroke(cr_);

            draw_achievement_icon(i, left_edge + cell * 0.52, ry + row_h * 0.44, cell * 0.70, unl, t);
            draw_text(ACHS[i].title, left_edge + cell * 1.08, ry + cell * 0.10, cell * 0.30,
                      unl ? t.text_highlight : t.text_secondary, true, 0);
            draw_text(ACHS[i].desc, left_edge + cell * 1.08, ry + cell * 0.46, cell * 0.25,
                      t.text_secondary, false, 0, unl ? 0.95 : 0.55);
            draw_text(unl ? "✓" : "LOCK", right_edge - cell * 0.15, ry + cell * 0.26, cell * 0.27,
                      unl ? t.text_highlight : t.text_secondary, true, 2, unl ? 1.0 : 0.45);
            ry += row_h;
        }

        const char* reset_lbl = "RESET ACHIEVEMENTS";
        if (ach_reset_stage == 1) reset_lbl = "ARE YOU SURE? (1/3)";
        else if (ach_reset_stage == 2) reset_lbl = "REALLY RESET ALL? (2/3)";
        else if (ach_reset_stage >= 3) reset_lbl = "FINAL WARNING! CLICK TO WIPE";

        const char* aitems[] = {reset_lbl, "BACK TO STATS"};
        double bw = cw - cell * 1.10;
        double bx = mid_x - bw * 0.5;
        double by = top_y + cell * 13.15;
        double bh = cell * 1.16;
        for (int i = 0; i < 2; ++i) {
            RectD r{bx, by, bw, bh * 0.84};
            menu_rows_.push_back(r);
            bool sel = (ach_cursor == i);
            bool warn = (i == 0 && ach_reset_stage > 0);
            rounded_rect(r.x, r.y, r.w, r.h, 6);
            set_color(warn ? t.text_highlight : t.text_primary, sel ? 0.22 : (warn ? 0.12 : 0.07));
            cairo_fill_preserve(cr_);
            set_color((sel || warn) ? t.text_highlight : t.text_primary, (sel || warn) ? 0.88 : 0.35);
            cairo_set_line_width(cr_, sel ? 1.8 : 1.0);
            cairo_stroke(cr_);
            std::string lbl = sel ? ("▶ " + std::string(aitems[i]) + " ◀") : aitems[i];
            draw_text(lbl.c_str(), mid_x, by + cell * 0.16, cell * 0.34,
                      (sel || warn) ? t.text_highlight : t.text_primary, true, 1);
            by += bh;
        }
    } else if (stats_open) {
        auto [mid_x, top_y] = draw_overlay_card(cell * 16.0);
        double cw = board_w * 0.88;
        double left_edge = mid_x - cw * 0.5 + cell * 0.55;
        double right_edge = mid_x + cw * 0.5 - cell * 0.55;

        draw_text("RECORDS & STATS", mid_x, top_y + cell * 0.55, cell * 0.80, t.text_primary, true, 1);

        auto fmt_time = [](double sec) -> std::string {
            if (sec <= 0.0) return "--";
            int mins = static_cast<int>(sec) / 60;
            double rem = sec - mins * 60;
            char buf[32];
            std::snprintf(buf, sizeof(buf), "%d:%05.2f", mins, rem);
            return std::string(buf);
        };

        struct StatRow { const char* label; std::string val; bool hi; };
        std::array<StatRow, 10> srows = {{
            {"MARATHON HIGH",   std::to_string(game.high_score()), true},
            {"40-LINE SPRINT",  fmt_time(game.best_sprint_time()), true},
            {"ULTRA (2 MIN)",   std::to_string(game.best_ultra_score()), true},
            {"SURVIVAL BEST",   fmt_time(game.best_survival_time()), true},
            {"GAMES PLAYED",    std::to_string(game.games_played()), false},
            {"TOTAL LINES",     std::to_string(game.total_lines()), false},
            {"TETRISES (4L)",   std::to_string(game.total_tetrises()), false},
            {"T-SPINS",         std::to_string(game.total_tspins()), false},
            {"MAX COMBO",       "x" + std::to_string(game.max_combo()), false},
            {"MATCH WINS",      std::to_string(game.total_wins()), false}
        }};

        double ry = top_y + cell * 1.80;
        double row_h = cell * 0.98;
        for (int i = 0; i < static_cast<int>(srows.size()); ++i) {
            draw_text(srows[i].label, left_edge, ry, cell * 0.34, t.text_secondary, false, 0);
            draw_text(srows[i].val.c_str(), right_edge, ry, cell * 0.37,
                      srows[i].hi ? t.text_highlight : t.text_primary, true, 2);
            ry += row_h;
        }

        char ach_btn[40];
        std::snprintf(ach_btn, sizeof(ach_btn), "ACHIEVEMENTS (%d/10)", game.unlocked_achievement_count());
        const char* sitems[] = {ach_btn, "BACK"};
        double bw = cw - cell * 1.10;
        double bx = mid_x - bw * 0.5;
        double by = top_y + cell * 12.10;
        double bh = cell * 1.24;
        for (int i = 0; i < 2; ++i) {
            RectD r{bx, by, bw, bh * 0.84};
            menu_rows_.push_back(r);
            bool sel = (stats_cursor == i);
            rounded_rect(r.x, r.y, r.w, r.h, 6);
            set_color(t.text_primary, sel ? 0.20 : 0.07);
            cairo_fill_preserve(cr_);
            set_color(sel ? t.text_highlight : t.text_primary, sel ? 0.85 : 0.35);
            cairo_set_line_width(cr_, sel ? 1.8 : 1.0);
            cairo_stroke(cr_);
            std::string lbl = sel ? ("▶ " + std::string(sitems[i]) + " ◀") : sitems[i];
            draw_text(lbl.c_str(), mid_x, by + cell * 0.18, cell * 0.38,
                      sel ? t.text_highlight : t.text_primary, true, 1);
            by += bh;
        }
    } else if (about_open) {
        auto [mid_x, top_y] = draw_overlay_card(cell * 15.2);
        double cw = board_w * 0.88;

        draw_app_logo(mid_x, top_y + cell * 2.30, cell * 3.20);
        draw_text("TETRIBOY NEO", mid_x, top_y + cell * 4.25, cell * 0.88, t.text_primary, true, 1);
        draw_text("VERSION 1.0.2  •  MODERN RETRO", mid_x, top_y + cell * 5.30, cell * 0.34, t.text_highlight, true, 1);

        if (!update_tag.empty()) {
            std::string upd = "UPDATE AVAILABLE: " + update_tag;
            draw_text(upd.c_str(), mid_x, top_y + cell * 5.90, cell * 0.32, t.text_highlight, true, 1);
        }

        draw_text("FALLING-BLOCK PUZZLE WITH", mid_x, top_y + cell * 6.55, cell * 0.32, t.text_secondary, false, 1);
        draw_text("LAN CROSSPLAY, VS CPU & 2P LOCAL", mid_x, top_y + cell * 7.10, cell * 0.32, t.text_secondary, false, 1);
        draw_text("LINUX  •  WINDOWS  •  ANDROID", mid_x, top_y + cell * 7.65, cell * 0.32, t.text_secondary, true, 1);

        draw_text("UPDATES & SOURCE CODE:", mid_x, top_y + cell * 8.55, cell * 0.31, t.text_secondary, false, 1);
        draw_text("github.com/darkside281/Tetriboy", mid_x, top_y + cell * 9.10, cell * 0.36, t.text_highlight, true, 1);

        const char* items[] = {"OPEN GITHUB PAGE", "BACK"};
        double by = top_y + cell * 10.25;
        double bh = cell * 1.32;
        double bw = cw - cell * 1.10;
        double bx = mid_x - bw * 0.5;
        for (int i = 0; i < 2; ++i) {
            RectD r{bx, by, bw, bh * 0.84};
            menu_rows_.push_back(r);
            bool sel = (about_cursor == i);
            rounded_rect(r.x, r.y, r.w, r.h, 6);
            set_color(t.text_primary, sel ? 0.20 : 0.07);
            cairo_fill_preserve(cr_);
            set_color(sel ? t.text_highlight : t.text_primary, sel ? 0.85 : 0.35);
            cairo_set_line_width(cr_, sel ? 1.8 : 1.0);
            cairo_stroke(cr_);

            std::string lbl = sel ? ("▶ " + std::string(items[i]) + " ◀") : items[i];
            draw_text(lbl.c_str(), mid_x, by + cell * 0.20, cell * 0.42,
                      sel ? t.text_highlight : t.text_primary, true, 1);
            by += bh;
        }

        const char* ab_close = (pad_type != 0)
            ? ((pad_type == 2) ? "[○] TO CLOSE" : "[B] TO CLOSE")
            : "ESC TO CLOSE";
        draw_text(ab_close, mid_x, top_y + cell * 13.75, cell * 0.30, t.text_secondary, false, 1);
    } else if (game.state() == GameState::Title) {
        auto [mid_x, top_y] = draw_overlay_card(cell * 15.6);
        double cw = board_w * 0.88;
        draw_text("TETRIBOY", mid_x, top_y + cell * 0.52, cell * 1.10, t.text_primary, true, 1);
        draw_text("MODERN RETRO EDITION  •  v1.0.2", mid_x, top_y + cell * 1.82, cell * 0.33, t.text_secondary, true, 1);

        const char* items[] = {"START SOLO", "2P LOCAL", "VS CPU", "LAN CO-OP / VS", "STATS", "OPTIONS", "ABOUT", "QUIT GAME"};
        double by = top_y + cell * 2.65;
        double bh = cell * 1.08;
        double bw = cw - cell * 1.10;
        double bx = mid_x - bw * 0.5;
        for (int i = 0; i < 8; ++i) {
            RectD r{bx, by, bw, bh * 0.84};
            menu_rows_.push_back(r);
            bool sel = (main_cursor == i);
            rounded_rect(r.x, r.y, r.w, r.h, 6);
            set_color(t.text_primary, sel ? 0.20 : 0.07);
            cairo_fill_preserve(cr_);
            set_color(sel ? t.text_highlight : t.text_primary, sel ? 0.85 : 0.35);
            cairo_set_line_width(cr_, sel ? 1.8 : 1.0);
            cairo_stroke(cr_);

            std::string lbl = sel ? ("▶ " + std::string(items[i]) + " ◀") : items[i];
            draw_text(lbl.c_str(), mid_x, by + cell * 0.12, cell * 0.38,
                      sel ? t.text_highlight : t.text_primary, true, 1);
            by += bh;
        }

        std::string theme_hint = std::string("[T] THEME: ") + t.name;
        draw_text(theme_hint.c_str(), mid_x, top_y + cell * 11.75, cell * 0.32, t.text_secondary, true, 1);
        const char* start_prompt = (pad_type == 2)
            ? "PRESS [✕] OR ENTER"
            : ((pad_type == 1) ? "PRESS [A] OR ENTER" : "CLICK OR PRESS ENTER");
        draw_text(start_prompt, mid_x, top_y + cell * 12.35, cell * 0.29, t.text_secondary, false, 1);
        if (!update_tag.empty()) {
            std::string upd = "NEW UPDATE: " + update_tag + " (SEE ABOUT)";
            draw_text(upd.c_str(), mid_x, top_y + cell * 13.05, cell * 0.29, t.text_highlight, true, 1);
        }
    } else if (game.state() == GameState::Paused) {
        auto [mid_x, top_y] = draw_overlay_card(cell * 10.4);
        double cw = board_w * 0.88;
        draw_text("PAUSED", mid_x, top_y + cell * 0.70, cell * 1.05, t.text_primary, true, 1);

        const char* items_kb[] = {"RESUME [P]", "OPTIONS [O]", "RESTART [R]", "MAIN MENU", "QUIT GAME"};
        const char* items_xb[] = {"RESUME [START]", "OPTIONS [BACK]", "RESTART [X]", "MAIN MENU", "QUIT GAME"};
        const char* items_ps[] = {"RESUME [START]", "OPTIONS [SHARE]", "RESTART [□]", "MAIN MENU", "QUIT GAME"};
        const char** items = (pad_type == 2) ? items_ps : ((pad_type == 1) ? items_xb : items_kb);
        double by = top_y + cell * 2.40;
        double bh = cell * 1.32;
        double bw = cw - cell * 1.10;
        double bx = mid_x - bw * 0.5;
        for (int i = 0; i < 5; ++i) {
            RectD r{bx, by, bw, bh * 0.84};
            menu_rows_.push_back(r);
            bool sel = (main_cursor == i);
            rounded_rect(r.x, r.y, r.w, r.h, 6);
            set_color(t.text_primary, sel ? 0.20 : 0.07);
            cairo_fill_preserve(cr_);
            set_color(sel ? t.text_highlight : t.text_primary, sel ? 0.85 : 0.35);
            cairo_set_line_width(cr_, sel ? 1.8 : 1.0);
            cairo_stroke(cr_);

            draw_text(items[i], mid_x, by + cell * 0.20, cell * 0.42,
                      sel ? t.text_highlight : t.text_primary, true, 1);
            by += bh;
        }
    } else if (game.state() == GameState::GameOver) {
        auto [mid_x, top_y] = draw_overlay_card(cell * 10.4);
        double cw = board_w * 0.88;
        const char* go_title = "GAME OVER";
        if (local_2p && game2 != nullptr) {
            go_title = (game2->state() == GameState::GameOver) ? "PLAYER 1 WINS!" : "PLAYER 2 WINS!";
        } else if (lan.status == NetStatus::Connected) {
            go_title = lan.opponent.game_over ? "YOU WIN!" : "OPPONENT WINS!";
        } else if (lan.vs_cpu) {
            go_title = lan.opponent.game_over ? "YOU WIN!" : "CPU WINS!";
        } else if (game.solo_mode() == SoloMode::Sprint40 && game.solo_cleared()) {
            go_title = "SPRINT CLEAR!";
        } else if (game.solo_mode() == SoloMode::Ultra2m && game.solo_cleared()) {
            go_title = "TIME'S UP!";
        }
        draw_text(go_title, mid_x, top_y + cell * 0.72, cell * 0.88, t.text_primary, true, 1);
        char sbuf[48];
        if (game.solo_mode() == SoloMode::Sprint40 && game.solo_cleared()) {
            int ds = static_cast<int>(game.mode_timer() * 10.0);
            std::snprintf(sbuf, sizeof(sbuf), "TIME: %d:%02d.%d", ds / 600, (ds / 10) % 60, ds % 10);
        } else {
            std::snprintf(sbuf, sizeof(sbuf), "SCORE: %d", game.score());
        }
        draw_text(sbuf, mid_x, top_y + cell * 2.15, cell * 0.54, t.text_highlight, true, 1);

        char mstat[64];
        std::snprintf(mstat, sizeof(mstat), "%.2f PPS  •  %.1f LPM", game.pps(), game.lpm());
        draw_text(mstat, mid_x, top_y + cell * 2.95, cell * 0.34, t.text_secondary, true, 1);

        if (game.new_record()) {
            draw_text("★ NEW RECORD! ★", mid_x, top_y + cell * 3.65, cell * 0.40, t.text_highlight, true, 1);
        }

        const char* replay_lbl = (pad_type == 2)
            ? "PLAY AGAIN [✕]"
            : ((pad_type == 1) ? "PLAY AGAIN [A]" : "PLAY AGAIN [ENTER]");
        const char* items[] = {replay_lbl, "MAIN MENU", "QUIT GAME"};
        double by = top_y + cell * 4.65;
        double bh = cell * 1.32;
        double bw = cw - cell * 1.10;
        double bx = mid_x - bw * 0.5;
        for (int i = 0; i < 3; ++i) {
            RectD r{bx, by, bw, bh * 0.84};
            menu_rows_.push_back(r);
            bool sel = (main_cursor == i);
            rounded_rect(r.x, r.y, r.w, r.h, 6);
            set_color(t.text_primary, sel ? 0.20 : 0.08);
            cairo_fill_preserve(cr_);
            set_color(sel ? t.text_highlight : t.text_primary, sel ? 0.85 : 0.38);
            cairo_set_line_width(cr_, sel ? 1.8 : 1.0);
            cairo_stroke(cr_);
            draw_text(items[i], mid_x, by + cell * 0.20, cell * 0.42,
                      sel ? t.text_highlight : t.text_primary, true, 1);
            by += bh;
        }
    }

    // Subtle LCD scanline / dot-matrix sheen
    if (t.scanlines) {
        cairo_set_source_rgba(cr_, 0.0, 0.0, 0.0, 0.045);
        cairo_set_line_width(cr_, 1.0);
        for (double sy = lcd_y; sy < lcd_y + lcd_h; sy += 3.0) {
            cairo_move_to(cr_, lcd_x, sy);
            cairo_line_to(cr_, lcd_x + lcd_w, sy);
        }
        cairo_stroke(cr_);
    }

    cairo_restore(cr_);

    // Upload Cairo ARGB32 surface to SDL_Texture and present
    cairo_surface_flush(surface_);
    unsigned char* data = cairo_image_surface_get_data(surface_);
    int stride = cairo_image_surface_get_stride(surface_);
    SDL_UpdateTexture(texture_, nullptr, data, stride);

    // Achievement unlock toast banner
    if (game.active_toast_id() >= 0 && game.active_toast_timer() > 0.0) {
        static constexpr const char* ACH_TITLES[10] = {
            "FIRST CLEAR", "FOUR-LINE PRO", "T-SPIN WIZARD", "COMBO CHAIN", "B2B STREAK",
            "10K CLUB", "LINE CENTURION", "SPRINT FINISHER", "SURVIVOR", "ARENA VICTOR"
        };
        int tid = game.active_toast_id();
        double ta = std::min(1.0, game.active_toast_timer() * 2.0);
        double tw = std::min(lcd_w * 0.42, cell * 10.5);
        double th = cell * 1.65;
        double tx = lcd_x + lcd_w - tw - cell * 0.45;
        double ty = lcd_y + cell * 0.45;
        rounded_rect(tx, ty, tw, th, 8);
        set_color(t.lcd_bg, 0.94 * ta);
        cairo_fill_preserve(cr_);
        set_color(t.text_highlight, 0.90 * ta);
        cairo_set_line_width(cr_, 2.0);
        cairo_stroke(cr_);
        draw_achievement_icon(tid, tx + cell * 0.95, ty + th * 0.5, cell * 1.10, true, t);
        draw_text("ACHIEVEMENT UNLOCKED!", tx + cell * 1.75, ty + cell * 0.30, cell * 0.30,
                  t.text_secondary, true, 0, ta);
        draw_text(ACH_TITLES[tid], tx + cell * 1.75, ty + cell * 0.80, cell * 0.42,
                  t.text_highlight, true, 0, ta);
    }

    SDL_RenderClear(sdl_renderer_);
    SDL_RenderCopy(sdl_renderer_, texture_, nullptr, nullptr);
    SDL_RenderPresent(sdl_renderer_);
}

bool Renderer::hit_test_menu(double mx, double my, int& out_row, int& out_side) const {
    out_row = -1;
    out_side = 1;
    if (!active_card_.contains(mx, my)) return false;
    for (int i = 0; i < static_cast<int>(menu_rows_.size()); ++i) {
        if (menu_rows_[i].contains(mx, my)) {
            out_row = i;
            double mid = menu_rows_[i].x + menu_rows_[i].w * 0.5;
            out_side = (mx < mid) ? -1 : 1;
            return true;
        }
    }
    return true;
}

void Renderer::draw_app_logo(double cx, double cy, double size) {
    cairo_save(cr_);
    cairo_translate(cr_, cx - size * 0.5, cy - size * 0.5);
    double s = size / 108.0;
    cairo_scale(cr_, s, s);

    // Clip to rounded 108x108 icon
    rounded_rect(0, 0, 108, 108, 24);
    cairo_clip(cr_);

    // Sky linear gradient
    cairo_pattern_t* sky = cairo_pattern_create_linear(0, 0, 108, 108);
    cairo_pattern_add_color_stop_rgb(sky, 0.0, 0x1E / 255.0, 0x1B / 255.0, 0x4B / 255.0);
    cairo_pattern_add_color_stop_rgb(sky, 0.52, 0x0F / 255.0, 0x17 / 255.0, 0x2A / 255.0);
    cairo_pattern_add_color_stop_rgb(sky, 1.0, 0x04 / 255.0, 0x2F / 255.0, 0x2E / 255.0);
    cairo_set_source(cr_, sky);
    cairo_rectangle(cr_, 0, 0, 108, 108);
    cairo_fill(cr_);
    cairo_pattern_destroy(sky);

    // Aurora glow
    cairo_pattern_t* glow = cairo_pattern_create_radial(54, 48, 0, 54, 48, 44);
    cairo_pattern_add_color_stop_rgba(glow, 0.0, 0x38 / 255.0, 0xBD / 255.0, 0xF8 / 255.0, 0.28);
    cairo_pattern_add_color_stop_rgba(glow, 0.6, 0x2D / 255.0, 0xD4 / 255.0, 0xBF / 255.0, 0.12);
    cairo_pattern_add_color_stop_rgba(glow, 1.0, 0x0F / 255.0, 0x17 / 255.0, 0x2A / 255.0, 0.0);
    cairo_set_source(cr_, glow);
    cairo_arc(cr_, 54, 48, 44, 0, 2 * M_PI);
    cairo_fill(cr_);
    cairo_pattern_destroy(glow);

    // Aurora ribbons
    cairo_set_line_cap(cr_, CAIRO_LINE_CAP_ROUND);
    cairo_pattern_t* rib = cairo_pattern_create_linear(14, 66, 94, 35);
    cairo_pattern_add_color_stop_rgba(rib, 0.0, 0x2D / 255.0, 0xD4 / 255.0, 0xBF / 255.0, 0.55);
    cairo_pattern_add_color_stop_rgba(rib, 0.5, 0x38 / 255.0, 0xBD / 255.0, 0xF8 / 255.0, 0.55);
    cairo_pattern_add_color_stop_rgba(rib, 1.0, 0xA8 / 255.0, 0x55 / 255.0, 0xF7 / 255.0, 0.55);
    cairo_set_source(cr_, rib);
    cairo_set_line_width(cr_, 3.2);
    cairo_move_to(cr_, 18, 72);
    cairo_curve_to(cr_, 34, 49, 49, 45, 62, 56);
    cairo_curve_to(cr_, 75, 67, 82, 53, 92, 46);
    cairo_stroke(cr_);
    cairo_pattern_destroy(rib);

    cairo_pattern_t* rib2 = cairo_pattern_create_linear(14, 66, 94, 35);
    cairo_pattern_add_color_stop_rgba(rib2, 0.0, 0x2D / 255.0, 0xD4 / 255.0, 0xBF / 255.0, 0.95);
    cairo_pattern_add_color_stop_rgba(rib2, 0.5, 0x38 / 255.0, 0xBD / 255.0, 0xF8 / 255.0, 0.95);
    cairo_pattern_add_color_stop_rgba(rib2, 1.0, 0xA8 / 255.0, 0x55 / 255.0, 0xF7 / 255.0, 0.95);
    cairo_set_source(cr_, rib2);
    cairo_set_line_width(cr_, 6.8);
    cairo_move_to(cr_, 14, 66);
    cairo_curve_to(cr_, 30, 38, 45, 32, 58, 46);
    cairo_curve_to(cr_, 71, 60, 82, 43, 94, 35);
    cairo_stroke(cr_);
    cairo_pattern_destroy(rib2);

    auto draw_logo_cell = [&](double x, double y, double sz, double r, double g, double b,
                              double sr, double sg, double sb, double a = 1.0) {
        rounded_rect(x, y, sz, sz, 2.0);
        cairo_set_source_rgba(cr_, r, g, b, a);
        cairo_fill_preserve(cr_);
        cairo_set_source_rgba(cr_, sr, sg, sb, a);
        cairo_set_line_width(cr_, 0.9);
        cairo_stroke(cr_);
    };

    // T-tetromino (Teal)
    draw_logo_cell(26, 18, 9, 0x2D/255.0, 0xD4/255.0, 0xBF/255.0, 0x5E/255.0, 0xEA/255.0, 0xD4/255.0);
    draw_logo_cell(17, 27, 9, 0x2D/255.0, 0xD4/255.0, 0xBF/255.0, 0x5E/255.0, 0xEA/255.0, 0xD4/255.0);
    draw_logo_cell(26, 27, 9, 0x2D/255.0, 0xD4/255.0, 0xBF/255.0, 0x5E/255.0, 0xEA/255.0, 0xD4/255.0);
    draw_logo_cell(35, 27, 9, 0x2D/255.0, 0xD4/255.0, 0xBF/255.0, 0x5E/255.0, 0xEA/255.0, 0xD4/255.0);

    // L-tetromino (Violet)
    draw_logo_cell(74, 14, 8.5, 0xA8/255.0, 0x55/255.0, 0xF7/255.0, 0xE9/255.0, 0xD5/255.0, 0xFF/255.0);
    draw_logo_cell(74, 22.5, 8.5, 0xA8/255.0, 0x55/255.0, 0xF7/255.0, 0xE9/255.0, 0xD5/255.0, 0xFF/255.0);
    draw_logo_cell(74, 31, 8.5, 0xA8/255.0, 0x55/255.0, 0xF7/255.0, 0xE9/255.0, 0xD5/255.0, 0xFF/255.0);
    draw_logo_cell(82.5, 31, 8.5, 0xA8/255.0, 0x55/255.0, 0xF7/255.0, 0xE9/255.0, 0xD5/255.0, 0xFF/255.0);

    // O-tetromino (Sky Blue)
    draw_logo_cell(49, 42, 8, 0x38/255.0, 0xBD/255.0, 0xF8/255.0, 0xBA/255.0, 0xE6/255.0, 0xFD/255.0, 0.92);
    draw_logo_cell(57, 42, 8, 0x38/255.0, 0xBD/255.0, 0xF8/255.0, 0xBA/255.0, 0xE6/255.0, 0xFD/255.0, 0.92);
    draw_logo_cell(49, 50, 8, 0x38/255.0, 0xBD/255.0, 0xF8/255.0, 0xBA/255.0, 0xE6/255.0, 0xFD/255.0, 0.92);
    draw_logo_cell(57, 50, 8, 0x38/255.0, 0xBD/255.0, 0xF8/255.0, 0xBA/255.0, 0xE6/255.0, 0xFD/255.0, 0.92);

    // Mountain silhouettes
    cairo_set_source_rgb(cr_, 0x09/255.0, 0x0D/255.0, 0x1C/255.0);
    cairo_move_to(cr_, 0, 84);
    cairo_line_to(cr_, 34, 55);
    cairo_line_to(cr_, 56, 72);
    cairo_line_to(cr_, 78, 50);
    cairo_line_to(cr_, 108, 78);
    cairo_line_to(cr_, 108, 108);
    cairo_line_to(cr_, 0, 108);
    cairo_close_path(cr_);
    cairo_fill(cr_);

    cairo_set_source_rgba(cr_, 0x1E/255.0, 0x29/255.0, 0x3B/255.0, 0.72);
    cairo_move_to(cr_, 34, 55); cairo_line_to(cr_, 46, 64); cairo_line_to(cr_, 28, 77); cairo_close_path(cr_); cairo_fill(cr_);
    cairo_move_to(cr_, 78, 50); cairo_line_to(cr_, 89, 61); cairo_line_to(cr_, 71, 73); cairo_close_path(cr_); cairo_fill(cr_);

    // Stacked base blocks
    const double bx[8] = {14, 22, 30, 38, 58, 66, 74, 82};
    const double br[8] = {0x2D/255.0, 0x2D/255.0, 0x38/255.0, 0x38/255.0, 0xA8/255.0, 0xA8/255.0, 0x5E/255.0, 0x5E/255.0};
    const double bg[8] = {0xD4/255.0, 0xD4/255.0, 0xBD/255.0, 0xBD/255.0, 0x55/255.0, 0x55/255.0, 0xEA/255.0, 0xEA/255.0};
    const double bb[8] = {0xBF/255.0, 0xBF/255.0, 0xF8/255.0, 0xF8/255.0, 0xF7/255.0, 0xF7/255.0, 0xD4/255.0, 0xD4/255.0};
    for (int i = 0; i < 8; ++i) {
        rounded_rect(bx[i], 92, 8, 8, 1.5);
        cairo_set_source_rgba(cr_, br[i], bg[i], bb[i], 0.90);
        cairo_fill(cr_);
    }

    // Outer subtle border
    cairo_restore(cr_);
    cairo_save(cr_);
    cairo_translate(cr_, cx - size * 0.5, cy - size * 0.5);
    cairo_scale(cr_, s, s);
    rounded_rect(0.75, 0.75, 106.5, 106.5, 23.25);
    cairo_set_source_rgba(cr_, 1.0, 1.0, 1.0, 0.16);
    cairo_set_line_width(cr_, 1.5);
    cairo_stroke(cr_);
    cairo_restore(cr_);
}

void Renderer::draw_achievement_icon(int id, double cx, double cy, double size,
                                     bool unlocked, const Theme& t) {
    cairo_save(cr_);
    double r = size * 0.46;
    double a = unlocked ? 1.0 : 0.32;
    const Color& fg = unlocked ? t.text_highlight : t.text_secondary;

    // Badge circle background
    cairo_arc(cr_, cx, cy, r, 0, 2 * M_PI);
    set_color(unlocked ? t.text_highlight : t.text_primary, unlocked ? 0.18 : 0.06);
    cairo_fill_preserve(cr_);
    set_color(fg, 0.75 * a);
    cairo_set_line_width(cr_, 1.4);
    cairo_stroke(cr_);

    set_color(fg, a);
    cairo_set_line_width(cr_, std::max(1.3, size * 0.08));
    cairo_set_line_cap(cr_, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr_, CAIRO_LINE_JOIN_ROUND);

    double u = size * 0.22;
    switch (id) {
        case 0: // First Clear: glowing square block
            rounded_rect(cx - u, cy - u, u * 2, u * 2, 2);
            cairo_fill(cr_);
            break;
        case 1: // Four-Line Pro: 4 stacked horizontal bars
            for (int k = 0; k < 4; ++k) {
                double by = cy - u * 1.15 + k * u * 0.65;
                rounded_rect(cx - u * 1.2, by, u * 2.4, u * 0.42, 1);
                cairo_fill(cr_);
            }
            break;
        case 2: // T-Spin Wizard: T-tetromino
            rounded_rect(cx - u * 0.4, cy - u * 1.0, u * 0.8, u * 0.8, 1); cairo_fill(cr_);
            rounded_rect(cx - u * 1.2, cy - u * 0.2, u * 0.8, u * 0.8, 1); cairo_fill(cr_);
            rounded_rect(cx - u * 0.4, cy - u * 0.2, u * 0.8, u * 0.8, 1); cairo_fill(cr_);
            rounded_rect(cx + u * 0.4, cy - u * 0.2, u * 0.8, u * 0.8, 1); cairo_fill(cr_);
            break;
        case 3: // Combo Chain: lightning bolt
            cairo_move_to(cr_, cx + u * 0.2, cy - u * 1.3);
            cairo_line_to(cr_, cx - u * 0.8, cy + u * 0.1);
            cairo_line_to(cr_, cx + u * 0.1, cy + u * 0.1);
            cairo_line_to(cr_, cx - u * 0.3, cy + u * 1.3);
            cairo_line_to(cr_, cx + u * 0.8, cy - u * 0.1);
            cairo_line_to(cr_, cx - u * 0.1, cy - u * 0.1);
            cairo_close_path(cr_);
            cairo_fill(cr_);
            break;
        case 4: // B2B Streak: double chevron up
            cairo_move_to(cr_, cx - u * 0.9, cy + u * 0.1);
            cairo_line_to(cr_, cx, cy - u * 0.8);
            cairo_line_to(cr_, cx + u * 0.9, cy + u * 0.1);
            cairo_stroke(cr_);
            cairo_move_to(cr_, cx - u * 0.9, cy + u * 0.8);
            cairo_line_to(cr_, cx, cy - u * 0.1);
            cairo_line_to(cr_, cx + u * 0.9, cy + u * 0.8);
            cairo_stroke(cr_);
            break;
        case 5: // 10K Club: trophy cup
            cairo_move_to(cr_, cx - u * 0.9, cy - u * 0.9);
            cairo_line_to(cr_, cx + u * 0.9, cy - u * 0.9);
            cairo_line_to(cr_, cx + u * 0.5, cy + u * 0.2);
            cairo_line_to(cr_, cx - u * 0.5, cy + u * 0.2);
            cairo_close_path(cr_);
            cairo_fill(cr_);
            cairo_move_to(cr_, cx, cy + u * 0.2);
            cairo_line_to(cr_, cx, cy + u * 0.9);
            cairo_move_to(cr_, cx - u * 0.6, cy + u * 0.9);
            cairo_line_to(cr_, cx + u * 0.6, cy + u * 0.9);
            cairo_stroke(cr_);
            break;
        case 6: // Line Centurion: star
            for (int k = 0; k < 5; ++k) {
                double ang1 = -M_PI * 0.5 + k * 2.0 * M_PI / 5.0;
                double ang2 = ang1 + M_PI / 5.0;
                double x1 = cx + std::cos(ang1) * u * 1.25;
                double y1 = cy + std::sin(ang1) * u * 1.25;
                double x2 = cx + std::cos(ang2) * u * 0.52;
                double y2 = cy + std::sin(ang2) * u * 0.52;
                if (k == 0) cairo_move_to(cr_, x1, y1);
                else cairo_line_to(cr_, x1, y1);
                cairo_line_to(cr_, x2, y2);
            }
            cairo_close_path(cr_);
            cairo_fill(cr_);
            break;
        case 7: // Sprint Finisher: stopwatch
            cairo_arc(cr_, cx, cy + u * 0.15, u * 0.95, 0, 2 * M_PI);
            cairo_stroke(cr_);
            cairo_move_to(cr_, cx, cy + u * 0.15);
            cairo_line_to(cr_, cx + u * 0.55, cy - u * 0.35);
            cairo_move_to(cr_, cx - u * 0.35, cy - u * 1.05);
            cairo_line_to(cr_, cx + u * 0.35, cy - u * 1.05);
            cairo_stroke(cr_);
            break;
        case 8: // Survivor: shield
            cairo_move_to(cr_, cx - u * 0.95, cy - u * 0.85);
            cairo_line_to(cr_, cx + u * 0.95, cy - u * 0.85);
            cairo_line_to(cr_, cx + u * 0.85, cy + u * 0.25);
            cairo_line_to(cr_, cx, cy + u * 1.15);
            cairo_line_to(cr_, cx - u * 0.85, cy + u * 0.25);
            cairo_close_path(cr_);
            cairo_fill(cr_);
            break;
        case 9: // Arena Victor: crown
        default:
            cairo_move_to(cr_, cx - u * 1.1, cy + u * 0.7);
            cairo_line_to(cr_, cx - u * 1.1, cy - u * 0.6);
            cairo_line_to(cr_, cx - u * 0.45, cy + u * 0.1);
            cairo_line_to(cr_, cx, cy - u * 0.9);
            cairo_line_to(cr_, cx + u * 0.45, cy + u * 0.1);
            cairo_line_to(cr_, cx + u * 1.1, cy - u * 0.6);
            cairo_line_to(cr_, cx + u * 1.1, cy + u * 0.7);
            cairo_close_path(cr_);
            cairo_fill(cr_);
            break;
    }
    cairo_restore(cr_);
}
