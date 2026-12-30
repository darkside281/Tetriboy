#pragma once
#include <array>
#include <cstdint>
#include <string>

#ifdef _WIN32
#include <winsock2.h>
using NetSocket = SOCKET;
inline constexpr NetSocket INVALID_NET_SOCKET = INVALID_SOCKET;
#else
using NetSocket = int;
inline constexpr NetSocket INVALID_NET_SOCKET = -1;
#endif

enum class NetStatus {
    Offline,
    HostingWait,
    Connected,
    Error
};

struct OpponentState {
    bool valid = false;
    std::array<int, 200> cells{};
    int score = 0;
    int lines = 0;
    int level = 1;
    bool game_over = false;
};

class NetworkManager {
public:
    NetworkManager() = default;
    ~NetworkManager();

    bool host(uint16_t port = 7890);
    bool join(const std::string& ip, uint16_t port = 7890);
    void disconnect();

    void poll();

    void send_garbage(int count);
    void send_board(const std::string& grid200, int score, int lines, int level);
    void send_start();
    void send_gameover();
    void send_pause(bool paused);
    void send_quit();

    int consume_incoming_garbage();
    bool consume_start_signal();
    bool consume_pause_signal(bool& out_paused);
    bool consume_quit_signal();
    void set_discovery_active(bool active);
    bool consume_discovered_ip(std::string& out_ip);
    void reset_opponent_state();

    NetStatus status() const { return status_; }
    bool is_host() const { return is_host_; }
    const std::string& status_msg() const { return status_msg_; }
    const OpponentState& opponent() const { return opponent_; }

    static std::string get_local_ip();

private:
    NetSocket listen_fd_ = INVALID_NET_SOCKET;
    NetSocket peer_fd_ = INVALID_NET_SOCKET;
    NetSocket udp_fd_ = INVALID_NET_SOCKET;
    bool discovery_active_ = false;
    double bcast_timer_ = 0.0;
    std::string discovered_ip_;
    bool has_discovered_ip_ = false;
    NetStatus status_ = NetStatus::Offline;
    bool is_host_ = false;
    std::string status_msg_;
    std::string recv_buf_;

    int incoming_garbage_ = 0;
    bool start_signal_ = false;
    bool has_pause_signal_ = false;
    bool pause_signal_val_ = false;
    bool quit_signal_ = false;
    OpponentState opponent_{};

    void send_line(const std::string& line);
    void handle_line(const std::string& line);
    static void set_nonblocking(NetSocket fd);
};
