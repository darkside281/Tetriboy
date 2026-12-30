#pragma once
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

struct AppSettings {
    int theme_idx = 0;
    bool show_ghost = true;
    bool sfx_enabled = true;
    int bgm_mode = 0; // 0=Chiptune, 1=Piano, 2=Off
    int start_level = 1;
    bool shake_enabled = true;
    bool rumble_enabled = true;
    bool swap_rotate = false;
    bool up_hard_drop = false;
    bool fullscreen = false;
    bool wide_screen = true;
    int cpu_diff_idx = 1;
    std::string lan_ip = "127.0.0.1";
};

inline std::string settings_file_path() {
#ifdef _WIN32
    const char* appdata = std::getenv("APPDATA");
    std::string base = (appdata && appdata[0] != '\0') ? appdata : ".";
    return base + "\\tetriboy\\settings.cfg";
#else
    const char* xdg = std::getenv("XDG_CONFIG_HOME");
    std::string base;
    if (xdg && xdg[0] != '\0') {
        base = xdg;
    } else {
        const char* home = std::getenv("HOME");
        base = std::string(home ? home : ".") + "/.config";
    }
    return base + "/tetriboy/settings.cfg";
#endif
}

inline void load_settings(AppSettings& s, int max_themes) {
    std::ifstream in(settings_file_path());
    if (!in) return;
    std::string line;
    while (std::getline(in, line)) {
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq);
        std::string val = line.substr(eq + 1);
        if (key == "theme_idx") {
            s.theme_idx = std::clamp(std::atoi(val.c_str()), 0, std::max(0, max_themes - 1));
        } else if (key == "show_ghost") {
            s.show_ghost = (val != "0");
        } else if (key == "sfx_enabled") {
            s.sfx_enabled = (val != "0");
        } else if (key == "bgm_mode") {
            s.bgm_mode = std::clamp(std::atoi(val.c_str()), 0, 5);
        } else if (key == "bgm_enabled") {
            s.bgm_mode = (val != "0") ? 0 : 5;
        } else if (key == "start_level") {
            s.start_level = std::clamp(std::atoi(val.c_str()), 1, 15);
        } else if (key == "shake_enabled") {
            s.shake_enabled = (val != "0");
        } else if (key == "rumble_enabled") {
            s.rumble_enabled = (val != "0");
        } else if (key == "swap_rotate") {
            s.swap_rotate = (val == "1");
        } else if (key == "up_hard_drop") {
            s.up_hard_drop = (val == "1");
        } else if (key == "fullscreen") {
            s.fullscreen = (val == "1");
        } else if (key == "wide_screen") {
            s.wide_screen = (val != "0");
        } else if (key == "cpu_diff_idx") {
            s.cpu_diff_idx = std::clamp(std::atoi(val.c_str()), 0, 2);
        } else if (key == "lan_ip" && !val.empty()) {
            s.lan_ip = val;
        }
    }
}

inline void save_settings(const AppSettings& s) {
    std::string path = settings_file_path();
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(path).parent_path(), ec);
    std::ofstream out(path);
    if (!out) return;
    out << "theme_idx=" << s.theme_idx << "\n"
        << "show_ghost=" << (s.show_ghost ? 1 : 0) << "\n"
        << "sfx_enabled=" << (s.sfx_enabled ? 1 : 0) << "\n"
        << "bgm_mode=" << s.bgm_mode << "\n"
        << "start_level=" << s.start_level << "\n"
        << "shake_enabled=" << (s.shake_enabled ? 1 : 0) << "\n"
        << "rumble_enabled=" << (s.rumble_enabled ? 1 : 0) << "\n"
        << "swap_rotate=" << (s.swap_rotate ? 1 : 0) << "\n"
        << "up_hard_drop=" << (s.up_hard_drop ? 1 : 0) << "\n"
        << "fullscreen=" << (s.fullscreen ? 1 : 0) << "\n"
        << "wide_screen=" << (s.wide_screen ? 1 : 0) << "\n"
        << "cpu_diff_idx=" << s.cpu_diff_idx << "\n"
        << "lan_ip=" << s.lan_ip << "\n";
}
