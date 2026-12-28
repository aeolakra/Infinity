#include "net/infinity_proto.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <mutex>
#include <sstream>

#if !defined(_WIN32)
#  include <cerrno>
#  include <fcntl.h>
#  include <netinet/tcp.h>
#  include <sys/select.h>
#endif

namespace infinity::net {

void ensure_sockets_initialized() {
#if defined(_WIN32)
    static std::once_flag once;
    std::call_once(once, []() {
        WSADATA wd{};
        (void)WSAStartup(MAKEWORD(2, 2), &wd);
    });
#endif
}

void close_socket_raw(SocketHandle s) noexcept {
    if (s == kInvalidSocket) return;
#if defined(_WIN32)
    ::shutdown(s, SD_BOTH);
    ::closesocket(s);
#else
    ::shutdown(s, SHUT_RDWR);
    ::close(s);
#endif
}

void set_socket_io_timeouts(SocketHandle s, int timeout_ms) {
    if (s == kInvalidSocket) return;
#if defined(_WIN32)
    DWORD tv = static_cast<DWORD>(std::max(500, timeout_ms));
    ::setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&tv), sizeof(tv));
    ::setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&tv), sizeof(tv));
#else
    timeval tv{};
    tv.tv_sec = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms % 1000) * 1000;
    ::setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    ::setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
#endif
}

void set_socket_nodelay(SocketHandle s) {
    if (s == kInvalidSocket) return;
    int one = 1;
    ::setsockopt(s, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&one), sizeof(one));
    int buf_sz = 512 * 1024;
    ::setsockopt(s, SOL_SOCKET, SO_SNDBUF, reinterpret_cast<const char*>(&buf_sz), sizeof(buf_sz));
    ::setsockopt(s, SOL_SOCKET, SO_RCVBUF, reinterpret_cast<const char*>(&buf_sz), sizeof(buf_sz));
}

UniqueSocket tcp_connect_timeout(const std::string& host, uint16_t port, int timeout_ms,
                                 const std::atomic<bool>* cancel_flag) {
    ensure_sockets_initialized();
    UniqueSocket sock(::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP));
    if (!sock.valid()) return {};

    // Switch to non-blocking for bounded connect
#if defined(_WIN32)
    u_long nb = 1;
    ioctlsocket(sock.get(), FIONBIO, &nb);
#else
    int flags = fcntl(sock.get(), F_GETFL, 0);
    fcntl(sock.get(), F_SETFL, flags | O_NONBLOCK);
#endif

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    if (inet_pton(AF_INET, host.c_str(), &addr.sin_addr) != 1) {
        return {};
    }

    int rc = ::connect(sock.get(), reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
    if (rc != 0) {
        bool in_progress = false;
#if defined(_WIN32)
        int err = WSAGetLastError();
        in_progress = (err == WSAEWOULDBLOCK || err == WSAEINPROGRESS);
#else
        in_progress = (errno == EINPROGRESS || errno == EWOULDBLOCK);
#endif
        if (!in_progress) return {};

        int waited = 0;
        constexpr int kStepMs = 150;
        bool connected = false;
        while (waited < timeout_ms) {
            if (cancel_flag && cancel_flag->load()) return {};
            fd_set wfds, efds;
            FD_ZERO(&wfds);
            FD_ZERO(&efds);
            FD_SET(sock.get(), &wfds);
            FD_SET(sock.get(), &efds);
            timeval tv{0, kStepMs * 1000};
            int sel = ::select(static_cast<int>(sock.get()) + 1, nullptr, &wfds, &efds, &tv);
            if (sel > 0) {
                int so_err = 0;
#if defined(_WIN32)
                int len = sizeof(so_err);
#else
                socklen_t len = sizeof(so_err);
#endif
                ::getsockopt(sock.get(), SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&so_err), &len);
                if (so_err == 0 && FD_ISSET(sock.get(), &wfds)) {
                    connected = true;
                }
                break;
            }
            waited += kStepMs;
        }
        if (!connected) return {};
    }

    // Restore blocking mode + bounded I/O timeouts
#if defined(_WIN32)
    u_long blk = 0;
    ioctlsocket(sock.get(), FIONBIO, &blk);
#else
    int fl = fcntl(sock.get(), F_GETFL, 0);
    fcntl(sock.get(), F_SETFL, fl & ~O_NONBLOCK);
#endif
    set_socket_io_timeouts(sock.get(), 10000);
    set_socket_nodelay(sock.get());
    return sock;
}

UniqueSocket tcp_listen(uint16_t preferred_port, uint16_t& bound_port) {
    ensure_sockets_initialized();
    UniqueSocket sock(::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP));
    if (!sock.valid()) return {};

    int reuse = 1;
    ::setsockopt(sock.get(), SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(preferred_port);

    if (::bind(sock.get(), reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        // Fallback to OS ephemeral port if preferred port is busy
        addr.sin_port = 0;
        if (::bind(sock.get(), reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
            return {};
        }
    }
    if (::listen(sock.get(), 16) != 0) return {};

    sockaddr_in actual{};
#if defined(_WIN32)
    int len = sizeof(actual);
#else
    socklen_t len = sizeof(actual);
#endif
    if (::getsockname(sock.get(), reinterpret_cast<sockaddr*>(&actual), &len) == 0) {
        bound_port = ntohs(actual.sin_port);
    }
    return sock;
}

UniqueSocket tcp_accept_timeout(SocketHandle server_sock, int timeout_ms, std::string& peer_ip) {
    if (server_sock == kInvalidSocket) return {};
    fd_set rfds;
    FD_ZERO(&rfds);
    FD_SET(server_sock, &rfds);
    timeval tv{};
    tv.tv_sec = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms % 1000) * 1000;
    int sel = ::select(static_cast<int>(server_sock) + 1, &rfds, nullptr, nullptr, &tv);
    if (sel <= 0 || !FD_ISSET(server_sock, &rfds)) return {};

    sockaddr_in peer{};
#if defined(_WIN32)
    int len = sizeof(peer);
#else
    socklen_t len = sizeof(peer);
#endif
    UniqueSocket client(::accept(server_sock, reinterpret_cast<sockaddr*>(&peer), &len));
    if (!client.valid()) return {};
    char buf[INET_ADDRSTRLEN]{};
    if (inet_ntop(AF_INET, &peer.sin_addr, buf, sizeof(buf))) {
        peer_ip = buf;
    }
    set_socket_io_timeouts(client.get(), 10000);
    set_socket_nodelay(client.get());
    return client;
}

bool send_all(SocketHandle s, const void* data, size_t len, const std::atomic<bool>* cancel_flag) {
    const auto* p = static_cast<const uint8_t*>(data);
    size_t sent = 0;
    while (sent < len) {
        if (cancel_flag && cancel_flag->load()) return false;
        int chunk = static_cast<int>(std::min<size_t>(len - sent, 256 * 1024));
        int n = ::send(s, reinterpret_cast<const char*>(p + sent), chunk, 0);
        if (n <= 0) return false;
        sent += static_cast<size_t>(n);
    }
    return true;
}

bool recv_all(SocketHandle s, void* data, size_t len, const std::atomic<bool>* cancel_flag) {
    auto* p = static_cast<uint8_t*>(data);
    size_t got = 0;
    while (got < len) {
        if (cancel_flag && cancel_flag->load()) return false;
        int chunk = static_cast<int>(std::min<size_t>(len - got, 256 * 1024));
        int n = ::recv(s, reinterpret_cast<char*>(p + got), chunk, 0);
        if (n <= 0) return false;
        got += static_cast<size_t>(n);
    }
    return true;
}

namespace {

std::string escape_val(const std::string& in) {
    std::string out;
    out.reserve(in.size());
    for (char c : in) {
        if (c == '\\') out += "\\\\";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else out.push_back(c);
    }
    return out;
}

std::string unescape_val(const std::string& in) {
    std::string out;
    out.reserve(in.size());
    for (size_t i = 0; i < in.size(); ++i) {
        if (in[i] == '\\' && i + 1 < in.size()) {
            char n = in[++i];
            if (n == 'n') out.push_back('\n');
            else if (n == 'r') out.push_back('\r');
            else out.push_back(n);
        } else {
            out.push_back(in[i]);
        }
    }
    return out;
}

} // namespace

bool send_frame(SocketHandle s, const Frame& frame, const std::atomic<bool>* cancel_flag) {
    std::ostringstream os;
    os << frame.type << "\n";
    for (const auto& [k, v] : frame.fields) {
        os << k << "=" << escape_val(v) << "\n";
    }
    std::string payload = os.str();
    uint32_t len_be = htonl(static_cast<uint32_t>(payload.size()));
    return send_all(s, &len_be, sizeof(len_be), cancel_flag) &&
           send_all(s, payload.data(), payload.size(), cancel_flag);
}

bool recv_frame(SocketHandle s, Frame& out_frame, const std::atomic<bool>* cancel_flag) {
    uint32_t len_be = 0;
    if (!recv_all(s, &len_be, sizeof(len_be), cancel_flag)) return false;
    uint32_t len = ntohl(len_be);
    if (len == 0 || len > 4 * 1024 * 1024) return false;
    std::string payload(len, '\0');
    if (!recv_all(s, payload.data(), len, cancel_flag)) return false;

    out_frame = Frame{};
    std::istringstream is(payload);
    if (!std::getline(is, out_frame.type)) return false;
    std::string line;
    while (std::getline(is, line)) {
        auto eq = line.find('=');
        if (eq != std::string::npos) {
            out_frame.fields[line.substr(0, eq)] = unescape_val(line.substr(eq + 1));
        }
    }
    return !out_frame.type.empty();
}

std::string sanitize_filename(const std::string& raw_name) {
    std::filesystem::path p(raw_name);
    std::string name = p.filename().string();
    std::string out;
    out.reserve(name.size());
    for (unsigned char c : name) {
        if (c < 32 || c == '<' || c == '>' || c == ':' || c == '"' ||
            c == '/' || c == '\\' || c == '|' || c == '?' || c == '*') {
            out.push_back('_');
        } else {
            out.push_back(static_cast<char>(c));
        }
    }
    if (out.empty() || out == "." || out == "..") out = "received_file";
    return out;
}

std::filesystem::path unique_destination_path(const std::filesystem::path& dir, const std::string& filename) {
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    std::string safe = sanitize_filename(filename);
    std::filesystem::path candidate = dir / safe;
    if (!std::filesystem::exists(candidate, ec)) return candidate;

    std::string stem = candidate.stem().string();
    std::string ext = candidate.extension().string();
    for (int i = 1; i < 10000; ++i) {
        auto next = dir / (stem + " (" + std::to_string(i) + ")" + ext);
        if (!std::filesystem::exists(next, ec)) return next;
    }
    return dir / (stem + "_new" + ext);
}

std::string format_bytes(uint64_t bytes) {
    char buf[64];
    if (bytes >= 1024ULL * 1024ULL * 1024ULL) {
        std::snprintf(buf, sizeof(buf), "%.2f GB", static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0));
    } else if (bytes >= 1024ULL * 1024ULL) {
        std::snprintf(buf, sizeof(buf), "%.1f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
    } else if (bytes >= 1024ULL) {
        std::snprintf(buf, sizeof(buf), "%.1f KB", static_cast<double>(bytes) / 1024.0);
    } else {
        std::snprintf(buf, sizeof(buf), "%llu B", static_cast<unsigned long long>(bytes));
    }
    return buf;
}

std::string format_speed(double bytes_per_sec) {
    if (bytes_per_sec <= 0.0) return "0 KB/s";
    char buf[64];
    if (bytes_per_sec >= 1024.0 * 1024.0) {
        std::snprintf(buf, sizeof(buf), "%.1f MB/s", bytes_per_sec / (1024.0 * 1024.0));
    } else {
        std::snprintf(buf, sizeof(buf), "%.0f KB/s", bytes_per_sec / 1024.0);
    }
    return buf;
}

bool AtomicPartFile::open(const std::filesystem::path& final_path) {
    abort();
    final_path_ = final_path;
    part_path_ = final_path;
    part_path_ += ".infinity.part";
    committed_ = false;
    std::error_code ec;
    std::filesystem::create_directories(final_path_.parent_path(), ec);
#if defined(_WIN32)
    fp_ = _wfopen(part_path_.wstring().c_str(), L"wb");
#else
    fp_ = std::fopen(part_path_.string().c_str(), "wb");
#endif
    return fp_ != nullptr;
}

bool AtomicPartFile::write(const void* data, size_t len) {
    if (!fp_) return false;
    if (len == 0) return true;
    return std::fwrite(data, 1, len, fp_) == len;
}

bool AtomicPartFile::commit() {
    if (!fp_) return false;
    std::fflush(fp_);
    std::fclose(fp_);
    fp_ = nullptr;
    std::error_code ec;
    std::filesystem::rename(part_path_, final_path_, ec);
    if (ec) {
        std::filesystem::remove(part_path_, ec);
        return false;
    }
    committed_ = true;
    return true;
}

void AtomicPartFile::abort() {
    if (fp_) {
        std::fclose(fp_);
        fp_ = nullptr;
    }
    if (!committed_ && !part_path_.empty()) {
        std::error_code ec;
        std::filesystem::remove(part_path_, ec);
        part_path_.clear();
    }
}

} // namespace infinity::net
