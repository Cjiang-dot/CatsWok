#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include "obs_stream.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <thread>
#include <vector>

namespace kitchen {
namespace {
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;
using Bytes = std::vector<std::uint8_t>;

#ifdef _WIN32
using SocketHandle = SOCKET;
using PollFd = WSAPOLLFD;
using AddressSize = int;
constexpr SocketHandle invalidSocket = INVALID_SOCKET;
int waitSockets(PollFd* sockets, int count, int ms) { return WSAPoll(sockets, count, ms); }
bool retrySocket() {
    const int error = WSAGetLastError();
    return error == WSAEWOULDBLOCK || error == WSAEINTR;
}
#else
using SocketHandle = int;
using PollFd = pollfd;
using AddressSize = socklen_t;
constexpr SocketHandle invalidSocket = -1;
int waitSockets(PollFd* sockets, int count, int ms) { return poll(sockets, count, ms); }
bool retrySocket() { return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR; }
#endif

struct Socket {
    explicit Socket(SocketHandle fd = invalidSocket) : fd(fd) {}
    Socket(const Socket&) = delete;
    Socket& operator=(const Socket&) = delete;
    Socket(Socket&& other) noexcept : fd(other.fd) { other.fd = invalidSocket; }
    ~Socket() { close(); }

    void close() {
        if (fd == invalidSocket) return;
#ifdef _WIN32
        closesocket(fd);
#else
        ::close(fd);
#endif
        fd = invalidSocket;
    }
    explicit operator bool() const { return fd != invalidSocket; }

    void abort() {
        // Stop closes active streams even when a browser has stopped reading.
        const linger reset{1, 0};
        setsockopt(fd, SOL_SOCKET, SO_LINGER, reinterpret_cast<const char*>(&reset), sizeof reset);
        close();
    }

    bool nonblocking() const {
#ifdef _WIN32
        u_long enabled = 1;
        return ioctlsocket(fd, FIONBIO, &enabled) == 0;
#else
        if (fcntl(fd, F_SETFD, FD_CLOEXEC) < 0 || fcntl(fd, F_SETFL, O_NONBLOCK) < 0) return false;
#ifdef SO_NOSIGPIPE
        int enabled = 1;
        return setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &enabled, sizeof enabled) == 0;
#else
        return true;
#endif
#endif
    }

    SocketHandle fd;
};

int sendBytes(SocketHandle fd, const void* data, std::size_t count) {
#ifdef MSG_NOSIGNAL
    constexpr int flags = MSG_NOSIGNAL;
#else
    constexpr int flags = 0;
#endif
    return static_cast<int>(send(fd, static_cast<const char*>(data),
                                static_cast<int>(std::min<std::size_t>(count, 64 * 1024)), flags));
}

std::uint32_t rotate(std::uint32_t value, unsigned bits) {
    return (value << bits) | (value >> (32 - bits));
}

// A valid handshake key and the RFC 6455 GUID occupy 60 bytes before padding.
std::string acceptKey(std::string_view key) {
    constexpr std::string_view guid = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
    std::array<std::uint8_t, 128> message{};
    std::copy(key.begin(), key.end(), message.begin());
    std::copy(guid.begin(), guid.end(), message.begin() + key.size());
    message[60] = 0x80;
    message[126] = 1;
    message[127] = 0xe0;
    std::array<std::uint32_t, 5> sha{0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476, 0xc3d2e1f0};
    for (unsigned block : {0u, 64u}) {
        std::uint32_t words[80];
        for (unsigned i = 0; i < 16; ++i) {
            const auto* p = message.data() + block + i * 4;
            words[i] = (std::uint32_t(p[0]) << 24) | (std::uint32_t(p[1]) << 16) |
                       (std::uint32_t(p[2]) << 8) | p[3];
        }
        for (unsigned i = 16; i < 80; ++i)
            words[i] = rotate(words[i - 3] ^ words[i - 8] ^ words[i - 14] ^ words[i - 16], 1);
        auto [a, b, c, d, e] = sha;
        for (unsigned i = 0; i < 80; ++i) {
            std::uint32_t f, k;
            if (i < 20) { f = (b & c) | (~b & d); k = 0x5a827999; }
            else if (i < 40) { f = b ^ c ^ d; k = 0x6ed9eba1; }
            else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8f1bbcdc; }
            else { f = b ^ c ^ d; k = 0xca62c1d6; }
            const auto temp = rotate(a, 5) + f + e + k + words[i];
            e = d; d = c; c = rotate(b, 30); b = a; a = temp;
        }
        sha[0] += a; sha[1] += b; sha[2] += c; sha[3] += d; sha[4] += e;
    }

    constexpr char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string encoded;
    std::uint32_t buffer = 0;
    unsigned bits = 0;
    for (auto word : sha) {
        for (int shift = 24; shift >= 0; shift -= 8) {
            buffer = (buffer << 8) | ((word >> shift) & 0xff);
            bits += 8;
            while (bits >= 6) {
                bits -= 6;
                encoded += alphabet[(buffer >> bits) & 63];
            }
        }
    }
    encoded += alphabet[(buffer << (6 - bits)) & 63];
    return encoded + '=';
}

constexpr std::string_view obsPage = R"html(<!doctype html>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>CatsWok</title>
<style>
html,body{width:100%;height:100%;margin:0;padding:0;background:transparent;overflow:hidden}
canvas{display:block;width:100%;height:100%;object-fit:contain}
</style>
<canvas width="1" height="1"></canvas>
<script>
const canvas = document.querySelector('canvas');
const context = canvas.getContext('2d', {alpha:true});
let delay = 500;
function connect() {
    const socket = new WebSocket('ws://' + location.host + '/ws');
    socket.binaryType = 'arraybuffer';
    socket.onmessage = ({data}) => {
        if (data.byteLength < 8) return;
        const header = new DataView(data);
        const width = header.getUint32(0, true);
        const height = header.getUint32(4, true);
        if (!width || !height || width > 8192 || height > 8192 ||
            width * height * 4 !== data.byteLength - 8) return;
        if (canvas.width !== width || canvas.height !== height) {
            canvas.width = width;
            canvas.height = height;
        }
        context.putImageData(new ImageData(new Uint8ClampedArray(data, 8), width, height), 0, 0);
        delay = 500;
    };
    socket.onclose = () => {
        context.clearRect(0, 0, canvas.width, canvas.height);
        setTimeout(connect, delay);
        delay = Math.min(4000, delay * 2);
    };
}
connect();
// Keep the source page available when the browser is reopened before CatsWok.
if ('serviceWorker' in navigator)
    navigator.serviceWorker.register('/obs?worker').catch(() => {});
</script>)html";

constexpr std::string_view obsWorker = R"js(
const cacheName = 'catswok-obs-shell-v1';
self.addEventListener('install', event => {
    event.waitUntil(caches.open(cacheName).then(cache => cache.add('/obs')).then(() => self.skipWaiting()));
});
self.addEventListener('activate', event => { event.waitUntil(self.clients.claim()); });
self.addEventListener('fetch', event => {
    if (event.request.mode !== 'navigate' || new URL(event.request.url).pathname !== '/obs') return;
    event.respondWith((async () => {
        const cache = await caches.open(cacheName);
        try {
            const page = await fetch(event.request);
            if (page.ok) await cache.put('/obs', page.clone());
            return page;
        } catch {
            return (await cache.match('/obs')) || Response.error();
        }
    })());
});
)js";

std::string_view trim(std::string_view value) {
    const auto start = value.find_first_not_of(" \t");
    return start == value.npos ? std::string_view{} :
        value.substr(start, value.find_last_not_of(" \t") - start + 1);
}

bool equalFolded(std::string_view a, std::string_view b) {
    const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c; };
    return a.size() == b.size() &&
        std::equal(a.begin(), a.end(), b.begin(), [&](char x, char y) { return lower(x) == lower(y); });
}

bool hasToken(std::string_view list, std::string_view token) {
    while (!list.empty()) {
        const auto comma = list.find(',');
        if (equalFolded(trim(list.substr(0, comma)), token)) return true;
        if (comma == list.npos) break;
        list.remove_prefix(comma + 1);
    }
    return false;
}

std::optional<std::string_view> header(std::string_view request, std::string_view name) {
    auto end = request.find("\r\n");
    while (end != request.npos) {
        request.remove_prefix(end + 2);
        end = request.find("\r\n");
        if (end == 0 || end == request.npos) break;
        const auto line = request.substr(0, end);
        const auto colon = line.find(':');
        if (colon != line.npos && equalFolded(line.substr(0, colon), name)) return trim(line.substr(colon + 1));
    }
    return std::nullopt;
}

bool validKey(std::string_view key) {
    if (key.size() != 24 || key.substr(22) != "==" ||
        std::string_view("AQgw").find(key[21]) == key.npos) return false;
    return std::all_of(key.begin(), key.begin() + 21, [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
               (c >= '0' && c <= '9') || c == '+' || c == '/';
    });
}

std::string http(std::string_view status, std::string_view body = {}, std::string_view host = {}) {
    std::string response = "HTTP/1.1 ";
    response += status;
    response += "\r\nConnection: close\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\n";
    if (!host.empty()) {
        response += "Content-Type: text/html; charset=utf-8\r\n"
                    "Content-Security-Policy: default-src 'none'; style-src 'unsafe-inline'; "
                    "script-src 'unsafe-inline'; worker-src 'self'; connect-src ws://";
        response += host;
        response += "\r\n";
    } else if (!body.empty()) {
        response += "Content-Type: application/javascript; charset=utf-8\r\n";
    }
    response += "Content-Length: " + std::to_string(body.size()) + "\r\n\r\n";
    response += body;
    return response;
}

struct Frame {
    explicit Frame(std::size_t size) : bytes(new std::uint8_t[size]), size(size) {}
    std::unique_ptr<std::uint8_t[]> bytes;
    std::size_t size;
    std::uint64_t hash = 0;
    std::uint64_t number = 0;
};

std::uint8_t* binaryHeader(std::uint8_t* out, std::size_t size) {
    *out++ = 0x82;
    if (size <= 125) {
        *out++ = static_cast<std::uint8_t>(size);
    } else if (size <= 65535) {
        *out++ = 126;
        *out++ = static_cast<std::uint8_t>(size >> 8);
        *out++ = static_cast<std::uint8_t>(size);
    } else {
        *out++ = 127;
        for (int shift = 56; shift >= 0; shift -= 8) *out++ = static_cast<std::uint8_t>(std::uint64_t(size) >> shift);
    }
    return out;
}

void littleEndian(std::uint8_t* out, std::uint32_t value) {
    for (int i = 0; i < 4; ++i) out[i] = static_cast<std::uint8_t>(value >> (i * 8));
}

constexpr auto makeReciprocals() {
    std::array<std::uint32_t, 256> table{};
    for (std::uint32_t alpha = 1; alpha < 256; ++alpha)
        table[alpha] = ((255u << 24) + alpha - 1) / alpha;
    return table;
}
constexpr auto reciprocals = makeReciprocals();

constexpr int maxClients = 4;
constexpr int maxSockets = 8;
constexpr std::size_t maxHttpHeader = 8192;
constexpr auto requestDeadline = 2s;
constexpr auto sendDeadline = 4s;

enum class Phase { request, response, upgrade, stream, closing, draining };

struct Client {
    explicit Client(Socket&& socket) : socket(std::move(socket)) {}

    Socket socket;
    Phase phase = Phase::request;
    Clock::time_point deadline = Clock::now() + requestDeadline;
    std::string input;
    std::string response;
    Bytes control;
    std::shared_ptr<const Frame> frame;
    std::uint64_t lastFrame = 0;
    std::size_t sent = 0;
    std::size_t controlSent = 0;

    void handleRequest(std::string_view host, int reserved) {
        const auto end = input.find("\r\n\r\n");
        if (end == input.npos && input.size() < maxHttpHeader) return;
        const std::string_view request(input.data(), std::min(input.size(), end));
        const auto line = request.substr(0, request.find("\r\n"));
        const auto reqHost = header(input, "Host");
        phase = Phase::response;

        if (end == input.npos || end >= maxHttpHeader || !reqHost || *reqHost != host) {
            response = http("400 Bad Request");
        } else if (line == "GET /obs HTTP/1.1" || line == "GET /obs HTTP/1.0") {
            response = http("200 OK", obsPage, host);
        } else if (line == "GET /obs?worker HTTP/1.1") {
            response = http("200 OK", obsWorker);
        } else if (line == "GET /ws HTTP/1.1") {
            const auto key = header(input, "Sec-WebSocket-Key").value_or("");
            const auto origin = header(input, "Origin");
            if (origin && *origin != "http://" + std::string(host)) {
                response = http("403 Forbidden");
            } else if (header(input, "Sec-WebSocket-Version") != "13" || !validKey(key) ||
                       !hasToken(header(input, "Connection").value_or(""), "upgrade") ||
                       !hasToken(header(input, "Upgrade").value_or(""), "websocket")) {
                response = http("400 Bad Request");
            } else if (reserved >= maxClients) {
                response = http("503 Service Unavailable");
            } else {
                response = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\n"
                           "Connection: Upgrade\r\nSec-WebSocket-Accept: " + acceptKey(key) + "\r\n\r\n";
                phase = Phase::upgrade;
            }
        } else {
            response = http("404 Not Found");
        }
        input.clear();
        deadline = Clock::now() + requestDeadline;
    }

    bool counted() const { return phase == Phase::stream || phase == Phase::closing; }
    bool reserved() const { return counted() || phase == Phase::upgrade; }
    bool wantsWrite() const { return !response.empty() || frame || !control.empty(); }

    void offer(const std::shared_ptr<const Frame>& latest) {
        if (phase == Phase::stream && !frame && control.empty() && latest && latest->number != lastFrame) {
            frame = latest;
            deadline = Clock::now() + sendDeadline;
        }
    }

    bool read(std::string_view host, int reserved) {
        char data[4096];
        const auto size = recv(socket.fd, data, sizeof data, 0);
        if (size <= 0) return size < 0 && retrySocket();
        if (phase != Phase::request && phase != Phase::stream) return true;
        input.append(data, static_cast<std::size_t>(size));
        if (phase == Phase::request) handleRequest(host, reserved);
        else return readControls();
        return true;
    }

    bool readControls() {
        while (input.size() >= 2) {
            const auto first = static_cast<unsigned char>(input[0]);
            const auto second = static_cast<unsigned char>(input[1]);
            const std::size_t length = second & 0x7f;
            if ((first != 0x88 && first != 0x89 && first != 0x8a) || !(second & 0x80) ||
                length > 125 || (first == 0x88 && length == 1))
                return false;
            if (input.size() < length + 6) return true;
            if (first == 0x88 || (first == 0x89 && control.empty())) {
                if (first == 0x88) phase = Phase::closing;
                // A partly written packet must finish before the next frame can start.
                if (controlSent != 0) return false;
                if (!frame) deadline = Clock::now() + sendDeadline;
                control.assign({static_cast<std::uint8_t>(first == 0x89 ? 0x8a : 0x88),
                                static_cast<std::uint8_t>(length)});
                for (std::size_t i = 0; i < length; ++i) control.push_back(input[i + 6] ^ input[2 + (i % 4)]);
            }
            input.erase(0, length + 6);
            if (phase == Phase::closing) break;
        }
        return true;
    }

    bool write() {
        const void* data = nullptr;
        std::size_t size = 0;
        std::size_t* offset = &sent;
        if (!response.empty()) {
            data = response.data(); size = response.size();
        } else if (frame && (sent || control.empty())) {
            data = frame->bytes.get(); size = frame->size;
        } else if (!control.empty()) {
            data = control.data(); size = control.size(); offset = &controlSent;
        }
        if (!data) return true;
        const auto count = sendBytes(socket.fd, static_cast<const char*>(data) + *offset, size - *offset);
        if (count <= 0) return count < 0 && retrySocket();
        *offset += count;
        if (*offset < size) return true;

        *offset = 0;
        if (!response.empty()) {
            const auto upgraded = phase == Phase::upgrade;
            response.clear();
            if (upgraded) phase = Phase::stream;
            else finish();
        } else if (offset == &controlSent) {
            control.clear();
            if (phase == Phase::closing) finish();
        } else {
            lastFrame = frame->number;
            frame.reset();
        }
        return true;
    }

    void finish() {
        // Let the browser acknowledge the response and close its half of the connection.
#ifdef _WIN32
        shutdown(socket.fd, SD_SEND);
#else
        shutdown(socket.fd, SHUT_WR);
#endif
        phase = Phase::draining;
        deadline = Clock::now() + requestDeadline;
    }

    bool expired(Clock::time_point now) const {
        return now >= deadline && (phase != Phase::stream || wantsWrite());
    }
};

std::optional<std::uint16_t> environmentPort() {
    if (const char* value = std::getenv("CATSWOK_OBS_PORT")) {
        unsigned parsed = 0;
        const std::string_view input(value);
        const auto end = input.data() + input.size();
        const auto result = std::from_chars(input.data(), end, parsed);
        if (result.ec == std::errc{} && result.ptr == end && parsed <= 65535) return static_cast<std::uint16_t>(parsed);
    }
    return std::nullopt;
}
} // namespace

struct ObsStream::Worker {
    ~Worker() {
        running = false;
        if (thread.joinable()) thread.join();
        listener.close();
#ifdef _WIN32
        if (winsock) WSACleanup();
#endif
    }

    bool prepare(std::optional<std::uint16_t> requested) {
#ifdef _WIN32
        WSADATA data;
        winsock = WSAStartup(MAKEWORD(2, 2), &data) == 0;
        if (!winsock) return false;
#endif
        if (requested) return listenAt(*requested);
        for (std::uint16_t attempt = 47291; attempt <= 47310; ++attempt)
            if (listenAt(attempt)) return true;
        return listenAt(0);
    }

    bool listenAt(std::uint16_t attempt) {
        Socket candidate(socket(AF_INET, SOCK_STREAM, IPPROTO_TCP));
        if (!candidate || !candidate.nonblocking()) return false;
        const int enabled = 1;
#ifdef _WIN32
        constexpr int reuse = SO_EXCLUSIVEADDRUSE;
#else
        constexpr int reuse = SO_REUSEADDR;
#endif
        if (setsockopt(candidate.fd, SOL_SOCKET, reuse, reinterpret_cast<const char*>(&enabled), sizeof enabled))
            return false;
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        address.sin_port = htons(attempt);
        AddressSize size = sizeof address;
        if (bind(candidate.fd, reinterpret_cast<sockaddr*>(&address), size) || listen(candidate.fd, maxSockets) ||
            getsockname(candidate.fd, reinterpret_cast<sockaddr*>(&address), &size)) return false;

        port = ntohs(address.sin_port);
        listener.fd = candidate.fd;
        candidate.fd = invalidSocket;
        return true;
    }

    void loop() {
        const auto host = "127.0.0.1:" + std::to_string(port);
        // Stable slots keep poll descriptors paired with their owning clients.
        std::array<std::unique_ptr<Client>, maxSockets> clients;
        while (running) {
            std::array<PollFd, maxSockets + 1> active{};
            std::array<int, maxSockets + 1> slots{};
            active[0] = {listener.fd, POLLRDNORM, 0};
            int count = 1;
            int reserved = 0;
            const auto snapshot = std::atomic_load_explicit(&latest, std::memory_order_acquire);
            for (int i = 0; i < maxSockets; ++i) {
                if (auto& client = clients[i]) {
                    client->offer(snapshot);
                    reserved += client->reserved();
                    slots[count] = i;
                    active[count++] = {client->socket.fd,
                                       static_cast<short>(POLLRDNORM | (client->wantsWrite() ? POLLWRNORM : 0)), 0};
                }
            }
            if (waitSockets(active.data(), count, reserved ? 8 : 40) < 0) {
                if (retrySocket()) continue;
                break;
            }
            if (active[0].revents & (POLLERR | POLLHUP | POLLNVAL)) break;

            const auto now = Clock::now();
            int connected = 0;
            for (int i = 1; i < count; ++i) {
                auto& client = clients[slots[i]];
                const auto events = active[i].revents;
                const bool wasReserved = client->reserved();
                if (client->expired(now)) client->socket.abort();
                if (!client->socket || (events & (POLLERR | POLLHUP | POLLNVAL)) ||
                    ((events & POLLRDNORM) && !client->read(host, reserved)) ||
                    ((events & POLLWRNORM) && !client->write())) client.reset();
                reserved += int(client && client->reserved()) - int(wasReserved);
                connected += client && client->counted();
            }
            clientCount.store(connected, std::memory_order_relaxed);

            if (active[0].revents & POLLRDNORM) {
                // Bound both pending requests and upgraded connections.
                auto slot = std::find_if(clients.begin(), clients.end(), [](const auto& item) { return !item; });
                Socket incoming(accept(listener.fd, nullptr, nullptr));
                if (slot != clients.end() && incoming && incoming.nonblocking())
                    *slot = std::make_unique<Client>(std::move(incoming));
            }
        }
        for (auto& client : clients)
            if (client) client->socket.abort();
    }

    Socket listener;
    std::uint16_t port = 0;
#ifdef _WIN32
    bool winsock = false;
#endif
    std::atomic<bool> running{true};
    std::atomic<int> clientCount{0};
    std::thread thread;
    std::shared_ptr<const Frame> latest;
};

ObsStream::ObsStream() = default;
ObsStream::~ObsStream() = default;

bool ObsStream::start(std::optional<std::uint16_t> requestedPort) {
    if (port()) return true;
    stop();
    try {
        auto worker = std::make_unique<Worker>();
        if (!worker->prepare(requestedPort ? requestedPort : environmentPort())) return false;
        worker->thread = std::thread([server = worker.get()] {
            try { server->loop(); }
            catch (const std::exception&) {}
            server->clientCount = 0;
            server->running = false;
        });
        worker_ = std::move(worker);
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

void ObsStream::stop() { worker_.reset(); }
std::uint16_t ObsStream::port() const { return worker_ && worker_->running ? worker_->port : 0; }
std::string ObsStream::url() const {
    const auto boundPort = port();
    return boundPort ? "http://127.0.0.1:" + std::to_string(boundPort) + "/obs" : std::string{};
}
bool ObsStream::hasClients() const {
    return worker_ && worker_->clientCount.load(std::memory_order_relaxed) > 0;
}

void ObsStream::publishPremultipliedBGRA(const std::uint8_t* bgra, int width, int height, int stride) {
    if (!hasClients() || !bgra || width <= 0 || height <= 0 || width > 8192 || height > 8192 || stride < width * 4)
        return;
    const auto payloadSize = 8 + std::size_t(width) * height * 4;
    const auto prefixSize = payloadSize <= 125 ? 2 : (payloadSize <= 65535 ? 4 : 10);
    std::shared_ptr<Frame> frame;
    try { frame = std::make_shared<Frame>(payloadSize + prefixSize); }
    catch (const std::bad_alloc&) { return; }
    auto* out = binaryHeader(frame->bytes.get(), payloadSize);
    littleEndian(out, width);
    littleEndian(out + 4, height);
    out += 8;

    std::uint64_t hash = 14695981039346656037ull;
    for (int y = 0; y < height; ++y) {
        const auto* pixel = bgra + std::size_t(stride) * y;
        for (int x = 0; x < width; ++x, pixel += 4, out += 4) {
            const auto alpha = pixel[3];
            const auto unpremultiply = [&](std::uint8_t channel) {
                return std::uint8_t((std::min(channel, alpha) * reciprocals[alpha] + (1u << 23)) >> 24);
            };
            out[0] = alpha == 255 ? pixel[2] : unpremultiply(pixel[2]);
            out[1] = alpha == 255 ? pixel[1] : unpremultiply(pixel[1]);
            out[2] = alpha == 255 ? pixel[0] : unpremultiply(pixel[0]);
            out[3] = alpha;
            std::uint32_t rgba;
            std::memcpy(&rgba, out, sizeof rgba);
            hash = (hash ^ rgba) * 1099511628211ull;
        }
    }
    const auto last = std::atomic_load_explicit(&worker_->latest, std::memory_order_acquire);
    if (last && hash == last->hash && frame->size == last->size &&
        std::memcmp(frame->bytes.get(), last->bytes.get(), frame->size) == 0) return;
    frame->hash = hash;
    frame->number = last ? last->number + 1 : 1;
    std::atomic_store_explicit(&worker_->latest, std::shared_ptr<const Frame>(std::move(frame)),
                               std::memory_order_release);
}

}
