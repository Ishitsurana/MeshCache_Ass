#include "mesh/network.hpp"
#include "mesh/cache.hpp"

#include <cerrno>
#include <charconv>
#include <condition_variable>
#include <csignal>
#include <cstring>
#include <deque>
#include <iostream>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <netdb.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

namespace mesh {
namespace {

constexpr std::size_t max_header = 128;
constexpr std::size_t max_pending = 64;
constexpr unsigned int worker_count = 4;
volatile std::sig_atomic_t stopping = 0;

void stop_server(int) {
    stopping = 1;
}

class Socket {
public:
    explicit Socket(int fd = -1) : fd_(fd) {}
    ~Socket() { if (fd_ >= 0) ::close(fd_); }
    Socket(const Socket&) = delete;
    Socket& operator=(const Socket&) = delete;
    Socket(Socket&& other) noexcept : fd_(other.release()) {}
    Socket& operator=(Socket&& other) noexcept {
        if (this != &other) {
            if (fd_ >= 0) ::close(fd_);
            fd_ = other.release();
        }
        return *this;
    }
    int get() const { return fd_; }
    int release() { return std::exchange(fd_, -1); }
private:
    int fd_;
};

void set_timeouts(int fd) {
    const timeval timeout{10, 0};
    if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) < 0 ||
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout)) < 0) {
        throw std::runtime_error("cannot set socket timeouts");
    }
}

void send_all(int fd, const void* data, std::size_t size) {
    const auto* cursor = static_cast<const unsigned char*>(data);
    while (size > 0) {
        const ssize_t sent = ::send(fd, cursor, size, 0);
        if (sent < 0 && errno == EINTR) continue;
        if (sent <= 0) throw std::runtime_error("socket send failed");
        cursor += sent;
        size -= static_cast<std::size_t>(sent);
    }
}

void send_line(int fd, const std::string& line) {
    send_all(fd, line.data(), line.size());
}

void receive_all(int fd, void* data, std::size_t size) {
    auto* cursor = static_cast<unsigned char*>(data);
    while (size > 0) {
        const ssize_t received = ::recv(fd, cursor, size, 0);
        if (received < 0 && errno == EINTR) continue;
        if (received <= 0) throw std::runtime_error("socket closed or receive timed out");
        cursor += received;
        size -= static_cast<std::size_t>(received);
    }
}

std::string receive_line(int fd) {
    std::string line;
    for (std::size_t i = 0; i < max_header; ++i) {
        char c;
        receive_all(fd, &c, 1);
        if (c == '\n') return line;
        line.push_back(c);
    }
    throw std::runtime_error("protocol header is too long");
}

using Addresses = std::unique_ptr<addrinfo, decltype(&freeaddrinfo)>;

Addresses resolve(const char* host, unsigned short port, bool passive) {
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = passive ? AI_PASSIVE : 0;
    addrinfo* result = nullptr;
    const std::string service = std::to_string(port);
    const int error = getaddrinfo(host, service.c_str(), &hints, &result);
    if (error != 0) throw std::runtime_error(std::string("address lookup failed: ") + gai_strerror(error));
    return Addresses(result, freeaddrinfo);
}

Socket listen_on(unsigned short port) {
    auto addresses = resolve(nullptr, port, true);
    for (auto* address = addresses.get(); address; address = address->ai_next) {
        Socket socket(::socket(address->ai_family, address->ai_socktype, address->ai_protocol));
        if (socket.get() < 0) continue;
        const int reuse = 1;
        setsockopt(socket.get(), SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
        if (::bind(socket.get(), address->ai_addr, address->ai_addrlen) == 0 &&
            ::listen(socket.get(), 64) == 0) return socket;
    }
    throw std::runtime_error("cannot listen on port " + std::to_string(port));
}

Socket connect_to(const std::string& host, unsigned short port) {
    auto addresses = resolve(host.c_str(), port, false);
    for (auto* address = addresses.get(); address; address = address->ai_next) {
        Socket socket(::socket(address->ai_family, address->ai_socktype, address->ai_protocol));
        if (socket.get() < 0) continue;
        set_timeouts(socket.get());
        if (::connect(socket.get(), address->ai_addr, address->ai_addrlen) == 0) return socket;
    }
    throw std::runtime_error("cannot connect to " + host + ":" + std::to_string(port));
}

void handle_client(int fd, const std::filesystem::path& store) {
    try {
        set_timeouts(fd);
        const std::string request = receive_line(fd);
        if (request.size() != 68 || request.compare(0, 4, "GET ") != 0 ||
            !valid_hash(request.substr(4))) {
            send_line(fd, "ERR bad-request\n");
            return;
        }
        const Bytes bytes = get_bytes(request.substr(4), store);
        send_line(fd, "OK " + std::to_string(bytes.size()) + "\n");
        send_all(fd, bytes.data(), bytes.size());
    } catch (const std::exception&) {
        try { send_line(fd, "ERR unavailable\n"); } catch (const std::exception&) {}
    }
}

}  // namespace

void serve(const std::filesystem::path& store, unsigned short port) {
    stopping = 0;
    std::signal(SIGINT, stop_server);
    std::signal(SIGTERM, stop_server);
    std::signal(SIGPIPE, SIG_IGN);
    std::filesystem::create_directories(store);
    Socket listener = listen_on(port);
    std::mutex mutex;
    std::condition_variable ready;
    std::deque<int> pending;
    bool finished = false;
    std::vector<std::thread> workers;
    for (unsigned int i = 0; i < worker_count; ++i) {
        workers.emplace_back([&] {
            for (;;) {
                int fd;
                {
                    std::unique_lock<std::mutex> lock(mutex);
                    ready.wait(lock, [&] { return finished || !pending.empty(); });
                    if (finished && pending.empty()) return;
                    fd = pending.front();
                    pending.pop_front();
                }
                Socket client(fd);
                handle_client(client.get(), store);
            }
        });
    }
    std::cout << "Serving on port " << port << " with " << worker_count << " workers" << std::endl;
    int poll_error = 0;
    while (!stopping) {
        pollfd descriptor{listener.get(), POLLIN, 0};
        const int result = ::poll(&descriptor, 1, 250);
        if (result < 0) {
            if (errno == EINTR) continue;
            poll_error = errno;
            break;
        }
        if (result == 0 || !(descriptor.revents & POLLIN)) continue;
        const int fd = ::accept(listener.get(), nullptr, nullptr);
        if (fd < 0) {
            if (errno == EINTR) continue;
            poll_error = errno;
            break;
        }
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (pending.size() >= max_pending) {
                ::close(fd);
                continue;
            }
            pending.push_back(fd);
        }
        ready.notify_one();
    }
    {
        std::lock_guard<std::mutex> lock(mutex);
        finished = true;
    }
    ready.notify_all();
    for (auto& worker : workers) worker.join();
    if (poll_error) throw std::runtime_error(std::string("server socket failed: ") + std::strerror(poll_error));
}

bool fetch(const std::string& hash, const std::filesystem::path& store,
           const std::string& host, unsigned short port) {
    const auto path = object_path(store, hash);
    if (std::filesystem::exists(path)) {
        get_bytes(hash, store);
        return false;
    }
    std::signal(SIGPIPE, SIG_IGN);
    Socket socket = connect_to(host, port);
    send_line(socket.get(), "GET " + hash + "\n");
    const std::string header = receive_line(socket.get());
    if (header.compare(0, 3, "OK ") != 0) {
        throw std::runtime_error("peer returned " + header);
    }
    std::size_t size = 0;
    const char* begin = header.data() + 3;
    const char* end = header.data() + header.size();
    const auto parsed = std::from_chars(begin, end, size);
    if (parsed.ec != std::errc{} || parsed.ptr != end || size > max_object_bytes) {
        throw std::runtime_error("invalid object size from peer");
    }
    Bytes bytes(size);
    receive_all(socket.get(), bytes.data(), bytes.size());
    if (sha256(bytes) != hash) throw std::runtime_error("received object failed integrity check");
    put_bytes(bytes, store);
    return true;
}

}  // namespace mesh
