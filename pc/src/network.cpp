#include "network.hpp"
#include <cerrno>
#include <cstring>
#include <sstream>

#ifdef _WIN32
#include <ws2tcpip.h>
namespace {
struct WsaInit {
    WsaInit() {
        WSADATA wsa{};
        WSAStartup(MAKEWORD(2, 2), &wsa);
    }
    ~WsaInit() { WSACleanup(); }
};
inline void ensure_wsa() {
    static WsaInit init;
}
inline void close_sock(NetSocket s) { closesocket(s); }
inline bool would_block() { return WSAGetLastError() == WSAEWOULDBLOCK; }
constexpr int SEND_FLAGS = 0;
} // namespace
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <unistd.h>
namespace {
inline void ensure_wsa() {}
inline void close_sock(NetSocket s) { close(s); }
inline bool would_block() { return errno == EAGAIN || errno == EWOULDBLOCK; }
constexpr int SEND_FLAGS = MSG_NOSIGNAL;
} // namespace
#endif

NetworkManager::~NetworkManager() {
    disconnect();
}

void NetworkManager::set_nonblocking(NetSocket fd) {
#ifdef _WIN32
    u_long mode = 1;
    ioctlsocket(fd, FIONBIO, &mode);
    char one = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
#else
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags >= 0) {
        fcntl(fd, F_SETFL, flags | O_NONBLOCK);
    }
    int one = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
#endif
}

void NetworkManager::disconnect() {
    if (peer_fd_ != INVALID_NET_SOCKET) {
        close_sock(peer_fd_);
        peer_fd_ = INVALID_NET_SOCKET;
    }
    if (listen_fd_ != INVALID_NET_SOCKET) {
        close_sock(listen_fd_);
        listen_fd_ = INVALID_NET_SOCKET;
    }
    if (udp_fd_ != INVALID_NET_SOCKET) {
        close_sock(udp_fd_);
        udp_fd_ = INVALID_NET_SOCKET;
    }
    discovery_active_ = false;
    bcast_timer_ = 0.0;
    has_discovered_ip_ = false;
    discovered_ip_.clear();
    status_ = NetStatus::Offline;
    is_host_ = false;
    status_msg_.clear();
    recv_buf_.clear();
    incoming_garbage_ = 0;
    start_signal_ = false;
    has_pause_signal_ = false;
    pause_signal_val_ = false;
    quit_signal_ = false;
    opponent_ = OpponentState{};
}

bool NetworkManager::host(uint16_t port) {
    ensure_wsa();
    disconnect();

    listen_fd_ = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_fd_ == INVALID_NET_SOCKET) {
        status_ = NetStatus::Error;
        status_msg_ = "SOCKET ERROR";
        return false;
    }

#ifdef _WIN32
    char opt = 1;
#else
    int opt = 1;
#endif
    setsockopt(listen_fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    set_nonblocking(listen_fd_);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(port);

    if (bind(listen_fd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        close_sock(listen_fd_);
        listen_fd_ = INVALID_NET_SOCKET;
        status_ = NetStatus::Error;
        status_msg_ = "PORT IN USE";
        return false;
    }

    if (listen(listen_fd_, 1) < 0) {
        close_sock(listen_fd_);
        listen_fd_ = INVALID_NET_SOCKET;
        status_ = NetStatus::Error;
        status_msg_ = "LISTEN FAILED";
        return false;
    }

    is_host_ = true;
    status_ = NetStatus::HostingWait;
    status_msg_ = "WAITING ON " + get_local_ip() + ":" + std::to_string(port);
    return true;
}

bool NetworkManager::join(const std::string& ip, uint16_t port) {
    ensure_wsa();
    disconnect();

    NetSocket fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd == INVALID_NET_SOCKET) {
        status_ = NetStatus::Error;
        status_msg_ = "SOCKET ERROR";
        return false;
    }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    if (inet_pton(AF_INET, ip.c_str(), &addr.sin_addr) <= 0) {
        close_sock(fd);
        status_ = NetStatus::Error;
        status_msg_ = "INVALID IP";
        return false;
    }

#ifdef _WIN32
    DWORD tv = 2000;
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&tv), sizeof(tv));
#else
    timeval tv{2, 0};
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
#endif

    if (connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        close_sock(fd);
        status_ = NetStatus::Error;
        status_msg_ = "CONNECT FAILED";
        return false;
    }

    set_nonblocking(fd);
    peer_fd_ = fd;
    is_host_ = false;
    status_ = NetStatus::Connected;
    status_msg_ = "CONNECTED TO " + ip;
    return true;
}

void NetworkManager::set_discovery_active(bool active) {
    ensure_wsa();
    discovery_active_ = active;
    if (!active && udp_fd_ != INVALID_NET_SOCKET) {
        close_sock(udp_fd_);
        udp_fd_ = INVALID_NET_SOCKET;
    }
    if (active && udp_fd_ == INVALID_NET_SOCKET) {
        udp_fd_ = socket(AF_INET, SOCK_DGRAM, 0);
        if (udp_fd_ != INVALID_NET_SOCKET) {
#ifdef _WIN32
            char opt = 1;
#else
            int opt = 1;
#endif
            setsockopt(udp_fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
            set_nonblocking(udp_fd_);
            sockaddr_in addr{};
            addr.sin_family = AF_INET;
            addr.sin_addr.s_addr = INADDR_ANY;
            addr.sin_port = htons(7891);
            if (bind(udp_fd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
                close_sock(udp_fd_);
                udp_fd_ = INVALID_NET_SOCKET;
            }
        }
    }
}

bool NetworkManager::consume_discovered_ip(std::string& out_ip) {
    if (!has_discovered_ip_) return false;
    has_discovered_ip_ = false;
    out_ip = discovered_ip_;
    return true;
}

void NetworkManager::poll() {
    ensure_wsa();
    if (status_ == NetStatus::HostingWait) {
        bcast_timer_ += 0.016;
        if (bcast_timer_ >= 1.0) {
            bcast_timer_ = 0.0;
            NetSocket bfd = socket(AF_INET, SOCK_DGRAM, 0);
            if (bfd != INVALID_NET_SOCKET) {
#ifdef _WIN32
                char bc = 1;
#else
                int bc = 1;
#endif
                setsockopt(bfd, SOL_SOCKET, SO_BROADCAST, &bc, sizeof(bc));
                sockaddr_in baddr{};
                baddr.sin_family = AF_INET;
                baddr.sin_port = htons(7891);
                baddr.sin_addr.s_addr = INADDR_BROADCAST;
                const char* msg = "TETRIBOY_HOST 7890";
                sendto(bfd, msg, static_cast<int>(std::strlen(msg)), 0,
                       reinterpret_cast<sockaddr*>(&baddr), sizeof(baddr));
                close_sock(bfd);
            }
        }
    }

    if (discovery_active_ && udp_fd_ != INVALID_NET_SOCKET &&
        status_ != NetStatus::HostingWait && status_ != NetStatus::Connected) {
        char ubuf[128];
        sockaddr_in src{};
        socklen_t slen = sizeof(src);
        int n = static_cast<int>(recvfrom(udp_fd_, ubuf, sizeof(ubuf) - 1, 0,
                                          reinterpret_cast<sockaddr*>(&src), &slen));
        if (n > 0) {
            ubuf[n] = '\0';
            if (std::strncmp(ubuf, "TETRIBOY_HOST", 13) == 0) {
                char ipbuf[INET_ADDRSTRLEN]{};
                inet_ntop(AF_INET, &src.sin_addr, ipbuf, sizeof(ipbuf));
                if (std::string(ipbuf) != get_local_ip()) {
                    discovered_ip_ = ipbuf;
                    has_discovered_ip_ = true;
                    status_msg_ = std::string("FOUND HOST: ") + ipbuf;
                }
            }
        }
    }

    if (status_ == NetStatus::HostingWait && listen_fd_ != INVALID_NET_SOCKET) {
        sockaddr_in client_addr{};
        socklen_t len = sizeof(client_addr);
        NetSocket cfd = accept(listen_fd_, reinterpret_cast<sockaddr*>(&client_addr), &len);
        if (cfd != INVALID_NET_SOCKET) {
            set_nonblocking(cfd);
            peer_fd_ = cfd;
            close_sock(listen_fd_);
            listen_fd_ = INVALID_NET_SOCKET;
            status_ = NetStatus::Connected;
            char buf[INET_ADDRSTRLEN]{};
            inet_ntop(AF_INET, &client_addr.sin_addr, buf, sizeof(buf));
            status_msg_ = std::string("PLAYER 2: ") + buf;
        }
    }

    if (status_ == NetStatus::Connected && peer_fd_ != INVALID_NET_SOCKET) {
        char buf[2048];
        while (true) {
            int n = static_cast<int>(recv(peer_fd_, buf, sizeof(buf), 0));
            if (n > 0) {
                recv_buf_.append(buf, static_cast<size_t>(n));
            } else if (n == 0) {
                disconnect();
                status_ = NetStatus::Error;
                status_msg_ = "PEER DISCONNECTED";
                return;
            } else {
                if (would_block()) {
                    break;
                }
                disconnect();
                status_ = NetStatus::Error;
                status_msg_ = "CONNECTION LOST";
                return;
            }
        }

        size_t pos = 0;
        while ((pos = recv_buf_.find('\n')) != std::string::npos) {
            std::string line = recv_buf_.substr(0, pos);
            recv_buf_.erase(0, pos + 1);
            if (!line.empty()) {
                handle_line(line);
            }
        }
    }
}

void NetworkManager::handle_line(const std::string& line) {
    std::istringstream iss(line);
    char cmd = 0;
    iss >> cmd;
    if (cmd == 'G') {
        int count = 0;
        if (iss >> count && count > 0) {
            incoming_garbage_ += count;
        }
    } else if (cmd == 'B') {
        std::string grid;
        int sc = 0, ln = 0, lv = 1;
        if (iss >> grid >> sc >> ln >> lv && grid.size() == 200) {
            opponent_.valid = true;
            for (size_t i = 0; i < 200; ++i) {
                char ch = grid[i];
                opponent_.cells[i] = (ch >= '0' && ch <= '7') ? (ch - '0') : -1;
            }
            opponent_.score = sc;
            opponent_.lines = ln;
            opponent_.level = lv;
        }
    } else if (cmd == 'S') {
        start_signal_ = true;
        opponent_.game_over = false;
    } else if (cmd == 'X') {
        opponent_.game_over = true;
    } else if (cmd == 'P') {
        int v = 0;
        if (iss >> v) {
            has_pause_signal_ = true;
            pause_signal_val_ = (v != 0);
        }
    } else if (cmd == 'Q') {
        quit_signal_ = true;
    }
}

void NetworkManager::send_line(const std::string& line) {
    if (status_ != NetStatus::Connected || peer_fd_ == INVALID_NET_SOCKET) return;
    std::string msg = line + "\n";
    send(peer_fd_, msg.data(), static_cast<int>(msg.size()), SEND_FLAGS);
}

void NetworkManager::send_garbage(int count) {
    if (count > 0) send_line("G " + std::to_string(count));
}

void NetworkManager::send_board(const std::string& grid200, int score, int lines, int level) {
    send_line("B " + grid200 + " " + std::to_string(score) + " " +
              std::to_string(lines) + " " + std::to_string(level));
}

void NetworkManager::send_start() {
    send_line("S");
}

void NetworkManager::send_gameover() {
    send_line("X");
}

void NetworkManager::send_pause(bool paused) {
    send_line(paused ? "P 1" : "P 0");
}

void NetworkManager::send_quit() {
    send_line("Q");
}

int NetworkManager::consume_incoming_garbage() {
    int g = incoming_garbage_;
    incoming_garbage_ = 0;
    return g;
}

bool NetworkManager::consume_start_signal() {
    bool s = start_signal_;
    start_signal_ = false;
    return s;
}

bool NetworkManager::consume_pause_signal(bool& out_paused) {
    if (!has_pause_signal_) return false;
    has_pause_signal_ = false;
    out_paused = pause_signal_val_;
    return true;
}

bool NetworkManager::consume_quit_signal() {
    bool q = quit_signal_;
    quit_signal_ = false;
    return q;
}

void NetworkManager::reset_opponent_state() {
    opponent_ = OpponentState{};
}

std::string NetworkManager::get_local_ip() {
    ensure_wsa();
#ifdef _WIN32
    char host[256]{};
    if (gethostname(host, sizeof(host)) == 0) {
        addrinfo hints{};
        hints.ai_family = AF_INET;
        addrinfo* res = nullptr;
        if (getaddrinfo(host, nullptr, &hints, &res) == 0 && res) {
            std::string best = "127.0.0.1";
            for (auto* p = res; p != nullptr; p = p->ai_next) {
                auto* sin = reinterpret_cast<sockaddr_in*>(p->ai_addr);
                char buf[INET_ADDRSTRLEN]{};
                inet_ntop(AF_INET, &sin->sin_addr, buf, sizeof(buf));
                if (std::string(buf) != "127.0.0.1") {
                    best = buf;
                    break;
                }
            }
            freeaddrinfo(res);
            return best;
        }
    }
    return "127.0.0.1";
#else
    struct ifaddrs* ifaddr = nullptr;
    if (getifaddrs(&ifaddr) != 0) return "127.0.0.1";
    std::string best = "127.0.0.1";
    for (auto* ifa = ifaddr; ifa != nullptr; ifa = ifa->ifa_next) {
        if (!ifa->ifa_addr || ifa->ifa_addr->sa_family != AF_INET) continue;
        auto* sin = reinterpret_cast<sockaddr_in*>(ifa->ifa_addr);
        char buf[INET_ADDRSTRLEN]{};
        inet_ntop(AF_INET, &sin->sin_addr, buf, sizeof(buf));
        std::string ip(buf);
        if (ip != "127.0.0.1") {
            best = ip;
            break;
        }
    }
    freeifaddrs(ifaddr);
    return best;
#endif
}
