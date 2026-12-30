#include "game.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>

namespace {

constexpr std::array<std::array<std::array<std::pair<int, int>, 4>, 4>, 7> PIECE_SHAPES = {{
    // I
    {{
        {{{0,1}, {1,1}, {2,1}, {3,1}}},
        {{{2,0}, {2,1}, {2,2}, {2,3}}},
        {{{0,2}, {1,2}, {2,2}, {3,2}}},
        {{{1,0}, {1,1}, {1,2}, {1,3}}}
    }},
    // O
    {{
        {{{1,0}, {2,0}, {1,1}, {2,1}}},
        {{{1,0}, {2,0}, {1,1}, {2,1}}},
        {{{1,0}, {2,0}, {1,1}, {2,1}}},
        {{{1,0}, {2,0}, {1,1}, {2,1}}}
    }},
    // T
    {{
        {{{1,0}, {0,1}, {1,1}, {2,1}}},
        {{{1,0}, {1,1}, {2,1}, {1,2}}},
        {{{0,1}, {1,1}, {2,1}, {1,2}}},
        {{{1,0}, {0,1}, {1,1}, {1,2}}}
    }},
    // S
    {{
        {{{1,0}, {2,0}, {0,1}, {1,1}}},
        {{{1,0}, {1,1}, {2,1}, {2,2}}},
        {{{1,1}, {2,1}, {0,2}, {1,2}}},
        {{{0,0}, {0,1}, {1,1}, {1,2}}}
    }},
    // Z
    {{
        {{{0,0}, {1,0}, {1,1}, {2,1}}},
        {{{2,0}, {1,1}, {2,1}, {1,2}}},
        {{{0,1}, {1,1}, {1,2}, {2,2}}},
        {{{1,0}, {0,1}, {1,1}, {0,2}}}
    }},
    // J
    {{
        {{{0,0}, {0,1}, {1,1}, {2,1}}},
        {{{1,0}, {2,0}, {1,1}, {1,2}}},
        {{{0,1}, {1,1}, {2,1}, {2,2}}},
        {{{1,0}, {1,1}, {0,2}, {1,2}}}
    }},
    // L
    {{
        {{{2,0}, {0,1}, {1,1}, {2,1}}},
        {{{1,0}, {1,1}, {1,2}, {2,2}}},
        {{{0,1}, {1,1}, {2,1}, {0,2}}},
        {{{0,0}, {1,0}, {1,1}, {1,2}}}
    }}
}};

// SRS wall kicks in screen coordinates (+y is down)
// Indexed by transition: 0: 0->1, 1: 1->0, 2: 1->2, 3: 2->1, 4: 2->3, 5: 3->2, 6: 3->0, 7: 0->3
constexpr std::array<std::array<std::pair<int, int>, 5>, 8> JLSTZ_KICKS = {{
    {{{0,0}, {-1,0}, {-1,-1}, {0, 2}, {-1, 2}}}, // 0->1
    {{{0,0}, { 1,0}, { 1, 1}, {0,-2}, { 1,-2}}}, // 1->0
    {{{0,0}, { 1,0}, { 1, 1}, {0,-2}, { 1,-2}}}, // 1->2
    {{{0,0}, {-1,0}, {-1,-1}, {0, 2}, {-1, 2}}}, // 2->1
    {{{0,0}, { 1,0}, { 1,-1}, {0, 2}, { 1, 2}}}, // 2->3
    {{{0,0}, {-1,0}, {-1, 1}, {0,-2}, {-1,-2}}}, // 3->2
    {{{0,0}, {-1,0}, {-1, 1}, {0,-2}, {-1,-2}}}, // 3->0
    {{{0,0}, { 1,0}, { 1,-1}, {0, 2}, { 1, 2}}}  // 0->3
}};

constexpr std::array<std::array<std::pair<int, int>, 5>, 8> I_KICKS = {{
    {{{0,0}, {-2,0}, { 1,0}, {-2, 1}, { 1,-2}}}, // 0->1
    {{{0,0}, { 2,0}, {-1,0}, { 2,-1}, {-1, 2}}}, // 1->0
    {{{0,0}, {-1,0}, { 2,0}, {-1,-2}, { 2, 1}}}, // 1->2
    {{{0,0}, { 1,0}, {-2,0}, { 1, 2}, {-2,-1}}}, // 2->1
    {{{0,0}, { 2,0}, {-1,0}, { 2,-1}, {-1, 2}}}, // 2->3
    {{{0,0}, {-2,0}, { 1,0}, {-2, 1}, { 1,-2}}}, // 3->2
    {{{0,0}, { 1,0}, {-2,0}, { 1, 2}, {-2,-1}}}, // 3->0
    {{{0,0}, {-1,0}, { 2,0}, {-1,-2}, { 2, 1}}}  // 0->3
}};

int kick_table_index(int from_rot, int to_rot) {
    if (from_rot == 0 && to_rot == 1) return 0;
    if (from_rot == 1 && to_rot == 0) return 1;
    if (from_rot == 1 && to_rot == 2) return 2;
    if (from_rot == 2 && to_rot == 1) return 3;
    if (from_rot == 2 && to_rot == 3) return 4;
    if (from_rot == 3 && to_rot == 2) return 5;
    if (from_rot == 3 && to_rot == 0) return 6;
    return 7; // 0->3
}

} // namespace

Game::Game() : rng_(std::random_device{}()) {
    load_high_score();
    refill_queue();
}

std::array<std::pair<int, int>, 4> Game::piece_cells(PieceType type, int rot) {
    int idx = static_cast<int>(type);
    if (idx < 0 || idx >= 7) return {{{0,0},{0,0},{0,0},{0,0}}};
    return PIECE_SHAPES[idx][(rot % 4 + 4) % 4];
}

void Game::set_start_level(int lvl) {
    start_level_ = std::clamp(lvl, 1, 15);
}

void Game::start_new_game(SoloMode mode) {
    solo_mode_ = mode;
    solo_cleared_ = false;
    new_record_ = false;
    mode_timer_ = (mode == SoloMode::Ultra2m) ? 120.0 : 0.0;
    survival_timer_ = 0.0;
    last_was_rotate_ = false;
    last_lock_tspin_ = false;
    pieces_locked_ = 0;
    match_elapsed_ = 0.0;

    for (auto& row : board_) {
        for (auto& cell : row) {
            cell = Cell{};
        }
    }
    bag_.clear();
    queue_.clear();
    refill_queue();

    hold_ = PieceType::None;
    can_hold_ = true;
    score_ = 0;
    lines_ = 0;
    level_ = start_level_;
    combo_ = -1;
    b2b_ = false;
    pending_garbage_ = 0;
    outgoing_garbage_ = 0;
    fall_timer_ = 0.0;
    lock_timer_ = 0.0;
    lock_resets_ = 0;
    clearing_rows_.clear();
    clear_timer_ = 0.0;
    particles_.clear();
    popups_.clear();
    shake_timer_ = 0.0;
    shake_mag_ = 0.0;
    sfx_queue_.clear();

    state_ = GameState::Playing;
    games_played_++;
    save_high_score();
    if (solo_mode_ == SoloMode::Survival) {
        pending_garbage_ = 3;
        apply_pending_garbage();
    }
    spawn_piece(pop_next_piece());
}

void Game::toggle_pause() {
    if (state_ == GameState::Playing) {
        state_ = GameState::Paused;
    } else if (state_ == GameState::Paused) {
        state_ = GameState::Playing;
    }
}

void Game::set_paused(bool paused) {
    if (paused && state_ == GameState::Playing) {
        state_ = GameState::Paused;
    } else if (!paused && state_ == GameState::Paused) {
        state_ = GameState::Playing;
    }
}

void Game::return_to_title() {
    state_ = GameState::Title;
    pending_garbage_ = 0;
    outgoing_garbage_ = 0;
}

void Game::end_match_win() {
    if (state_ == GameState::Playing || state_ == GameState::LineClear || state_ == GameState::Paused) {
        state_ = GameState::GameOver;
        total_wins_++;
        unlock_achievement(9); // Arena Victor
        save_high_score();
        emit_sfx(SfxEvent::Tetris);
    }
}

void Game::refill_queue() {
    while (queue_.size() < 7) {
        if (bag_.empty()) {
            bag_ = {
                PieceType::I, PieceType::O, PieceType::T,
                PieceType::S, PieceType::Z, PieceType::J, PieceType::L
            };
            std::shuffle(bag_.begin(), bag_.end(), rng_);
        }
        queue_.push_back(bag_.back());
        bag_.pop_back();
    }
}

PieceType Game::pop_next_piece() {
    refill_queue();
    PieceType p = queue_.front();
    queue_.erase(queue_.begin());
    refill_queue();
    return p;
}

std::array<PieceType, 3> Game::next_pieces() const {
    std::array<PieceType, 3> res = {PieceType::None, PieceType::None, PieceType::None};
    for (size_t i = 0; i < 3 && i < queue_.size(); ++i) {
        res[i] = queue_[i];
    }
    return res;
}

bool Game::spawn_piece(PieceType type) {
    active_.type = type;
    active_.rot = 0;
    active_.x = 3;
    active_.y = 0; // top of buffer
    fall_timer_ = 0.0;
    lock_timer_ = 0.0;
    lock_resets_ = 0;

    if (collides(active_.type, active_.rot, active_.x, active_.y)) {
        if (solo_mode_ == SoloMode::Zen) {
            for (int r = 0; r < ROWS - 6; ++r) {
                for (int c = 0; c < COLS; ++c) board_[r][c] = Cell{};
            }
            add_popup("ZEN CLEAR", COLS * 0.5, 6.0, true);
        } else {
            state_ = GameState::GameOver;
            save_high_score();
            emit_sfx(SfxEvent::GameOver);
            return false;
        }
    }
    // Drop one row immediately into visible area if clear (standard Tetris Guideline)
    if (!collides(active_.type, active_.rot, active_.x, active_.y + 1)) {
        active_.y += 1;
    }
    return true;
}

bool Game::collides(PieceType type, int rot, int x, int y) const {
    for (auto [dx, dy] : piece_cells(type, rot)) {
        int bx = x + dx;
        int by = y + dy;
        if (bx < 0 || bx >= COLS || by >= ROWS) return true;
        if (by >= 0 && board_[by][bx].type >= 0) return true;
    }
    return false;
}

bool Game::is_grounded() const {
    return collides(active_.type, active_.rot, active_.x, active_.y + 1);
}

int Game::ghost_y() const {
    if (active_.type == PieceType::None) return active_.y;
    int gy = active_.y;
    while (!collides(active_.type, active_.rot, active_.x, gy + 1)) {
        ++gy;
    }
    return gy;
}

double Game::gravity_interval() const {
    if (solo_mode_ == SoloMode::Zen) return 0.85;
    // Smooth curve inspired by modern block-stackers & classic handheld feel
    int l = std::min(level_, 20);
    return std::pow(0.8 - (l - 1) * 0.007, l - 1);
}

void Game::update(double dt) {
    // Decay cell flash
    for (auto& row : board_) {
        for (auto& cell : row) {
            if (cell.flash > 0.0f) {
                cell.flash = std::max(0.0f, cell.flash - static_cast<float>(dt * 5.0));
            }
        }
    }

    // Update particles
    for (auto& p : particles_) {
        p.x += p.vx * dt;
        p.y += p.vy * dt;
        p.vy += 22.0 * dt; // gravity
        p.life -= dt;
    }
    particles_.erase(
        std::remove_if(particles_.begin(), particles_.end(), [](const Particle& p) { return p.life <= 0.0; }),
        particles_.end()
    );

    // Update popups
    for (auto& pop : popups_) {
        pop.y += pop.vy * dt;
        pop.life -= dt;
    }
    popups_.erase(
        std::remove_if(popups_.begin(), popups_.end(), [](const FloatingText& t) { return t.life <= 0.0; }),
        popups_.end()
    );

    // Update screen shake
    if (shake_timer_ > 0.0) {
        shake_timer_ = std::max(0.0, shake_timer_ - dt);
    }

    if (toast_timer_ > 0.0) {
        toast_timer_ = std::max(0.0, toast_timer_ - dt);
        if (toast_timer_ <= 0.0) toast_id_ = -1;
    }

    if (state_ == GameState::LineClear) {
        clear_timer_ += dt;
        if (clear_timer_ >= CLEAR_DURATION) {
            finish_line_clear();
        }
        return;
    }

    if (state_ != GameState::Playing) return;

    match_elapsed_ += dt;

    if (solo_mode_ == SoloMode::Ultra2m) {
        mode_timer_ -= dt;
        if (mode_timer_ <= 0.0) {
            mode_timer_ = 0.0;
            solo_cleared_ = true;
            if (score_ > best_ultra_score_) {
                best_ultra_score_ = score_;
                new_record_ = true;
            }
            state_ = GameState::GameOver;
            save_high_score();
            emit_sfx(SfxEvent::Tetris);
            return;
        }
    } else if (solo_mode_ == SoloMode::Sprint40 || solo_mode_ == SoloMode::Survival) {
        mode_timer_ += dt;
        if (solo_mode_ == SoloMode::Survival) {
            if (mode_timer_ > best_survival_time_) {
                best_survival_time_ = mode_timer_;
            }
            if (mode_timer_ >= 60.0) unlock_achievement(8); // Survivor
            double interval = std::max(5.0, 11.0 - (level_ - 1) * 0.50);
            survival_timer_ += dt;
            if (survival_timer_ >= interval) {
                survival_timer_ -= interval;
                queue_garbage(1);
            }
        }
    }

    if (is_grounded()) {
        lock_timer_ += dt;
        if (lock_timer_ >= LOCK_DELAY) {
            lock_piece();
        }
    } else {
        lock_timer_ = 0.0;
        fall_timer_ += dt;
        double interval = gravity_interval();
        while (fall_timer_ >= interval) {
            fall_timer_ -= interval;
            if (!collides(active_.type, active_.rot, active_.x, active_.y + 1)) {
                active_.y += 1;
            } else {
                break;
            }
        }
    }
}

bool Game::move_left() {
    if (state_ != GameState::Playing) return false;
    if (!collides(active_.type, active_.rot, active_.x - 1, active_.y)) {
        active_.x -= 1;
        last_was_rotate_ = false;
        if (is_grounded() && lock_resets_ < MAX_LOCK_RESETS) {
            lock_timer_ = 0.0;
            lock_resets_++;
        }
        emit_sfx(SfxEvent::Move);
        return true;
    }
    return false;
}

bool Game::move_right() {
    if (state_ != GameState::Playing) return false;
    if (!collides(active_.type, active_.rot, active_.x + 1, active_.y)) {
        active_.x += 1;
        last_was_rotate_ = false;
        if (is_grounded() && lock_resets_ < MAX_LOCK_RESETS) {
            lock_timer_ = 0.0;
            lock_resets_++;
        }
        emit_sfx(SfxEvent::Move);
        return true;
    }
    return false;
}

bool Game::soft_drop() {
    if (state_ != GameState::Playing) return false;
    if (!collides(active_.type, active_.rot, active_.x, active_.y + 1)) {
        active_.y += 1;
        last_was_rotate_ = false;
        fall_timer_ = 0.0;
        score_ += 1;
        if (score_ > high_score_) high_score_ = score_;
        emit_sfx(SfxEvent::SoftDrop);
        return true;
    }
    return false;
}

void Game::hard_drop() {
    if (state_ != GameState::Playing) return;
    int dist = 0;
    while (!collides(active_.type, active_.rot, active_.x, active_.y + 1)) {
        active_.y += 1;
        dist++;
    }
    if (dist > 0) last_was_rotate_ = false;
    score_ += dist * 2;
    if (score_ > high_score_) high_score_ = score_;

    // Subtle impact particles at piece base
    int color_idx = static_cast<int>(active_.type);
    for (auto [dx, dy] : piece_cells(active_.type, active_.rot)) {
        add_particles(active_.x + dx + 0.5, active_.y + dy + 0.8, 3, color_idx, 5.5);
    }
    if (dist > 2) {
        trigger_shake(0.18, 0.09);
    }
    emit_sfx(SfxEvent::HardDrop);
    lock_piece();
}

bool Game::rotate_cw() {
    return try_rotate(1);
}

bool Game::rotate_ccw() {
    return try_rotate(-1);
}

bool Game::try_rotate(int dir) {
    if (state_ != GameState::Playing) return false;
    if (active_.type == PieceType::O) return false;

    int old_rot = active_.rot;
    int new_rot = (old_rot + dir + 4) % 4;
    int k_idx = kick_table_index(old_rot, new_rot);
    const auto& kicks = (active_.type == PieceType::I) ? I_KICKS[k_idx] : JLSTZ_KICKS[k_idx];

    for (auto [kx, ky] : kicks) {
        if (!collides(active_.type, new_rot, active_.x + kx, active_.y + ky)) {
            active_.rot = new_rot;
            active_.x += kx;
            active_.y += ky;
            last_was_rotate_ = true;
            if (is_grounded() && lock_resets_ < MAX_LOCK_RESETS) {
                lock_timer_ = 0.0;
                lock_resets_++;
            }
            emit_sfx(SfxEvent::Rotate);
            return true;
        }
    }
    return false;
}

bool Game::hold_piece() {
    if (state_ != GameState::Playing || !can_hold_) return false;
    can_hold_ = false;
    PieceType prev = hold_;
    hold_ = active_.type;
    emit_sfx(SfxEvent::Hold);
    if (prev == PieceType::None) {
        spawn_piece(pop_next_piece());
    } else {
        spawn_piece(prev);
    }
    return true;
}

void Game::lock_piece() {
    // Check T-Spin (3-corner rule) before committing cells
    last_lock_tspin_ = false;
    if (active_.type == PieceType::T && last_was_rotate_) {
        int cx = active_.x + 1;
        int cy = active_.y + 1;
        int corners = 0;
        const std::pair<int, int> diag[4] = {{cx - 1, cy - 1}, {cx + 1, cy - 1}, {cx - 1, cy + 1}, {cx + 1, cy + 1}};
        for (auto [dx, dy] : diag) {
            if (dx < 0 || dx >= COLS || dy < 0 || dy >= ROWS || board_[dy][dx].type >= 0) {
                corners++;
            }
        }
        if (corners >= 3) last_lock_tspin_ = true;
    }
    pieces_locked_++;

    int type_idx = static_cast<int>(active_.type);
    bool any_visible = false;
    for (auto [dx, dy] : piece_cells(active_.type, active_.rot)) {
        int bx = active_.x + dx;
        int by = active_.y + dy;
        if (by >= VISIBLE_START) any_visible = true;
        if (bx >= 0 && bx < COLS && by >= 0 && by < ROWS) {
            board_[by][bx].type = type_idx;
            board_[by][bx].flash = 1.0f;
        }
    }

    if (!any_visible) {
        state_ = GameState::GameOver;
        save_high_score();
        emit_sfx(SfxEvent::GameOver);
        return;
    }

    // Check completed lines
    clearing_rows_.clear();
    for (int r = 0; r < ROWS; ++r) {
        bool full = true;
        for (int c = 0; c < COLS; ++c) {
            if (board_[r][c].type < 0) {
                full = false;
                break;
            }
        }
        if (full) clearing_rows_.push_back(r);
    }

    can_hold_ = true;

    if (!clearing_rows_.empty()) {
        clear_timer_ = 0.0;
        state_ = GameState::LineClear;

        // Spawn burst particles along cleared rows
        for (int r : clearing_rows_) {
            for (int c = 0; c < COLS; ++c) {
                add_particles(c + 0.5, r + 0.5, 4, board_[r][c].type, 9.0);
            }
        }

        if (clearing_rows_.size() == 4) {
            trigger_shake(0.35, 0.22);
            emit_sfx(SfxEvent::Tetris);
        } else {
            trigger_shake(0.16, 0.12);
            emit_sfx(SfxEvent::LineClear);
        }
    } else {
        combo_ = -1;
        apply_pending_garbage();
        if (state_ != GameState::GameOver) {
            spawn_piece(pop_next_piece());
        }
    }
}

void Game::finish_line_clear() {
    int cleared = static_cast<int>(clearing_rows_.size());

    // Collapse rows from bottom up
    std::array<std::array<Cell, COLS>, ROWS> new_board{};
    int dst = ROWS - 1;
    for (int r = ROWS - 1; r >= 0; --r) {
        if (std::find(clearing_rows_.begin(), clearing_rows_.end(), r) == clearing_rows_.end()) {
            new_board[dst--] = board_[r];
        }
    }
    board_ = new_board;

    // Score calculation (with T-Spin support)
    int base = 0;
    const char* label = "";
    if (last_lock_tspin_) {
        switch (cleared) {
            case 1: base = 800;  label = "T-SPIN SINGLE!"; break;
            case 2: base = 1200; label = "T-SPIN DOUBLE!"; break;
            case 3: base = 1600; label = "T-SPIN TRIPLE!"; break;
            default: break;
        }
    } else {
        switch (cleared) {
            case 1: base = 100; label = "SINGLE"; break;
            case 2: base = 300; label = "DOUBLE"; break;
            case 3: base = 500; label = "TRIPLE"; break;
            case 4: base = 800; label = "TETRIS!"; break;
            default: break;
        }
    }

    bool is_difficult = (cleared == 4) || last_lock_tspin_;
    int pts = base * level_;
    std::string popup_label = label;
    if (is_difficult && b2b_) {
        pts = (pts * 3) / 2;
        if (cleared == 4 && !last_lock_tspin_) popup_label = "B2B TETRIS!";
        else if (last_lock_tspin_) popup_label = std::string("B2B ") + label;
        unlock_achievement(4); // B2B Streak
    }
    b2b_ = is_difficult;

    combo_++;
    if (combo_ > max_combo_) max_combo_ = combo_;
    total_lines_ += cleared;
    if (cleared == 4 && !last_lock_tspin_) total_tetrises_++;
    if (last_lock_tspin_) total_tspins_++;

    unlock_achievement(0); // First Clear
    if (cleared == 4) unlock_achievement(1); // Four-Line Pro
    if (last_lock_tspin_) unlock_achievement(2); // T-Spin Wizard
    if (combo_ >= 4) unlock_achievement(3); // Combo Chain
    if (total_lines_ >= 100) unlock_achievement(6); // Line Centurion

    if (combo_ > 0) {
        pts += 50 * combo_ * level_;
    }

    score_ += pts;
    if (score_ >= 10000) unlock_achievement(5); // 10K Club
    if (solo_mode_ == SoloMode::Marathon && score_ > high_score_) {
        high_score_ = score_;
        new_record_ = true;
    } else if (solo_mode_ == SoloMode::Ultra2m && score_ > best_ultra_score_) {
        best_ultra_score_ = score_;
        new_record_ = true;
    }
    save_high_score();

    double popup_y = clearing_rows_.front() - 0.5;
    add_popup(popup_label + " +" + std::to_string(pts), COLS * 0.5, popup_y, is_difficult);
    if (combo_ > 0) {
        add_popup("COMBO x" + std::to_string(combo_), COLS * 0.5, popup_y + 1.1, false);
    }

    int old_level = level_;
    lines_ += cleared;
    level_ = std::max(start_level_, 1 + (lines_ / 10));
    if (level_ > old_level) {
        emit_sfx(SfxEvent::LevelUp);
        add_popup("LEVEL " + std::to_string(level_) + "!", COLS * 0.5, 8.0, true);
    }

    if (solo_mode_ == SoloMode::Invisible) {
        for (int r = VISIBLE_START; r < ROWS; ++r) {
            for (int c = 0; c < COLS; ++c) {
                if (board_[r][c].type >= 0) board_[r][c].flash = 0.55f;
            }
        }
    }

    if (solo_mode_ == SoloMode::Sprint40 && lines_ >= 40) {
        solo_cleared_ = true;
        if (best_sprint_time_ <= 0.0 || mode_timer_ < best_sprint_time_) {
            best_sprint_time_ = mode_timer_;
            new_record_ = true;
        }
        clearing_rows_.clear();
        state_ = GameState::GameOver;
        unlock_achievement(7); // Sprint Finisher
        save_high_score();
        emit_sfx(SfxEvent::Tetris);
        return;
    }

    // Outgoing garbage for LAN versus/coop
    int sent = 0;
    if (last_lock_tspin_) {
        sent = cleared * 2;
    } else if (cleared == 2) sent = 1;
    else if (cleared == 3) sent = 2;
    else if (cleared == 4) sent = 4;
    if (is_difficult && b2b_) sent += 1;
    if (combo_ >= 2) sent += 1;
    if (sent > 0) {
        if (pending_garbage_ > 0) {
            // Cancel incoming garbage first (classic versus counter!)
            int cancel = std::min(pending_garbage_, sent);
            pending_garbage_ -= cancel;
            sent -= cancel;
        }
        outgoing_garbage_ += sent;
    }

    clearing_rows_.clear();
    state_ = GameState::Playing;
    apply_pending_garbage();
    if (state_ != GameState::GameOver) {
        spawn_piece(pop_next_piece());
    }
}

void Game::queue_garbage(int count) {
    if (count <= 0) return;
    if (state_ == GameState::Playing || state_ == GameState::LineClear || state_ == GameState::Paused) {
        pending_garbage_ = std::min(20, pending_garbage_ + count);
        add_popup("+" + std::to_string(count) + " INCOMING!", COLS * 0.5, 4.0, true);
        trigger_shake(0.18, 0.12);
    }
}

int Game::consume_outgoing_garbage() {
    int out = outgoing_garbage_;
    outgoing_garbage_ = 0;
    return out;
}

void Game::apply_pending_garbage() {
    if (pending_garbage_ <= 0) return;
    int count = std::min(pending_garbage_, ROWS - 1);
    pending_garbage_ -= count;

    // Check if top rows have blocks that would be pushed off
    for (int r = 0; r < count; ++r) {
        for (int c = 0; c < COLS; ++c) {
            if (board_[r][c].type >= 0) {
                state_ = GameState::GameOver;
                save_high_score();
                emit_sfx(SfxEvent::GameOver);
                return;
            }
        }
    }

    // Shift existing rows up
    for (int r = 0; r < ROWS - count; ++r) {
        board_[r] = board_[r + count];
    }

    // Fill bottom `count` rows with garbage (1 random gap per batch)
    std::uniform_int_distribution<int> gap_dist(0, COLS - 1);
    int gap_col = gap_dist(rng_);
    for (int r = ROWS - count; r < ROWS; ++r) {
        for (int c = 0; c < COLS; ++c) {
            board_[r][c].type = (c == gap_col) ? -1 : 7;
            board_[r][c].flash = (c == gap_col) ? 0.0f : 0.6f;
        }
    }
}

std::string Game::serialize_visible_board() const {
    std::string out;
    out.reserve(200);
    for (int r = VISIBLE_START; r < ROWS; ++r) {
        for (int c = 0; c < COLS; ++c) {
            int t = board_[r][c].type;
            out.push_back(t >= 0 ? static_cast<char>('0' + t) : '.');
        }
    }
    return out;
}

double Game::clear_progress() const {
    if (state_ != GameState::LineClear) return 0.0;
    return std::min(1.0, clear_timer_ / CLEAR_DURATION);
}

void Game::add_particles(double cx, double cy, int count, int color_idx, double speed) {
    std::uniform_real_distribution<double> ang_dist(0.0, 6.2831853);
    std::uniform_real_distribution<double> spd_dist(0.35, 1.0);
    std::uniform_real_distribution<double> life_dist(0.25, 0.55);
    for (int i = 0; i < count; ++i) {
        double a = ang_dist(rng_);
        double s = speed * spd_dist(rng_);
        double l = life_dist(rng_);
        particles_.push_back({cx, cy, std::cos(a) * s, std::sin(a) * s - 2.5, l, l, 0.16, color_idx});
    }
}

void Game::add_popup(const std::string& text, double x, double y, bool highlight) {
    popups_.push_back({text, x, y, -2.2, 0.95, 0.95, highlight});
}

void Game::trigger_shake(double mag, double dur) {
    if (!shake_enabled_) return;
    shake_mag_ = std::max(shake_mag_, mag);
    shake_timer_ = std::max(shake_timer_, dur);
}

double Game::shake_offset_x() const {
    if (shake_timer_ <= 0.0) return 0.0;
    return std::sin(shake_timer_ * 95.0) * shake_mag_ * (shake_timer_ / 0.22);
}

double Game::shake_offset_y() const {
    if (shake_timer_ <= 0.0) return 0.0;
    return std::cos(shake_timer_ * 110.0) * shake_mag_ * (shake_timer_ / 0.22);
}

std::vector<SfxEvent> Game::consume_sfx() {
    auto out = std::move(sfx_queue_);
    sfx_queue_.clear();
    return out;
}

std::string Game::highscore_path() const {
#ifdef _WIN32
    const char* appdata = std::getenv("APPDATA");
    std::string base = (appdata && appdata[0] != '\0') ? appdata : ".";
    return base + "\\tetriboy\\highscore.dat";
#else
    const char* xdg = std::getenv("XDG_DATA_HOME");
    std::string base;
    if (xdg && xdg[0] != '\0') {
        base = xdg;
    } else {
        const char* home = std::getenv("HOME");
        base = std::string(home ? home : ".") + "/.local/share";
    }
    return base + "/tetriboy/highscore.dat";
#endif
}

void Game::unlock_achievement(int id) {
    if (id < 0 || id >= 10) return;
    uint32_t bit = (1u << id);
    if ((achievements_mask_ & bit) == 0) {
        achievements_mask_ |= bit;
        toast_id_ = id;
        toast_timer_ = 3.2;
        emit_sfx(SfxEvent::LevelUp);
        save_high_score();
    }
}

int Game::unlocked_achievement_count() const {
    int cnt = 0;
    for (int i = 0; i < 10; ++i) {
        if (achievements_mask_ & (1u << i)) cnt++;
    }
    return cnt;
}

void Game::reset_achievements() {
    achievements_mask_ = 0;
    toast_id_ = -1;
    toast_timer_ = 0.0;
    save_high_score();
    emit_sfx(SfxEvent::GameOver);
}

void Game::load_high_score() {
    std::ifstream in(highscore_path());
    if (in) {
        in >> high_score_;
        if (in >> best_sprint_time_) {}
        if (in >> best_ultra_score_) {}
        if (in >> best_survival_time_) {}
        if (in >> games_played_) {}
        if (in >> total_lines_) {}
        if (in >> total_tetrises_) {}
        if (in >> total_tspins_) {}
        if (in >> max_combo_) {}
        if (in >> total_wins_) {}
        if (in >> achievements_mask_) {}
    }
}

void Game::save_high_score() {
    std::string path = highscore_path();
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(path).parent_path(), ec);
    std::ofstream out(path);
    if (out) {
        out << high_score_ << " " << best_sprint_time_ << " "
            << best_ultra_score_ << " " << best_survival_time_ << " "
            << games_played_ << " " << total_lines_ << " "
            << total_tetrises_ << " " << total_tspins_ << " "
            << max_combo_ << " " << total_wins_ << " "
            << achievements_mask_;
    }
}
