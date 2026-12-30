#pragma once
#include <array>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

enum class PieceType : int {
    I = 0, O = 1, T = 2, S = 3, Z = 4, J = 5, L = 6, None = -1
};

enum class GameState {
    Title,
    Playing,
    Paused,
    LineClear,
    GameOver
};

enum class SoloMode {
    Marathon = 0,
    Sprint40 = 1,
    Ultra2m = 2,
    Survival = 3,
    Invisible = 4,
    Zen = 5
};

enum class SfxEvent {
    Move,
    Rotate,
    SoftDrop,
    HardDrop,
    Hold,
    LineClear,
    Tetris,
    LevelUp,
    GameOver
};

struct Cell {
    int type = -1; // -1 = empty, 0..6 = PieceType
    float flash = 0.0f;
};

struct ActivePiece {
    PieceType type = PieceType::None;
    int rot = 0; // 0..3
    int x = 3;
    int y = 0;
};

struct Particle {
    double x, y;     // in board cell coordinates
    double vx, vy;
    double life;
    double max_life;
    double size;
    int color_idx;
};

struct FloatingText {
    std::string text;
    double x, y;     // in board cell coordinates
    double vy;
    double life;
    double max_life;
    bool highlight;
};

class Game {
public:
    static constexpr int COLS = 10;
    static constexpr int ROWS = 22;        // 2 hidden + 20 visible
    static constexpr int VISIBLE_START = 2;

    Game();

    void start_new_game(SoloMode mode = SoloMode::Marathon);
    void toggle_pause();
    void set_paused(bool paused);
    void return_to_title();
    void end_match_win();
    void update(double dt);

    SoloMode solo_mode() const { return solo_mode_; }
    double mode_timer() const { return mode_timer_; }
    bool solo_cleared() const { return solo_cleared_; }

    void set_start_level(int lvl);
    int start_level() const { return start_level_; }
    void set_shake_enabled(bool en) { shake_enabled_ = en; }
    bool shake_enabled() const { return shake_enabled_; }

    // Player actions
    bool move_left();
    bool move_right();
    bool soft_drop();
    void hard_drop();
    bool rotate_cw();
    bool rotate_ccw();
    bool hold_piece();

    // Queries
    GameState state() const { return state_; }
    const std::array<std::array<Cell, COLS>, ROWS>& board() const { return board_; }
    const ActivePiece& active() const { return active_; }
    int ghost_y() const;
    PieceType hold_type() const { return hold_; }
    bool can_hold() const { return can_hold_; }
    std::array<PieceType, 3> next_pieces() const;

    int score() const { return score_; }
    int high_score() const { return high_score_; }
    double best_sprint_time() const { return best_sprint_time_; }
    int best_ultra_score() const { return best_ultra_score_; }
    double best_survival_time() const { return best_survival_time_; }
    bool new_record() const { return new_record_; }
    int games_played() const { return games_played_; }
    int total_lines() const { return total_lines_; }
    int total_tetrises() const { return total_tetrises_; }
    int total_tspins() const { return total_tspins_; }
    int max_combo() const { return max_combo_; }
    int total_wins() const { return total_wins_; }
    uint32_t achievements_mask() const { return achievements_mask_; }
    int unlocked_achievement_count() const;
    void reset_achievements();
    int active_toast_id() const { return toast_id_; }
    double active_toast_timer() const { return toast_timer_; }
    int lines() const { return lines_; }
    int level() const { return level_; }
    int combo() const { return combo_; }
    bool back_to_back() const { return b2b_; }
    double pps() const { return match_elapsed_ > 0.5 ? (pieces_locked_ / match_elapsed_) : 0.0; }
    double lpm() const { return match_elapsed_ > 0.5 ? (lines_ * 60.0 / match_elapsed_) : 0.0; }

    const std::vector<int>& clearing_rows() const { return clearing_rows_; }
    double clear_progress() const; // 0.0 -> 1.0 during LineClear
    const std::vector<Particle>& particles() const { return particles_; }
    const std::vector<FloatingText>& popups() const { return popups_; }
    double shake_offset_x() const;
    double shake_offset_y() const;

    // Multiplayer garbage & board sync
    void queue_garbage(int count);
    int pending_garbage() const { return pending_garbage_; }
    int consume_outgoing_garbage();
    std::string serialize_visible_board() const;

    // Shape helper: returns 4 (dx, dy) offsets inside 4x4/3x3 bounding box
    static std::array<std::pair<int, int>, 4> piece_cells(PieceType type, int rot);

    // Pending SFX events consumed by audio system each frame
    std::vector<SfxEvent> consume_sfx();

private:
    GameState state_ = GameState::Title;
    SoloMode solo_mode_ = SoloMode::Marathon;
    double mode_timer_ = 0.0;
    double survival_timer_ = 0.0;
    bool solo_cleared_ = false;
    std::array<std::array<Cell, COLS>, ROWS> board_{};
    ActivePiece active_{};
    PieceType hold_ = PieceType::None;
    bool can_hold_ = true;

    std::vector<PieceType> bag_;
    std::vector<PieceType> queue_;
    std::mt19937 rng_;

    int score_ = 0;
    int high_score_ = 0;
    double best_sprint_time_ = 0.0;
    int best_ultra_score_ = 0;
    double best_survival_time_ = 0.0;
    bool new_record_ = false;
    int games_played_ = 0;
    int total_lines_ = 0;
    int total_tetrises_ = 0;
    int total_tspins_ = 0;
    int max_combo_ = 0;
    int total_wins_ = 0;
    uint32_t achievements_mask_ = 0;
    int toast_id_ = -1;
    double toast_timer_ = 0.0;
    int lines_ = 0;
    int level_ = 1;
    int start_level_ = 1;
    bool shake_enabled_ = true;
    int combo_ = -1;
    bool b2b_ = false;
    bool last_was_rotate_ = false;
    bool last_lock_tspin_ = false;
    int pieces_locked_ = 0;
    double match_elapsed_ = 0.0;
    int pending_garbage_ = 0;
    int outgoing_garbage_ = 0;

    double fall_timer_ = 0.0;
    double lock_timer_ = 0.0;
    int lock_resets_ = 0;
    static constexpr double LOCK_DELAY = 0.50;
    static constexpr int MAX_LOCK_RESETS = 15;

    std::vector<int> clearing_rows_;
    double clear_timer_ = 0.0;
    static constexpr double CLEAR_DURATION = 0.22;

    std::vector<Particle> particles_;
    std::vector<FloatingText> popups_;
    double shake_timer_ = 0.0;
    double shake_mag_ = 0.0;

    std::vector<SfxEvent> sfx_queue_;

    void refill_queue();
    PieceType pop_next_piece();
    bool spawn_piece(PieceType type);
    bool collides(PieceType type, int rot, int x, int y) const;
    bool is_grounded() const;
    bool try_rotate(int dir);
    void lock_piece();
    void finish_line_clear();
    void apply_pending_garbage();
    double gravity_interval() const;
    void add_particles(double cx, double cy, int count, int color_idx, double speed);
    void add_popup(const std::string& text, double x, double y, bool highlight);
    void trigger_shake(double mag, double dur);
    void unlock_achievement(int id);
    void emit_sfx(SfxEvent ev) { sfx_queue_.push_back(ev); }

    std::string highscore_path() const;
    void load_high_score();
    void save_high_score();
};
