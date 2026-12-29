#pragma once

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#if defined(_WIN32)
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <winsock2.h>
#  include <ws2tcpip.h>
#else
#  include <arpa/inet.h>
#  include <netinet/in.h>
#  include <sys/socket.h>
#  include <unistd.h>
#endif

namespace infinity::net {

#if defined(_WIN32)
using SocketHandle = SOCKET;
inline constexpr SocketHandle kInvalidSocket = INVALID_SOCKET;
#else
using SocketHandle = int;
inline constexpr SocketHandle kInvalidSocket = -1;
#endif

void ensure_sockets_initialized();
void close_socket_raw(SocketHandle s) noexcept;

// RAII socket wrapper that guarantees shutdown + close with zero leaked descriptors
class UniqueSocket {
public:
    UniqueSocket() noexcept = default;
    explicit UniqueSocket(SocketHandle s) noexcept : s_(s) {}
    ~UniqueSocket() { reset(); }

    UniqueSocket(const UniqueSocket&) = delete;
    UniqueSocket& operator=(const UniqueSocket&) = delete;

    UniqueSocket(UniqueSocket&& o) noexcept : s_(o.s_) { o.s_ = kInvalidSocket; }
    UniqueSocket& operator=(UniqueSocket&& o) noexcept {
        if (this != &o) {
            reset();
            s_ = o.s_;
            o.s_ = kInvalidSocket;
        }
        return *this;
    }

    [[nodiscard]] bool valid() const noexcept { return s_ != kInvalidSocket; }
    [[nodiscard]] SocketHandle get() const noexcept { return s_; }

    void reset(SocketHandle next = kInvalidSocket) noexcept {
        if (s_ != kInvalidSocket) {
            close_socket_raw(s_);
        }
        s_ = next;
    }

    SocketHandle release() noexcept {
        SocketHandle tmp = s_;
        s_ = kInvalidSocket;
        return tmp;
    }

private:
    SocketHandle s_ = kInvalidSocket;
};

// Non-blocking TCP connect with strict timeout so unreachable peers never hang
UniqueSocket tcp_connect_timeout(const std::string& host, uint16_t port, int timeout_ms = 5000,
                                 const std::atomic<bool>* cancel_flag = nullptr);

// Create a listening TCP server socket (binds port, or ephemeral if port == 0)
UniqueSocket tcp_listen(uint16_t preferred_port, uint16_t& bound_port);

// Wait up to timeout_ms for an incoming connection (returns invalid socket on timeout)
UniqueSocket tcp_accept_timeout(SocketHandle server_sock, int timeout_ms, std::string& peer_ip);

void set_socket_io_timeouts(SocketHandle s, int timeout_ms);
void set_socket_nodelay(SocketHandle s);

bool send_all(SocketHandle s, const void* data, size_t len, const std::atomic<bool>* cancel_flag = nullptr);
bool recv_all(SocketHandle s, void* data, size_t len, const std::atomic<bool>* cancel_flag = nullptr);

// Length-prefixed control frame: [uint32_be length][payload]
struct Frame {
    std::string type;
    std::map<std::string, std::string> fields;
};

bool send_frame(SocketHandle s, const Frame& frame, const std::atomic<bool>* cancel_flag = nullptr);
bool recv_frame(SocketHandle s, Frame& out_frame, const std::atomic<bool>* cancel_flag = nullptr);

// Safe filename & atomic .infinity.part writer (auto-deletes partial file on cancel/error)
std::string sanitize_filename(const std::string& raw_name);
std::filesystem::path unique_destination_path(const std::filesystem::path& dir, const std::string& filename);
std::string format_bytes(uint64_t bytes);
std::string format_speed(double bytes_per_sec);

class AtomicPartFile {
public:
    AtomicPartFile() = default;
    ~AtomicPartFile() { abort(); }

    AtomicPartFile(const AtomicPartFile&) = delete;
    AtomicPartFile& operator=(const AtomicPartFile&) = delete;

    bool open(const std::filesystem::path& final_path);
    [[nodiscard]] bool is_open() const noexcept { return fp_ != nullptr; }
    bool write(const void* data, size_t len);
    // On success final_path() includes any suffix needed to avoid a collision.
    bool commit();
    void abort();

    [[nodiscard]] const std::filesystem::path& final_path() const noexcept { return final_path_; }

private:
    std::FILE* fp_ = nullptr;
    std::filesystem::path final_path_{};
    std::filesystem::path part_path_{};
};

} // namespace infinity::net
