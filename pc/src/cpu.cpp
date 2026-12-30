#include "cpu.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

CpuPlayer::CpuPlayer() : rng_(std::random_device{}()) {}

const char* CpuPlayer::difficulty_name(CpuDifficulty diff) {
    switch (diff) {
        case CpuDifficulty::Easy: return "EASY";
        case CpuDifficulty::Medium: return "MEDIUM";
        case CpuDifficulty::Hard: return "HARD";
    }
    return "MEDIUM";
}

void CpuPlayer::reset(CpuDifficulty diff) {
    diff_ = diff;
    has_target_ = false;
    target_rot_ = 0;
    target_x_ = 3;
    think_timer_ = 0.25;
    step_timer_ = 0.0;
}

void CpuPlayer::update(Game& cpu_game, double dt) {
    if (cpu_game.state() == GameState::LineClear) {
        has_target_ = false;
        return;
    }
    if (cpu_game.state() != GameState::Playing) return;

    if (!has_target_) {
        think_timer_ -= dt;
        if (think_timer_ > 0.0) return;
        plan_move(cpu_game);
        has_target_ = true;
        step_timer_ = 0.0;
    }

    double step_interval = 0.24;
    if (diff_ == CpuDifficulty::Easy) step_interval = 0.42;
    else if (diff_ == CpuDifficulty::Hard) step_interval = 0.12;

    step_timer_ += dt;
    if (step_timer_ < step_interval) return;
    step_timer_ -= step_interval;

    auto next_think = [&]() {
        if (diff_ == CpuDifficulty::Easy) return 0.85;
        if (diff_ == CpuDifficulty::Hard) return 0.22;
        return 0.45;
    };

    const auto& act = cpu_game.active();
    if (act.rot != target_rot_) {
        if (!cpu_game.rotate_cw()) {
            // If blocked, drop where we are
            cpu_game.hard_drop();
            has_target_ = false;
            think_timer_ = next_think();
        }
        return;
    }

    if (act.x < target_x_) {
        if (!cpu_game.move_right()) {
            cpu_game.hard_drop();
            has_target_ = false;
            think_timer_ = next_think();
        }
        return;
    }
    if (act.x > target_x_) {
        if (!cpu_game.move_left()) {
            cpu_game.hard_drop();
            has_target_ = false;
            think_timer_ = next_think();
        }
        return;
    }

    // Aligned: hard drop!
    cpu_game.hard_drop();
    has_target_ = false;
    think_timer_ = next_think();
}

void CpuPlayer::plan_move(const Game& cpu_game) {
    const auto& act = cpu_game.active();
    const auto& base_board = cpu_game.board();

    double best_score = -std::numeric_limits<double>::infinity();
    int best_rot = act.rot;
    int best_x = act.x;

    double noise_amp = (diff_ == CpuDifficulty::Easy) ? 6.5 : (diff_ == CpuDifficulty::Medium ? 1.2 : 0.0);
    std::uniform_real_distribution<double> noise_dist(-noise_amp, noise_amp);

    auto collides = [&](int rot, int x, int y) {
        for (auto [dx, dy] : Game::piece_cells(act.type, rot)) {
            int bx = x + dx;
            int by = y + dy;
            if (bx < 0 || bx >= Game::COLS || by >= Game::ROWS) return true;
            if (by >= 0 && base_board[by][bx].type >= 0) return true;
        }
        return false;
    };

    int max_rots = (act.type == PieceType::O) ? 1 : 4;
    for (int r = 0; r < max_rots; ++r) {
        for (int x = -2; x < Game::COLS; ++x) {
            if (collides(r, x, 1)) continue;
            int y = 1;
            while (!collides(r, x, y + 1)) {
                ++y;
            }

            // Copy board and place piece
            auto sim = base_board;
            bool valid = true;
            for (auto [dx, dy] : Game::piece_cells(act.type, r)) {
                int bx = x + dx;
                int by = y + dy;
                if (by < 0 || by >= Game::ROWS || bx < 0 || bx >= Game::COLS) {
                    valid = false;
                    break;
                }
                sim[by][bx].type = static_cast<int>(act.type);
            }
            if (!valid) continue;

            double sc = evaluate_board(sim) + noise_dist(rng_);
            if (sc > best_score) {
                best_score = sc;
                best_rot = r;
                best_x = x;
            }
        }
    }

    target_rot_ = best_rot;
    target_x_ = best_x;
}

double CpuPlayer::evaluate_board(const std::array<std::array<Cell, Game::COLS>, Game::ROWS>& board) const {
    int lines = 0;
    std::array<int, Game::COLS> heights{};
    int holes = 0;

    for (int r = 0; r < Game::ROWS; ++r) {
        bool full = true;
        for (int c = 0; c < Game::COLS; ++c) {
            if (board[r][c].type < 0) {
                full = false;
            } else if (heights[c] == 0) {
                heights[c] = Game::ROWS - r;
            }
        }
        if (full) lines++;
    }

    for (int c = 0; c < Game::COLS; ++c) {
        bool seen_block = false;
        for (int r = 0; r < Game::ROWS; ++r) {
            if (board[r][c].type >= 0) {
                seen_block = true;
            } else if (seen_block) {
                holes++;
            }
        }
    }

    int agg_height = 0;
    int bumpiness = 0;
    for (int c = 0; c < Game::COLS; ++c) {
        agg_height += heights[c];
        if (c + 1 < Game::COLS) {
            bumpiness += std::abs(heights[c] - heights[c + 1]);
        }
    }

    double line_bonus = (lines == 4) ? 4.5 : (lines * 0.85);
    return line_bonus - 0.51 * agg_height - 0.85 * holes - 0.22 * bumpiness;
}
