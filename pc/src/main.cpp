#include "audio.hpp"
#include "cpu.hpp"
#include "game.hpp"
#include "network.hpp"
#include "renderer.hpp"
#include "settings.hpp"
#include "themes.hpp"

#define SDL_MAIN_HANDLED
#include <SDL2/SDL.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <mutex>
#include <thread>

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_TIMER | SDL_INIT_GAMECONTROLLER) != 0) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    std::array<SDL_GameController*, 2> controllers{nullptr, nullptr};
    auto open_controller = [&](int device_idx) {
        if (!SDL_IsGameController(device_idx)) return;
        for (auto& c : controllers) {
            if (!c) {
                c = SDL_GameControllerOpen(device_idx);
                return;
            }
        }
    };
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        open_controller(i);
    }

    int win_w = 960;
    int win_h = 740;
    SDL_Window* window = SDL_CreateWindow(
        "TETRIBOY NEO",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        win_w,
        win_h,
        SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI
    );
    if (!window) {
        std::fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    SDL_SetWindowMinimumSize(window, 640, 500);

    SDL_Renderer* sdl_renderer = SDL_CreateRenderer(
        window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC
    );
    if (!sdl_renderer) {
        sdl_renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    }

    int draw_w = win_w;
    int draw_h = win_h;
    SDL_GetRendererOutputSize(sdl_renderer, &draw_w, &draw_h);

    Renderer renderer(sdl_renderer, draw_w, draw_h);
    Game game;
    Game cpu_game;
    CpuPlayer cpu;
    AudioEngine audio;
    audio.init();
    NetworkManager net;

    AppSettings saved;
    load_settings(saved, static_cast<int>(THEMES.size()));

    int theme_idx = saved.theme_idx;
    bool show_ghost = saved.show_ghost;
    int main_cursor = 0;
    bool cpu_menu_open = false;
    int cpu_menu_cursor = saved.cpu_diff_idx;
    bool solo_menu_open = false;
    int solo_menu_cursor = 0;
    SoloMode selected_solo_mode = SoloMode::Marathon;
    bool vs_cpu = false;
    bool local_2p = false;
    Game game2;
    int cpu_diff_idx = saved.cpu_diff_idx;
    OpponentState cpu_opp{};
    bool options_open = false;
    int options_cursor = 0;
    bool about_open = false;
    int about_cursor = 0;
    bool stats_open = false;
    int stats_cursor = 0;
    bool achievements_open = false;
    int ach_cursor = 1;
    int ach_reset_stage = 0;
    constexpr int OPTIONS_COUNT = 12;

    std::mutex update_mtx;
    std::string update_tag;
    std::thread([&]() {
        const char* cmd = "curl -s --max-time 4 -H \"User-Agent: TetriboyNeo\" https://api.github.com/repos/darkside281/Tetriboy/releases/latest";
#ifdef _WIN32
        FILE* fp = _popen(cmd, "r");
#else
        FILE* fp = popen(cmd, "r");
#endif
        if (!fp) return;
        std::string body;
        char buf[512];
        while (std::fgets(buf, sizeof(buf), fp)) body += buf;
#ifdef _WIN32
        _pclose(fp);
#else
        pclose(fp);
#endif
        auto pos = body.find("\"tag_name\"");
        if (pos == std::string::npos) return;
        auto q1 = body.find('"', pos + 10);
        if (q1 == std::string::npos) return;
        auto q2 = body.find('"', q1 + 1);
        if (q2 == std::string::npos) return;
        std::string tag = body.substr(q1 + 1, q2 - q1 - 1);
        if (!tag.empty() && tag != "v1.0.2") {
            std::lock_guard<std::mutex> lk(update_mtx);
            update_tag = tag;
        }
    }).detach();

    bool lan_open = false;
    int lan_cursor = 0;
    bool lan_editing_ip = false;
    std::string lan_ip = saved.lan_ip;
    constexpr int LAN_COUNT = 5;
    double net_sync_timer = 0.0;
    GameState prev_game_state = game.state();
    NetStatus prev_net_status = net.status();

    bool rumble_enabled = saved.rumble_enabled;
    bool swap_rotate = saved.swap_rotate;
    bool up_hard_drop = saved.up_hard_drop;
    bool fullscreen = saved.fullscreen;
    bool wide_screen = saved.wide_screen;
    audio.set_sfx_enabled(saved.sfx_enabled);
    audio.set_bgm_mode(static_cast<BgmMode>(saved.bgm_mode));
    game.set_start_level(saved.start_level);
    game.set_shake_enabled(saved.shake_enabled);
    if (fullscreen) {
        SDL_SetWindowFullscreen(window, SDL_WINDOW_FULLSCREEN_DESKTOP);
        SDL_GetRendererOutputSize(sdl_renderer, &draw_w, &draw_h);
        renderer.resize(draw_w, draw_h);
    }
    bool running = true;
    int stick_dir_x = 0;
    int stick_dir_y = 0;

    // DAS / ARR input state (P1)
    bool left_held = false;
    bool right_held = false;
    bool down_held = false;
    int horiz_dir = 0; // -1 left, 1 right, 0 none
    double das_timer = 0.0;
    double arr_timer = 0.0;
    double soft_timer = 0.0;

    // DAS / ARR input state (P2 for local 2P)
    bool p2_left_held = false;
    bool p2_right_held = false;
    bool p2_down_held = false;
    int p2_horiz_dir = 0;
    double p2_das_timer = 0.0;
    double p2_arr_timer = 0.0;
    double p2_soft_timer = 0.0;
    int p2_stick_dir_x = 0;
    int p2_stick_dir_y = 0;

    constexpr double DAS_DELAY = 0.145;
    constexpr double ARR_RATE = 0.032;
    constexpr double SOFT_RATE = 0.038;

    Uint64 prev_ticks = SDL_GetPerformanceCounter();
    const double freq = static_cast<double>(SDL_GetPerformanceFrequency());
    double total_time = 0.0;

    auto persist_settings = [&]() {
        save_settings(AppSettings{
            theme_idx,
            show_ghost,
            audio.sfx_enabled(),
            static_cast<int>(audio.bgm_mode()),
            game.start_level(),
            game.shake_enabled(),
            rumble_enabled,
            swap_rotate,
            up_hard_drop,
            fullscreen,
            wide_screen,
            cpu_diff_idx,
            lan_ip
        });
    };

    auto trigger_rumble = [&](SDL_GameController* c, Uint16 lo, Uint16 hi, Uint32 ms) {
        if (rumble_enabled && c) {
            SDL_GameControllerRumble(c, lo, hi, ms);
        }
    };

    auto controller_slot = [&](SDL_JoystickID jid) -> int {
        for (int i = 0; i < 2; ++i) {
            if (controllers[i] && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(controllers[i])) == jid) {
                return i;
            }
        }
        return -1;
    };

    auto target_for_controller = [&](int slot) -> int {
        if (local_2p) {
            if (controllers[1] != nullptr) return (slot == 1) ? 2 : 1;
            return 2; // 1 controller -> P2, keyboard -> P1
        }
        return 1;
    };

    auto do_rotate_cw = [&](Game& g) {
        if (swap_rotate) g.rotate_ccw();
        else g.rotate_cw();
    };
    auto do_rotate_ccw = [&](Game& g) {
        if (swap_rotate) g.rotate_cw();
        else g.rotate_ccw();
    };

    while (running) {
        Uint64 now = SDL_GetPerformanceCounter();
        double dt = static_cast<double>(now - prev_ticks) / freq;
        prev_ticks = now;
        dt = std::min(dt, 0.05);
        total_time += dt;

        auto toggle_fullscreen = [&]() {
            fullscreen = !fullscreen;
            SDL_SetWindowFullscreen(window, fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
            SDL_GetRendererOutputSize(sdl_renderer, &draw_w, &draw_h);
            renderer.resize(draw_w, draw_h);
            persist_settings();
        };

        auto start_match = [&](bool with_cpu, bool is_local_2p = false) {
            vs_cpu = with_cpu;
            local_2p = is_local_2p;
            net.reset_opponent_state();
            cpu_opp = OpponentState{};
            game.start_new_game((with_cpu || is_local_2p) ? SoloMode::Marathon : selected_solo_mode);
            if (local_2p) {
                game2.set_start_level(game.start_level());
                game2.set_shake_enabled(game.shake_enabled());
                game2.start_new_game(SoloMode::Marathon);
                p2_left_held = p2_right_held = p2_down_held = false;
                p2_horiz_dir = 0;
                p2_das_timer = p2_arr_timer = p2_soft_timer = 0.0;
            } else if (vs_cpu) {
                auto diff = static_cast<CpuDifficulty>(cpu_diff_idx);
                cpu_game.set_start_level(game.start_level());
                cpu_game.start_new_game();
                cpu.reset(diff);
            } else if (net.status() == NetStatus::Connected) {
                net.send_start();
            }
        };

        auto adjust_option = [&](int delta) {
            switch (options_cursor) {
                case 0: {
                    int n = static_cast<int>(THEMES.size());
                    theme_idx = (theme_idx + delta + n) % n;
                    break;
                }
                case 1:
                    show_ghost = !show_ghost;
                    break;
                case 2:
                    audio.set_sfx_enabled(!audio.sfx_enabled());
                    break;
                case 3: {
                    int m = (static_cast<int>(audio.bgm_mode()) + delta + 6) % 6;
                    if (m == 4 && !audio.has_piano()) m = (m + delta + 6) % 6;
                    audio.set_bgm_mode(static_cast<BgmMode>(m));
                    break;
                }
                case 4:
                    game.set_start_level(game.start_level() + delta);
                    break;
                case 5:
                    game.set_shake_enabled(!game.shake_enabled());
                    break;
                case 6:
                    rumble_enabled = !rumble_enabled;
                    break;
                case 7:
                    swap_rotate = !swap_rotate;
                    break;
                case 8:
                    up_hard_drop = !up_hard_drop;
                    break;
                case 9:
                    toggle_fullscreen();
                    break;
                case 10:
                    wide_screen = !wide_screen;
                    break;
                case 11:
                    options_open = false;
                    break;
                default: break;
            }
            persist_settings();
        };

        auto to_draw_coords = [&](int wx, int wy) {
            int cur_win_w = 1, cur_win_h = 1;
            SDL_GetWindowSize(window, &cur_win_w, &cur_win_h);
            double sx = static_cast<double>(draw_w) / std::max(1, cur_win_w);
            double sy = static_cast<double>(draw_h) / std::max(1, cur_win_h);
            return std::make_pair(wx * sx, wy * sy);
        };

        auto handle_menu_nav = [&](int dx, int dy, bool confirm, bool back) {
            if (options_open) {
                if (back) {
                    options_open = false;
                    audio.play_sfx(SfxEvent::Move);
                } else if (dy != 0) {
                    options_cursor = (options_cursor + (dy > 0 ? 1 : -1) + OPTIONS_COUNT) % OPTIONS_COUNT;
                    audio.play_sfx(SfxEvent::Move);
                } else if (dx != 0) {
                    adjust_option(dx > 0 ? 1 : -1);
                    audio.play_sfx(SfxEvent::Rotate);
                } else if (confirm) {
                    adjust_option(1);
                    audio.play_sfx(SfxEvent::Rotate);
                }
                return true;
            }
            if (lan_open && !lan_editing_ip) {
                if (back) {
                    lan_open = false;
                    audio.play_sfx(SfxEvent::Move);
                } else if (dy != 0) {
                    lan_cursor = (lan_cursor + (dy > 0 ? 1 : -1) + LAN_COUNT) % LAN_COUNT;
                    audio.play_sfx(SfxEvent::Move);
                } else if (confirm) {
                    if (lan_cursor == 0) {
                        net.host(7890);
                        audio.play_sfx(SfxEvent::Rotate);
                    } else if (lan_cursor == 1) {
                        lan_editing_ip = true;
                        SDL_StartTextInput();
                        audio.play_sfx(SfxEvent::Move);
                    } else if (lan_cursor == 2) {
                        if (net.join(lan_ip, 7890)) {
                            lan_open = false;
                            net.reset_opponent_state();
                            game.start_new_game();
                            net.send_start();
                        }
                        audio.play_sfx(SfxEvent::Rotate);
                    } else if (lan_cursor == 3) {
                        net.disconnect();
                        audio.play_sfx(SfxEvent::Move);
                    } else if (lan_cursor == 4) {
                        lan_open = false;
                        audio.play_sfx(SfxEvent::Move);
                    }
                }
                return true;
            }
            if (solo_menu_open) {
                if (back) {
                    solo_menu_open = false;
                    audio.play_sfx(SfxEvent::Move);
                } else if (dy != 0) {
                    solo_menu_cursor = (solo_menu_cursor + (dy > 0 ? 1 : 6)) % 7;
                    audio.play_sfx(SfxEvent::Move);
                } else if (confirm) {
                    if (solo_menu_cursor < 6) {
                        selected_solo_mode = static_cast<SoloMode>(solo_menu_cursor);
                        solo_menu_open = false;
                        start_match(false);
                        audio.play_sfx(SfxEvent::Rotate);
                    } else {
                        solo_menu_open = false;
                        audio.play_sfx(SfxEvent::Move);
                    }
                }
                return true;
            }
            if (cpu_menu_open) {
                if (back) {
                    cpu_menu_open = false;
                    audio.play_sfx(SfxEvent::Move);
                } else if (dy != 0) {
                    cpu_menu_cursor = (cpu_menu_cursor + (dy > 0 ? 1 : 3)) % 4;
                    audio.play_sfx(SfxEvent::Move);
                } else if (confirm) {
                    if (cpu_menu_cursor < 3) {
                        cpu_diff_idx = cpu_menu_cursor;
                        cpu_menu_open = false;
                        start_match(true);
                        audio.play_sfx(SfxEvent::Rotate);
                    } else {
                        cpu_menu_open = false;
                        audio.play_sfx(SfxEvent::Move);
                    }
                }
                return true;
            }
            if (achievements_open) {
                if (back) {
                    achievements_open = false;
                    ach_reset_stage = 0;
                    stats_open = true;
                    audio.play_sfx(SfxEvent::Move);
                } else if (dy != 0) {
                    ach_cursor = (ach_cursor + 1) % 2;
                    audio.play_sfx(SfxEvent::Move);
                } else if (confirm) {
                    if (ach_cursor == 0) {
                        if (ach_reset_stage < 3) {
                            ach_reset_stage++;
                            audio.play_sfx(SfxEvent::Move);
                        } else {
                            game.reset_achievements();
                            ach_reset_stage = 0;
                            ach_cursor = 1;
                        }
                    } else {
                        achievements_open = false;
                        ach_reset_stage = 0;
                        stats_open = true;
                        audio.play_sfx(SfxEvent::Move);
                    }
                }
                return true;
            }
            if (stats_open) {
                if (back) {
                    stats_open = false;
                    audio.play_sfx(SfxEvent::Move);
                } else if (dy != 0) {
                    stats_cursor = (stats_cursor + 1) % 2;
                    audio.play_sfx(SfxEvent::Move);
                } else if (confirm) {
                    if (stats_cursor == 0) {
                        stats_open = false;
                        achievements_open = true;
                        ach_cursor = 1;
                        ach_reset_stage = 0;
                        audio.play_sfx(SfxEvent::Rotate);
                    } else {
                        stats_open = false;
                        audio.play_sfx(SfxEvent::Move);
                    }
                }
                return true;
            }
            if (about_open) {
                if (back) {
                    about_open = false;
                    audio.play_sfx(SfxEvent::Move);
                } else if (dy != 0) {
                    about_cursor = (about_cursor + 1) % 2;
                    audio.play_sfx(SfxEvent::Move);
                } else if (confirm) {
                    if (about_cursor == 0) {
                        SDL_OpenURL("https://github.com/darkside281/Tetriboy");
                        audio.play_sfx(SfxEvent::Rotate);
                    } else {
                        about_open = false;
                        audio.play_sfx(SfxEvent::Move);
                    }
                }
                return true;
            }
            if (game.state() == GameState::Title) {
                if (dy != 0) {
                    main_cursor = (main_cursor + (dy > 0 ? 1 : 7)) % 8;
                    audio.play_sfx(SfxEvent::Move);
                } else if (confirm) {
                    if (main_cursor == 0) {
                        solo_menu_open = true;
                        solo_menu_cursor = static_cast<int>(selected_solo_mode);
                        audio.play_sfx(SfxEvent::Move);
                    } else if (main_cursor == 1) {
                        start_match(false, true);
                        audio.play_sfx(SfxEvent::Rotate);
                    } else if (main_cursor == 2) {
                        cpu_menu_open = true;
                        cpu_menu_cursor = cpu_diff_idx;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (main_cursor == 3) {
                        lan_open = true;
                        lan_cursor = 0;
                        lan_editing_ip = false;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (main_cursor == 4) {
                        stats_open = true;
                        stats_cursor = 0;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (main_cursor == 5) {
                        options_open = true;
                        options_cursor = 0;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (main_cursor == 6) {
                        about_open = true;
                        about_cursor = 0;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (main_cursor == 7) {
                        running = false;
                    }
                }
                return true;
            }
            if (game.state() == GameState::Paused) {
                if (back) {
                    game.toggle_pause();
                    audio.play_sfx(SfxEvent::Move);
                } else if (dy != 0) {
                    main_cursor = (main_cursor + (dy > 0 ? 1 : 4)) % 5;
                    audio.play_sfx(SfxEvent::Move);
                } else if (confirm) {
                    if (main_cursor == 0) {
                        game.toggle_pause();
                        audio.play_sfx(SfxEvent::Move);
                    } else if (main_cursor == 1) {
                        options_open = true;
                        options_cursor = 0;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (main_cursor == 2) {
                        start_match(vs_cpu, local_2p);
                        audio.play_sfx(SfxEvent::Rotate);
                    } else if (main_cursor == 3) {
                        vs_cpu = false;
                        local_2p = false;
                        if (net.status() == NetStatus::Connected) net.send_quit();
                        net.disconnect();
                        game.return_to_title();
                        main_cursor = 0;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (main_cursor == 4) {
                        if (net.status() == NetStatus::Connected) net.send_quit();
                        running = false;
                    }
                }
                return true;
            }
            if (game.state() == GameState::GameOver) {
                if (dy != 0) {
                    main_cursor = (main_cursor + (dy > 0 ? 1 : 2)) % 3;
                    audio.play_sfx(SfxEvent::Move);
                } else if (confirm) {
                    if (main_cursor == 0) {
                        start_match(vs_cpu, local_2p);
                        audio.play_sfx(SfxEvent::Rotate);
                    } else if (main_cursor == 1) {
                        vs_cpu = false;
                        local_2p = false;
                        if (net.status() == NetStatus::Connected) net.send_quit();
                        net.disconnect();
                        game.return_to_title();
                        main_cursor = 0;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (main_cursor == 2) {
                        if (net.status() == NetStatus::Connected) net.send_quit();
                        running = false;
                    }
                }
                return true;
            }
            return false;
        };

        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) {
                running = false;
            } else if (ev.type == SDL_CONTROLLERDEVICEADDED) {
                open_controller(ev.cdevice.which);
            } else if (ev.type == SDL_CONTROLLERDEVICEREMOVED) {
                int slot = controller_slot(ev.cdevice.which);
                if (slot >= 0) {
                    SDL_GameControllerClose(controllers[slot]);
                    controllers[slot] = nullptr;
                }
            } else if (ev.type == SDL_CONTROLLERBUTTONDOWN) {
                Uint8 btn = ev.cbutton.button;
                int slot = controller_slot(ev.cbutton.which);
                if (options_open || lan_open || cpu_menu_open || solo_menu_open || about_open || stats_open || achievements_open || game.state() != GameState::Playing) {
                    if (game.state() == GameState::Paused && !options_open && !lan_open && !cpu_menu_open && !solo_menu_open && !about_open && !stats_open && !achievements_open) {
                        if (btn == SDL_CONTROLLER_BUTTON_START) {
                            game.toggle_pause();
                            audio.play_sfx(SfxEvent::Move);
                            continue;
                        } else if (btn == SDL_CONTROLLER_BUTTON_X) {
                            start_match(vs_cpu, local_2p);
                            audio.play_sfx(SfxEvent::Rotate);
                            continue;
                        } else if (btn == SDL_CONTROLLER_BUTTON_BACK) {
                            options_open = true;
                            options_cursor = 0;
                            audio.play_sfx(SfxEvent::Move);
                            continue;
                        }
                    }
                    if (btn == SDL_CONTROLLER_BUTTON_DPAD_UP) handle_menu_nav(0, -1, false, false);
                    else if (btn == SDL_CONTROLLER_BUTTON_DPAD_DOWN) handle_menu_nav(0, 1, false, false);
                    else if (btn == SDL_CONTROLLER_BUTTON_DPAD_LEFT) handle_menu_nav(-1, 0, false, false);
                    else if (btn == SDL_CONTROLLER_BUTTON_DPAD_RIGHT) handle_menu_nav(1, 0, false, false);
                    else if (btn == SDL_CONTROLLER_BUTTON_A || btn == SDL_CONTROLLER_BUTTON_START) {
                        handle_menu_nav(0, 0, true, false);
                    } else if (btn == SDL_CONTROLLER_BUTTON_B || btn == SDL_CONTROLLER_BUTTON_BACK) {
                        handle_menu_nav(0, 0, false, true);
                    }
                } else {
                    int tgt = target_for_controller(slot);
                    Game& g = (tgt == 2) ? game2 : game;
                    bool& lh = (tgt == 2) ? p2_left_held : left_held;
                    bool& rh = (tgt == 2) ? p2_right_held : right_held;
                    bool& dh = (tgt == 2) ? p2_down_held : down_held;
                    int& hd = (tgt == 2) ? p2_horiz_dir : horiz_dir;
                    double& dt_r = (tgt == 2) ? p2_das_timer : das_timer;
                    double& at_r = (tgt == 2) ? p2_arr_timer : arr_timer;
                    double& st_r = (tgt == 2) ? p2_soft_timer : soft_timer;

                    if (btn == SDL_CONTROLLER_BUTTON_DPAD_LEFT) {
                        lh = true; hd = -1; dt_r = 0.0; at_r = 0.0;
                        g.move_left();
                    } else if (btn == SDL_CONTROLLER_BUTTON_DPAD_RIGHT) {
                        rh = true; hd = 1; dt_r = 0.0; at_r = 0.0;
                        g.move_right();
                    } else if (btn == SDL_CONTROLLER_BUTTON_DPAD_DOWN) {
                        dh = true; st_r = 0.0;
                        g.soft_drop();
                    } else if (btn == SDL_CONTROLLER_BUTTON_DPAD_UP) {
                        g.hard_drop();
                    } else if (btn == SDL_CONTROLLER_BUTTON_A || btn == SDL_CONTROLLER_BUTTON_X) {
                        do_rotate_cw(g);
                    } else if (btn == SDL_CONTROLLER_BUTTON_B) {
                        do_rotate_ccw(g);
                    } else if (btn == SDL_CONTROLLER_BUTTON_Y ||
                               btn == SDL_CONTROLLER_BUTTON_LEFTSHOULDER ||
                               btn == SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) {
                        g.hold_piece();
                    } else if (btn == SDL_CONTROLLER_BUTTON_START) {
                        game.toggle_pause();
                    } else if (btn == SDL_CONTROLLER_BUTTON_BACK) {
                        game.toggle_pause();
                        options_open = true;
                        options_cursor = 0;
                    }
                }
            } else if (ev.type == SDL_CONTROLLERBUTTONUP) {
                Uint8 btn = ev.cbutton.button;
                int slot = controller_slot(ev.cbutton.which);
                int tgt = target_for_controller(slot);
                bool& lh = (tgt == 2) ? p2_left_held : left_held;
                bool& rh = (tgt == 2) ? p2_right_held : right_held;
                bool& dh = (tgt == 2) ? p2_down_held : down_held;
                int& hd = (tgt == 2) ? p2_horiz_dir : horiz_dir;
                double& dt_r = (tgt == 2) ? p2_das_timer : das_timer;

                if (btn == SDL_CONTROLLER_BUTTON_DPAD_LEFT) {
                    lh = false; hd = rh ? 1 : 0; dt_r = 0.0;
                } else if (btn == SDL_CONTROLLER_BUTTON_DPAD_RIGHT) {
                    rh = false; hd = lh ? -1 : 0; dt_r = 0.0;
                } else if (btn == SDL_CONTROLLER_BUTTON_DPAD_DOWN) {
                    dh = false;
                }
            } else if (ev.type == SDL_CONTROLLERAXISMOTION) {
                constexpr int DEADZONE = 12000;
                int slot = controller_slot(ev.caxis.which);
                int tgt = target_for_controller(slot);
                Game& g = (tgt == 2) ? game2 : game;
                int& sx = (tgt == 2) ? p2_stick_dir_x : stick_dir_x;
                int& sy = (tgt == 2) ? p2_stick_dir_y : stick_dir_y;
                int& hd = (tgt == 2) ? p2_horiz_dir : horiz_dir;
                double& dt_r = (tgt == 2) ? p2_das_timer : das_timer;
                double& at_r = (tgt == 2) ? p2_arr_timer : arr_timer;
                bool& dh = (tgt == 2) ? p2_down_held : down_held;
                double& st_r = (tgt == 2) ? p2_soft_timer : soft_timer;

                if (ev.caxis.axis == SDL_CONTROLLER_AXIS_LEFTX) {
                    int nx = (ev.caxis.value < -DEADZONE) ? -1 : (ev.caxis.value > DEADZONE ? 1 : 0);
                    if (nx != sx) {
                        sx = nx;
                        if (options_open || lan_open || cpu_menu_open || solo_menu_open || about_open || stats_open || achievements_open || game.state() != GameState::Playing) {
                            if (nx != 0) handle_menu_nav(nx, 0, false, false);
                        } else {
                            hd = nx;
                            dt_r = 0.0;
                            at_r = 0.0;
                            if (nx < 0) g.move_left();
                            else if (nx > 0) g.move_right();
                        }
                    }
                } else if (ev.caxis.axis == SDL_CONTROLLER_AXIS_LEFTY) {
                    int ny = (ev.caxis.value < -DEADZONE) ? -1 : (ev.caxis.value > DEADZONE ? 1 : 0);
                    if (ny != sy) {
                        sy = ny;
                        if (options_open || lan_open || cpu_menu_open || solo_menu_open || about_open || stats_open || achievements_open || game.state() != GameState::Playing) {
                            if (ny != 0) handle_menu_nav(0, ny, false, false);
                        } else {
                            dh = (ny > 0);
                            st_r = 0.0;
                            if (ny > 0) g.soft_drop();
                        }
                    }
                }
            } else if (ev.type == SDL_WINDOWEVENT) {
                if (ev.window.event == SDL_WINDOWEVENT_SIZE_CHANGED ||
                    ev.window.event == SDL_WINDOWEVENT_RESIZED) {
                    SDL_GetRendererOutputSize(sdl_renderer, &draw_w, &draw_h);
                    renderer.resize(draw_w, draw_h);
                }
            } else if (ev.type == SDL_MOUSEMOTION) {
                auto [mx, my] = to_draw_coords(ev.motion.x, ev.motion.y);
                int row = -1, side = 1;
                if (renderer.hit_test_menu(mx, my, row, side) && row >= 0) {
                    if (options_open) options_cursor = row;
                    else if (lan_open && !lan_editing_ip) lan_cursor = row;
                    else if (cpu_menu_open) cpu_menu_cursor = row;
                    else if (solo_menu_open) solo_menu_cursor = row;
                    else if (about_open) about_cursor = row;
                    else if (stats_open) stats_cursor = row;
                    else if (achievements_open) ach_cursor = row;
                    else if (game.state() == GameState::Title || game.state() == GameState::Paused ||
                             game.state() == GameState::GameOver) {
                        main_cursor = row;
                    }
                }
            } else if (ev.type == SDL_MOUSEBUTTONDOWN && ev.button.button == SDL_BUTTON_LEFT) {
                auto [mx, my] = to_draw_coords(ev.button.x, ev.button.y);
                int row = -1, side = 1;
                bool inside = renderer.hit_test_menu(mx, my, row, side);
                if (options_open) {
                    if (!inside) {
                        options_open = false;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (row >= 0) {
                        options_cursor = row;
                        // For THEME (0), MUSIC (3), and START LEVEL (4), left half decrements and right half increments;
                        // for boolean toggles, clicking anywhere toggles.
                        int delta = (row == 0 || row == 3 || row == 4) ? side : 1;
                        adjust_option(delta);
                        audio.play_sfx(SfxEvent::Rotate);
                    }
                } else if (lan_open) {
                    if (!inside) {
                        lan_open = false;
                        lan_editing_ip = false;
                        SDL_StopTextInput();
                        audio.play_sfx(SfxEvent::Move);
                    } else if (row >= 0) {
                        lan_cursor = row;
                        if (lan_editing_ip && row != 1) {
                            lan_editing_ip = false;
                            SDL_StopTextInput();
                        }
                        if (lan_cursor == 0) {
                            net.host(7890);
                            audio.play_sfx(SfxEvent::Rotate);
                        } else if (lan_cursor == 1) {
                            lan_editing_ip = true;
                            SDL_StartTextInput();
                            audio.play_sfx(SfxEvent::Move);
                        } else if (lan_cursor == 2) {
                            if (net.join(lan_ip, 7890)) {
                                lan_open = false;
                                net.reset_opponent_state();
                                game.start_new_game();
                                net.send_start();
                            }
                            audio.play_sfx(SfxEvent::Rotate);
                        } else if (lan_cursor == 3) {
                            net.disconnect();
                            audio.play_sfx(SfxEvent::Move);
                        } else if (lan_cursor == 4) {
                            lan_open = false;
                            audio.play_sfx(SfxEvent::Move);
                        }
                    }
                } else if (solo_menu_open) {
                    if (!inside) {
                        solo_menu_open = false;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (row >= 0) {
                        solo_menu_cursor = row;
                        if (row < 6) {
                            selected_solo_mode = static_cast<SoloMode>(row);
                            solo_menu_open = false;
                            start_match(false);
                            audio.play_sfx(SfxEvent::Rotate);
                        } else {
                            solo_menu_open = false;
                            audio.play_sfx(SfxEvent::Move);
                        }
                    }
                } else if (cpu_menu_open) {
                    if (!inside) {
                        cpu_menu_open = false;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (row >= 0) {
                        cpu_menu_cursor = row;
                        if (row < 3) {
                            cpu_diff_idx = row;
                            cpu_menu_open = false;
                            start_match(true);
                            audio.play_sfx(SfxEvent::Rotate);
                        } else {
                            cpu_menu_open = false;
                            audio.play_sfx(SfxEvent::Move);
                        }
                    }
                } else if (achievements_open) {
                    if (!inside) {
                        achievements_open = false;
                        ach_reset_stage = 0;
                        stats_open = true;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (row >= 0) {
                        ach_cursor = row;
                        if (row == 0) {
                            if (ach_reset_stage < 3) {
                                ach_reset_stage++;
                                audio.play_sfx(SfxEvent::Move);
                            } else {
                                game.reset_achievements();
                                ach_reset_stage = 0;
                                ach_cursor = 1;
                            }
                        } else {
                            achievements_open = false;
                            ach_reset_stage = 0;
                            stats_open = true;
                            audio.play_sfx(SfxEvent::Move);
                        }
                    }
                } else if (stats_open) {
                    if (!inside) {
                        stats_open = false;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (row >= 0) {
                        stats_cursor = row;
                        if (row == 0) {
                            stats_open = false;
                            achievements_open = true;
                            ach_cursor = 1;
                            ach_reset_stage = 0;
                            audio.play_sfx(SfxEvent::Rotate);
                        } else {
                            stats_open = false;
                            audio.play_sfx(SfxEvent::Move);
                        }
                    }
                } else if (about_open) {
                    if (!inside) {
                        about_open = false;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (row >= 0) {
                        about_cursor = row;
                        if (row == 0) {
                            SDL_OpenURL("https://github.com/darkside281/Tetriboy");
                            audio.play_sfx(SfxEvent::Rotate);
                        } else {
                            about_open = false;
                            audio.play_sfx(SfxEvent::Move);
                        }
                    }
                } else if (game.state() == GameState::Title && row >= 0) {
                    main_cursor = row;
                    if (row == 0) {
                        solo_menu_open = true;
                        solo_menu_cursor = static_cast<int>(selected_solo_mode);
                        audio.play_sfx(SfxEvent::Move);
                    } else if (row == 1) {
                        start_match(false, true);
                        audio.play_sfx(SfxEvent::Rotate);
                    } else if (row == 2) {
                        cpu_menu_open = true;
                        cpu_menu_cursor = cpu_diff_idx;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (row == 3) {
                        lan_open = true;
                        lan_cursor = 0;
                        lan_editing_ip = false;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (row == 4) {
                        stats_open = true;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (row == 5) {
                        options_open = true;
                        options_cursor = 0;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (row == 6) {
                        about_open = true;
                        about_cursor = 0;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (row == 7) {
                        running = false;
                    }
                } else if (game.state() == GameState::Paused && row >= 0) {
                    main_cursor = row;
                    if (row == 0) {
                        game.toggle_pause();
                        audio.play_sfx(SfxEvent::Move);
                    } else if (row == 1) {
                        options_open = true;
                        options_cursor = 0;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (row == 2) {
                        start_match(vs_cpu, local_2p);
                        audio.play_sfx(SfxEvent::Rotate);
                    } else if (row == 3) {
                        vs_cpu = false;
                        local_2p = false;
                        if (net.status() == NetStatus::Connected) net.send_quit();
                        net.disconnect();
                        game.return_to_title();
                        main_cursor = 0;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (row == 4) {
                        if (net.status() == NetStatus::Connected) net.send_quit();
                        running = false;
                    }
                } else if (game.state() == GameState::GameOver && row >= 0) {
                    main_cursor = row;
                    if (row == 0) {
                        start_match(vs_cpu, local_2p);
                        audio.play_sfx(SfxEvent::Rotate);
                    } else if (row == 1) {
                        vs_cpu = false;
                        local_2p = false;
                        if (net.status() == NetStatus::Connected) net.send_quit();
                        net.disconnect();
                        game.return_to_title();
                        main_cursor = 0;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (row == 2) {
                        if (net.status() == NetStatus::Connected) net.send_quit();
                        running = false;
                    }
                }
            } else if (ev.type == SDL_MOUSEWHEEL && options_open) {
                if (ev.wheel.y > 0) {
                    options_cursor = (options_cursor - 1 + OPTIONS_COUNT) % OPTIONS_COUNT;
                    audio.play_sfx(SfxEvent::Move);
                } else if (ev.wheel.y < 0) {
                    options_cursor = (options_cursor + 1) % OPTIONS_COUNT;
                    audio.play_sfx(SfxEvent::Move);
                }
            } else if (ev.type == SDL_TEXTINPUT && lan_open && lan_editing_ip) {
                for (char ch : std::string(ev.text.text)) {
                    if ((ch >= '0' && ch <= '9') || ch == '.') {
                        if (lan_ip.size() < 15) lan_ip.push_back(ch);
                    }
                }
            } else if (ev.type == SDL_KEYDOWN && ev.key.repeat == 0) {
                SDL_Keycode key = ev.key.keysym.sym;

                if (key == SDLK_F11) {
                    toggle_fullscreen();
                    continue;
                }

                // LAN menu input handling
                if (lan_open) {
                    if (lan_editing_ip) {
                        if (key == SDLK_RETURN || key == SDLK_ESCAPE) {
                            lan_editing_ip = false;
                            SDL_StopTextInput();
                        } else if (key == SDLK_BACKSPACE && !lan_ip.empty()) {
                            lan_ip.pop_back();
                        }
                        continue;
                    }

                    if (key == SDLK_ESCAPE || key == SDLK_l || key == SDLK_BACKSPACE) {
                        lan_open = false;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (key == SDLK_UP || key == SDLK_w) {
                        lan_cursor = (lan_cursor - 1 + LAN_COUNT) % LAN_COUNT;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (key == SDLK_DOWN || key == SDLK_s) {
                        lan_cursor = (lan_cursor + 1) % LAN_COUNT;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (key == SDLK_RETURN || key == SDLK_SPACE) {
                        if (lan_cursor == 0) {
                            net.host(7890);
                            audio.play_sfx(SfxEvent::Rotate);
                        } else if (lan_cursor == 1) {
                            lan_editing_ip = true;
                            SDL_StartTextInput();
                            audio.play_sfx(SfxEvent::Move);
                        } else if (lan_cursor == 2) {
                            if (net.join(lan_ip, 7890)) {
                                lan_open = false;
                                net.reset_opponent_state();
                                game.start_new_game();
                                net.send_start();
                            }
                            audio.play_sfx(SfxEvent::Rotate);
                        } else if (lan_cursor == 3) {
                            net.disconnect();
                            audio.play_sfx(SfxEvent::Move);
                        } else if (lan_cursor == 4) {
                            lan_open = false;
                            audio.play_sfx(SfxEvent::Move);
                        }
                    }
                    continue;
                }

                // Options menu input handling
                if (options_open) {
                    if (key == SDLK_ESCAPE || key == SDLK_o || key == SDLK_BACKSPACE) {
                        options_open = false;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (key == SDLK_UP || key == SDLK_w) {
                        options_cursor = (options_cursor - 1 + OPTIONS_COUNT) % OPTIONS_COUNT;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (key == SDLK_DOWN || key == SDLK_s) {
                        options_cursor = (options_cursor + 1) % OPTIONS_COUNT;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (key == SDLK_LEFT || key == SDLK_a) {
                        adjust_option(-1);
                        audio.play_sfx(SfxEvent::Rotate);
                    } else if (key == SDLK_RIGHT || key == SDLK_d || key == SDLK_RETURN || key == SDLK_SPACE) {
                        adjust_option(1);
                        audio.play_sfx(SfxEvent::Rotate);
                    }
                    continue;
                }

                if (key == SDLK_l) {
                    if (game.state() == GameState::Playing) {
                        game.toggle_pause();
                    }
                    lan_open = true;
                    lan_cursor = 0;
                    lan_editing_ip = false;
                    audio.play_sfx(SfxEvent::Move);
                    continue;
                }
                if (key == SDLK_o) {
                    if (game.state() == GameState::Playing) {
                        game.toggle_pause();
                    }
                    options_open = true;
                    options_cursor = 0;
                    audio.play_sfx(SfxEvent::Move);
                    continue;
                }
                if (key == SDLK_t) {
                    theme_idx = (theme_idx + 1) % static_cast<int>(THEMES.size());
                    persist_settings();
                    continue;
                }
                if (key == SDLK_m) {
                    audio.set_sfx_enabled(!audio.sfx_enabled());
                    persist_settings();
                    continue;
                }
                if (key == SDLK_b) {
                    int m = (static_cast<int>(audio.bgm_mode()) + 1) % 6;
                    if (m == 4 && !audio.has_piano()) m = 5;
                    audio.set_bgm_mode(static_cast<BgmMode>(m));
                    persist_settings();
                    continue;
                }
                if (key == SDLK_g) {
                    show_ghost = !show_ghost;
                    persist_settings();
                    continue;
                }

                if (solo_menu_open) {
                    if (key == SDLK_ESCAPE || key == SDLK_BACKSPACE) {
                        solo_menu_open = false;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (key == SDLK_UP || key == SDLK_w) {
                        solo_menu_cursor = (solo_menu_cursor + 6) % 7;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (key == SDLK_DOWN || key == SDLK_s) {
                        solo_menu_cursor = (solo_menu_cursor + 1) % 7;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (key == SDLK_RETURN || key == SDLK_SPACE) {
                        if (solo_menu_cursor < 6) {
                            selected_solo_mode = static_cast<SoloMode>(solo_menu_cursor);
                            solo_menu_open = false;
                            start_match(false);
                            audio.play_sfx(SfxEvent::Rotate);
                        } else {
                            solo_menu_open = false;
                            audio.play_sfx(SfxEvent::Move);
                        }
                    }
                    continue;
                }
                if (cpu_menu_open) {
                    if (key == SDLK_ESCAPE || key == SDLK_BACKSPACE) {
                        cpu_menu_open = false;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (key == SDLK_UP || key == SDLK_w) {
                        cpu_menu_cursor = (cpu_menu_cursor + 3) % 4;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (key == SDLK_DOWN || key == SDLK_s) {
                        cpu_menu_cursor = (cpu_menu_cursor + 1) % 4;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (key == SDLK_RETURN || key == SDLK_SPACE) {
                        if (cpu_menu_cursor < 3) {
                            cpu_diff_idx = cpu_menu_cursor;
                            cpu_menu_open = false;
                            start_match(true);
                            audio.play_sfx(SfxEvent::Rotate);
                        } else {
                            cpu_menu_open = false;
                            audio.play_sfx(SfxEvent::Move);
                        }
                    }
                    continue;
                }
                if (achievements_open) {
                    if (key == SDLK_ESCAPE || key == SDLK_BACKSPACE) {
                        achievements_open = false;
                        ach_reset_stage = 0;
                        stats_open = true;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (key == SDLK_UP || key == SDLK_w || key == SDLK_DOWN || key == SDLK_s) {
                        ach_cursor = (ach_cursor + 1) % 2;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (key == SDLK_RETURN || key == SDLK_SPACE) {
                        if (ach_cursor == 0) {
                            if (ach_reset_stage < 3) {
                                ach_reset_stage++;
                                audio.play_sfx(SfxEvent::Move);
                            } else {
                                game.reset_achievements();
                                ach_reset_stage = 0;
                                ach_cursor = 1;
                            }
                        } else {
                            achievements_open = false;
                            ach_reset_stage = 0;
                            stats_open = true;
                            audio.play_sfx(SfxEvent::Move);
                        }
                    }
                    continue;
                }
                if (stats_open) {
                    if (key == SDLK_ESCAPE || key == SDLK_BACKSPACE) {
                        stats_open = false;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (key == SDLK_UP || key == SDLK_w || key == SDLK_DOWN || key == SDLK_s) {
                        stats_cursor = (stats_cursor + 1) % 2;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (key == SDLK_RETURN || key == SDLK_SPACE) {
                        if (stats_cursor == 0) {
                            stats_open = false;
                            achievements_open = true;
                            ach_cursor = 1;
                            ach_reset_stage = 0;
                            audio.play_sfx(SfxEvent::Rotate);
                        } else {
                            stats_open = false;
                            audio.play_sfx(SfxEvent::Move);
                        }
                    }
                    continue;
                }
                if (about_open) {
                    if (key == SDLK_ESCAPE || key == SDLK_BACKSPACE) {
                        about_open = false;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (key == SDLK_UP || key == SDLK_w || key == SDLK_DOWN || key == SDLK_s) {
                        about_cursor = (about_cursor + 1) % 2;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (key == SDLK_RETURN || key == SDLK_SPACE) {
                        if (about_cursor == 0) {
                            SDL_OpenURL("https://github.com/darkside281/Tetriboy");
                            audio.play_sfx(SfxEvent::Rotate);
                        } else {
                            about_open = false;
                            audio.play_sfx(SfxEvent::Move);
                        }
                    }
                    continue;
                }
                if (game.state() == GameState::Title) {
                    if (key == SDLK_UP || key == SDLK_w) {
                        main_cursor = (main_cursor + 7) % 8;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (key == SDLK_DOWN || key == SDLK_s) {
                        main_cursor = (main_cursor + 1) % 8;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (key == SDLK_RETURN || key == SDLK_SPACE) {
                        if (main_cursor == 0) {
                            solo_menu_open = true;
                            solo_menu_cursor = static_cast<int>(selected_solo_mode);
                            audio.play_sfx(SfxEvent::Move);
                        } else if (main_cursor == 1) {
                            start_match(false, true);
                            audio.play_sfx(SfxEvent::Rotate);
                        } else if (main_cursor == 2) {
                            cpu_menu_open = true;
                            cpu_menu_cursor = cpu_diff_idx;
                            audio.play_sfx(SfxEvent::Move);
                        } else if (main_cursor == 3) {
                            lan_open = true;
                            lan_cursor = 0;
                            lan_editing_ip = false;
                            audio.play_sfx(SfxEvent::Move);
                        } else if (main_cursor == 4) {
                            stats_open = true;
                            audio.play_sfx(SfxEvent::Move);
                        } else if (main_cursor == 5) {
                            options_open = true;
                            options_cursor = 0;
                            audio.play_sfx(SfxEvent::Move);
                        } else if (main_cursor == 6) {
                            about_open = true;
                            about_cursor = 0;
                            audio.play_sfx(SfxEvent::Move);
                        } else if (main_cursor == 7) {
                            running = false;
                        }
                    } else if (key == SDLK_ESCAPE) {
                        running = false;
                    }
                    continue;
                }
                if (game.state() == GameState::GameOver) {
                    if (key == SDLK_UP || key == SDLK_w) {
                        main_cursor = (main_cursor + 2) % 3;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (key == SDLK_DOWN || key == SDLK_s) {
                        main_cursor = (main_cursor + 1) % 3;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (key == SDLK_RETURN || key == SDLK_SPACE) {
                        if (main_cursor == 0) start_match(vs_cpu, local_2p);
                        else if (main_cursor == 1) {
                            vs_cpu = false;
                            local_2p = false;
                            net.disconnect();
                            game.return_to_title();
                            main_cursor = 0;
                        } else if (main_cursor == 2) running = false;
                    } else if (key == SDLK_ESCAPE) {
                        running = false;
                    }
                    continue;
                }

                if (key == SDLK_p || key == SDLK_ESCAPE) {
                    game.toggle_pause();
                    if (game.state() == GameState::Paused) main_cursor = 0;
                    continue;
                }
                if (game.state() == GameState::Paused) {
                    if (key == SDLK_r) {
                        start_match(vs_cpu, local_2p);
                    } else if (key == SDLK_UP || key == SDLK_w) {
                        main_cursor = (main_cursor + 4) % 5;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (key == SDLK_DOWN || key == SDLK_s) {
                        main_cursor = (main_cursor + 1) % 5;
                        audio.play_sfx(SfxEvent::Move);
                    } else if (key == SDLK_RETURN || key == SDLK_SPACE) {
                        handle_menu_nav(0, 0, true, false);
                    }
                    continue;
                }

                if (game.state() == GameState::Playing) {
                    if (key == SDLK_LEFT || key == SDLK_a) {
                        left_held = true;
                        horiz_dir = -1;
                        das_timer = 0.0;
                        arr_timer = 0.0;
                        game.move_left();
                    } else if (key == SDLK_RIGHT || key == SDLK_d) {
                        right_held = true;
                        horiz_dir = 1;
                        das_timer = 0.0;
                        arr_timer = 0.0;
                        game.move_right();
                    } else if (key == SDLK_DOWN || key == SDLK_s) {
                        down_held = true;
                        soft_timer = 0.0;
                        game.soft_drop();
                    } else if (key == SDLK_SPACE) {
                        game.hard_drop();
                    } else if (key == SDLK_UP || key == SDLK_w) {
                        if (up_hard_drop) game.hard_drop();
                        else do_rotate_cw(game);
                    } else if (key == SDLK_x) {
                        do_rotate_cw(game);
                    } else if (key == SDLK_z) {
                        do_rotate_ccw(game);
                    } else if (key == SDLK_c || key == SDLK_LSHIFT || key == SDLK_RSHIFT) {
                        game.hold_piece();
                    }
                }
            } else if (ev.type == SDL_KEYUP) {
                SDL_Keycode key = ev.key.keysym.sym;
                if (key == SDLK_LEFT || key == SDLK_a) {
                    left_held = false;
                    horiz_dir = right_held ? 1 : 0;
                    das_timer = 0.0;
                } else if (key == SDLK_RIGHT || key == SDLK_d) {
                    right_held = false;
                    horiz_dir = left_held ? -1 : 0;
                    das_timer = 0.0;
                } else if (key == SDLK_DOWN || key == SDLK_s) {
                    down_held = false;
                }
            }
        }

        // Handle DAS / ARR & soft drop repeat (P1)
        if (game.state() == GameState::Playing) {
            if (horiz_dir != 0) {
                das_timer += dt;
                if (das_timer >= DAS_DELAY) {
                    arr_timer += dt;
                    while (arr_timer >= ARR_RATE) {
                        arr_timer -= ARR_RATE;
                        if (horiz_dir < 0) game.move_left();
                        else game.move_right();
                    }
                }
            }
            if (down_held) {
                soft_timer += dt;
                while (soft_timer >= SOFT_RATE) {
                    soft_timer -= SOFT_RATE;
                    game.soft_drop();
                }
            }
        }

        // Handle DAS / ARR & soft drop repeat (P2)
        if (local_2p && game.state() == GameState::Playing && game2.state() == GameState::Playing) {
            if (p2_horiz_dir != 0) {
                p2_das_timer += dt;
                if (p2_das_timer >= DAS_DELAY) {
                    p2_arr_timer += dt;
                    while (p2_arr_timer >= ARR_RATE) {
                        p2_arr_timer -= ARR_RATE;
                        if (p2_horiz_dir < 0) game2.move_left();
                        else game2.move_right();
                    }
                }
            }
            if (p2_down_held) {
                p2_soft_timer += dt;
                while (p2_soft_timer >= SOFT_RATE) {
                    p2_soft_timer -= SOFT_RATE;
                    game2.soft_drop();
                }
            }
        }

        game.update(dt);

        // Local 2-Player update & garbage exchange
        if (local_2p && (game.state() == GameState::Playing || game.state() == GameState::LineClear)) {
            game2.update(dt);
            SDL_GameController* p1_pad = (controllers[1] != nullptr) ? controllers[0] : nullptr;
            SDL_GameController* p2_pad = (controllers[1] != nullptr) ? controllers[1] : controllers[0];

            int out1 = game.consume_outgoing_garbage();
            if (out1 > 0) {
                game2.queue_garbage(out1);
                trigger_rumble(p2_pad, 0x9000, 0x9000, 140);
            }
            int out2 = game2.consume_outgoing_garbage();
            if (out2 > 0) {
                game.queue_garbage(out2);
                trigger_rumble(p1_pad, 0x9000, 0x9000, 140);
            }
            for (SfxEvent sfx : game2.consume_sfx()) {
                audio.play_sfx(sfx);
                if (sfx == SfxEvent::HardDrop) trigger_rumble(p2_pad, 0x3500, 0x2000, 45);
                else if (sfx == SfxEvent::LineClear) trigger_rumble(p2_pad, 0x6000, 0x5000, 90);
                else if (sfx == SfxEvent::Tetris) trigger_rumble(p2_pad, 0xFFFF, 0xFFFF, 180);
            }
            if (game2.state() == GameState::GameOver) {
                game.end_match_win();
            }
        }

        // VS CPU update & garbage exchange
        if (vs_cpu && (game.state() == GameState::Playing || game.state() == GameState::LineClear)) {
            cpu.update(cpu_game, dt);
            cpu_game.update(dt);
            cpu_game.consume_sfx();

            int out_g = game.consume_outgoing_garbage();
            if (out_g > 0) cpu_game.queue_garbage(out_g);

            int cpu_g = cpu_game.consume_outgoing_garbage();
            if (cpu_g > 0) game.queue_garbage(cpu_g);

            std::string grid = cpu_game.serialize_visible_board();
            cpu_opp.valid = true;
            for (size_t i = 0; i < 200; ++i) {
                char ch = grid[i];
                cpu_opp.cells[i] = (ch >= '0' && ch <= '7') ? (ch - '0') : -1;
            }
            cpu_opp.score = cpu_game.score();
            cpu_opp.lines = cpu_game.lines();
            cpu_opp.level = cpu_game.level();
            cpu_opp.game_over = (cpu_game.state() == GameState::GameOver);
            if (cpu_opp.game_over) {
                game.end_match_win();
            }
        }

        // LAN networking poll & garbage / board sync
        net.set_discovery_active(lan_open);
        net.poll();
        std::string found_ip;
        if (net.consume_discovered_ip(found_ip)) {
            lan_ip = found_ip;
            persist_settings();
        }
        if (prev_net_status == NetStatus::Connected && net.status() != NetStatus::Connected) {
            net.disconnect();
            game.return_to_title();
            main_cursor = 0;
        }
        prev_net_status = net.status();

        if (net.status() == NetStatus::Connected) {
            if (lan_open && net.is_host() && game.state() == GameState::Title) {
                // Auto-start when player 2 connects to host
                lan_open = false;
                net.reset_opponent_state();
                game.start_new_game();
                net.send_start();
            }
            if (net.consume_start_signal()) {
                lan_open = false;
                net.reset_opponent_state();
                game.start_new_game();
            }
            int in_g = net.consume_incoming_garbage();
            if (in_g > 0) {
                game.queue_garbage(in_g);
            }
            int out_g = game.consume_outgoing_garbage();
            if (out_g > 0) {
                net.send_garbage(out_g);
            }
            bool remote_paused = false;
            if (net.consume_pause_signal(remote_paused)) {
                game.set_paused(remote_paused);
                prev_game_state = game.state();
            } else if (prev_game_state == GameState::Playing && game.state() == GameState::Paused) {
                net.send_pause(true);
            } else if (prev_game_state == GameState::Paused && game.state() == GameState::Playing) {
                net.send_pause(false);
            }
            if (net.consume_quit_signal()) {
                net.disconnect();
                game.return_to_title();
                main_cursor = 0;
            }
            if (prev_game_state != GameState::GameOver && game.state() == GameState::GameOver) {
                net.send_gameover();
            }
            net_sync_timer += dt;
            if (net_sync_timer >= 0.10) {
                net_sync_timer = 0.0;
                net.send_board(game.serialize_visible_board(), game.score(), game.lines(), game.level());
            }
        }
        prev_game_state = game.state();

        for (SfxEvent sfx : game.consume_sfx()) {
            audio.play_sfx(sfx);
            SDL_GameController* p1_pad = (local_2p && controllers[1] == nullptr) ? nullptr : controllers[0];
            if (sfx == SfxEvent::HardDrop) trigger_rumble(p1_pad, 0x3500, 0x2000, 45);
            else if (sfx == SfxEvent::LineClear) trigger_rumble(p1_pad, 0x6000, 0x5000, 90);
            else if (sfx == SfxEvent::Tetris) trigger_rumble(p1_pad, 0xFFFF, 0xFFFF, 180);
        }
        audio.set_bgm_playing(game.state() == GameState::Playing || game.state() == GameState::LineClear);
        audio.set_title_music(game.state() == GameState::Title);

        OptionsView opts{
            options_open,
            options_cursor,
            theme_idx,
            show_ghost,
            audio.sfx_enabled(),
            static_cast<int>(audio.bgm_mode()),
            game.shake_enabled(),
            rumble_enabled,
            swap_rotate,
            up_hard_drop,
            fullscreen,
            wide_screen,
            game.start_level(),
            cpu_diff_idx
        };
        std::string opp_label = vs_cpu
            ? (std::string("CPU (") + CpuPlayer::difficulty_name(static_cast<CpuDifficulty>(cpu_diff_idx)) + ")")
            : std::string("OPPONENT (LAN)");
        LanView lan{
            lan_open,
            lan_cursor,
            lan_editing_ip,
            lan_ip,
            net.status(),
            net.status_msg(),
            vs_cpu,
            opp_label,
            vs_cpu ? cpu_opp : net.opponent()
        };
        int pad_type = 0;
        if (controllers[0]) {
            SDL_GameControllerType ct = SDL_GameControllerGetType(controllers[0]);
            if (ct == SDL_CONTROLLER_TYPE_PS3 ||
                ct == SDL_CONTROLLER_TYPE_PS4 ||
                ct == SDL_CONTROLLER_TYPE_PS5) {
                pad_type = 2; // PlayStation
            } else {
                pad_type = 1; // Xbox / ROG Ally / Generic
            }
        }
        std::string upd_copy;
        {
            std::lock_guard<std::mutex> lk(update_mtx);
            upd_copy = update_tag;
        }
        renderer.render(game, opts, lan, main_cursor, cpu_menu_open, cpu_menu_cursor,
                        solo_menu_open, solo_menu_cursor, about_open, about_cursor,
                        stats_open, stats_cursor, achievements_open, ach_cursor, ach_reset_stage,
                        upd_copy, pad_type, local_2p,
                        local_2p ? &game2 : nullptr, total_time);
    }

    persist_settings();
    if (net.status() == NetStatus::Connected) {
        net.send_quit();
    }
    for (auto* c : controllers) {
        if (c) SDL_GameControllerClose(c);
    }
    SDL_DestroyRenderer(sdl_renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
