#pragma once
#include "game.hpp"
#include <random>

enum class CpuDifficulty {
    Easy = 0,
    Medium = 1,
    Hard = 2
};

class CpuPlayer {
public:
    CpuPlayer();

    void reset(CpuDifficulty diff);
    void update(Game& cpu_game, double dt);

    static const char* difficulty_name(CpuDifficulty diff);

private:
    CpuDifficulty diff_ = CpuDifficulty::Medium;
    std::mt19937 rng_;

    bool has_target_ = false;
    int target_rot_ = 0;
    int target_x_ = 3;
    double think_timer_ = 0.0;
    double step_timer_ = 0.0;

    void plan_move(const Game& cpu_game);
    double evaluate_board(const std::array<std::array<Cell, Game::COLS>, Game::ROWS>& board) const;
};
