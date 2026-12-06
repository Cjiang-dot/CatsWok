#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include "core/obs_stream.h"
#include "core/session.h"
#include "core/json_min.h"
#include <cassert>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <thread>

namespace {
using namespace std::chrono_literals;
using kitchen::ObsStream;
using kitchen::ObsMode;

#ifdef _WIN32
using Handle = SOCKET;
using PollFd = WSAPOLLFD;
using AddressSize = int;
constexpr Handle invalid = INVALID_SOCKET;
#else
using Handle = int;
using PollFd = pollfd;
using AddressSize = socklen_t;
constexpr Handle invalid = -1;
#endif

struct Socket {
    const Handle fd;
    explicit Socket(int type = SOCK_STREAM) : fd(socket(AF_INET, type, 0)) { assert(fd != invalid); }
    Socket(const Socket&) = delete;
    Socket& operator=(const Socket&) = delete;
    ~Socket() {
#ifdef _WIN32
        closesocket(fd);
#else
        close(fd);
#endif
    }
    bool connect(std::uint16_t port, std::uint32_t host = INADDR_LOOPBACK) const {
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(host);
        address.sin_port = htons(port);
        return ::connect(fd, reinterpret_cast<sockaddr*>(&address), sizeof address) == 0;
    }
    bool readable(int timeout = 2000) const {
        PollFd watcher{fd, POLLRDNORM, 0};
#ifdef _WIN32
        return WSAPoll(&watcher, 1, timeout) > 0;
#else
        return poll(&watcher, 1, timeout) > 0;
#endif
    }
    void write(std::string_view bytes) const {
        while (!bytes.empty()) {
            const auto n = send(fd, bytes.data(), int(bytes.size()), 0);
            assert(n > 0);
            bytes.remove_prefix(n);
        }
    }
    std::string receive(std::size_t size) const {
        std::string bytes(size, '\0');
        std::size_t offset = 0;
        while (offset < size) {
            assert(readable());
            const auto n = recv(fd, bytes.data() + offset, int(size - offset), 0);
            assert(n > 0);
            offset += n;
        }
        return bytes;
    }
    std::string headers() const {
        std::string result;
        while (result.size() < 4096) {
            result += receive(1);
            if (result.size() >= 4 && result.substr(result.size() - 4) == "\r\n\r\n") return result;
        }
        assert(false);
        return result;
    }
    std::string ws(std::uint8_t opcode = 0x82) const {
        const auto type = receive(2);
        assert(std::uint8_t(type[0]) == opcode);
        std::uint64_t length = std::uint8_t(type[1]);
        assert(length <= 127);
        if (length >= 126) {
            const auto extended = receive(length == 126 ? 2 : 8);
            length = 0;
            for (std::uint8_t byte : extended) length = (length << 8) | byte;
        }
        assert(length <= 2 * 1024 * 1024);
        return receive(length);
    }
};

void setPort(const char* value) {
#ifdef _WIN32
    assert(_putenv_s("CATSWOK_OBS_PORT", value) == 0);
#else
    assert((*value ? setenv("CATSWOK_OBS_PORT", value, 1) : unsetenv("CATSWOK_OBS_PORT")) == 0);
#endif
}

std::string host(std::uint16_t port) { return "127.0.0.1:" + std::to_string(port); }

std::string upgrade(const Socket& socket, std::uint16_t port, std::string origin = {}) {
    assert(socket.connect(port));
    socket.write("GET /ws HTTP/1.1\r\nHost: " + host(port) + "\r\n"
                 "Connection: keep-alive, Upgrade\r\nUpgrade: WebSocket\r\n"
                 "Sec-WebSocket-Version: 13\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n" +
                 (origin.empty() ? "" : "Origin: " + origin + "\r\n") + "\r\n");
    return socket.headers();
}

void assert101(const Socket& client, std::uint16_t port) {
    const auto result = upgrade(client, port, "http://" + host(port));
    assert(result.find("101 Switching Protocols") != result.npos);
    assert(result.find("Sec-WebSocket-Accept: s3pPLMBiTxaQ9kYGzzhZRbK+xOo=\r\n") != result.npos);
}

void checkPortSelection() {
    setPort("");
    ObsStream holder, fallback, probe;
    holder.start(47291); // An existing listener is also sufficient to exercise the conflict path.
    assert(fallback.start() && fallback.port() != 47291);
    for (std::uint16_t candidate = 47292; candidate < std::min<int>(fallback.port(), 47311); ++candidate)
        assert(!probe.start(candidate));
    assert(fallback.url() == "http://" + host(fallback.port()) + "/obs");
    fallback.stop();
    for (int i = 0; i < 3; ++i) {
        assert(probe.start(0));
        const auto port = probe.port();
        assert(port != 0 && !probe.hasClients());
        setPort(std::to_string(port).c_str());
        assert(!fallback.start());
        probe.stop();
        assert(probe.port() == 0 && probe.url().empty());
        assert(fallback.start() && fallback.port() == port);
        fallback.stop();
        fallback.stop();
    }
    setPort("");
}

void checkHttp(std::uint16_t port) {
    Socket peer;
    assert(peer.connect(port));
    peer.write("GET /obs HTTP/1.1\r\nHost: " + host(port) + "\r\n\r\n");
    const auto headers = peer.headers();
    const auto length = headers.find("Content-Length: ");
    assert(headers.find("200 OK") != headers.npos && length != headers.npos);
    const auto html = peer.receive(std::stoul(headers.substr(length + 16)));
    for (auto item : {"background:transparent", "<canvas", "putImageData", "'/ws'", "setTimeout(connect",
                      "serviceWorker.register('/obs?worker')"})
        assert(html.find(item) != html.npos);
    {
        Socket worker;
        assert(worker.connect(port));
        worker.write("GET /obs?worker HTTP/1.1\r\nHost: " + host(port) + "\r\n\r\n");
        const auto reply = worker.headers();
        assert(reply.find("Content-Type: application/javascript") != reply.npos);
        const auto size = reply.find("Content-Length: ");
        assert(size != reply.npos);
        const auto script = worker.receive(std::stoul(reply.substr(size + 16)));
        assert(script.find("cache.add('/obs')") != script.npos);
    }
    {
        Socket missing;
        assert(missing.connect(port));
        missing.write("GET /unknown HTTP/1.1\r\nHost: " + host(port) + "\r\n\r\n");
        assert(missing.headers().find("404 Not Found") != headers.npos);
    }
    Socket outsideOrigin;
    assert(upgrade(outsideOrigin, port, "https://example.org").find("403 Forbidden") != headers.npos);

    Socket route(SOCK_DGRAM);
    // Connect selects an interface without transmitting datagrams.
    if (route.connect(9, 0xc0000201)) {
        sockaddr_in local{};
        AddressSize size = sizeof local;
        assert(getsockname(route.fd, reinterpret_cast<sockaddr*>(&local), &size) == 0);
        const auto address = ntohl(local.sin_addr.s_addr);
        if (address && (address >> 24) != 127) assert(!Socket{}.connect(port, address));
    }
}

void checkStream() {
    ObsStream stream;
    assert(stream.start(0));
    const auto port = stream.port();
    checkHttp(port);
    Socket browser;
    assert101(browser, port);
    const auto waitUntil = std::chrono::steady_clock::now() + 2s;
    while (!stream.hasClients() && std::chrono::steady_clock::now() < waitUntil) std::this_thread::sleep_for(2ms);
    assert(stream.hasClients());

    constexpr std::uint8_t bgra[] = {0,0,255,255, 16,32,96,128, 17,17,17,0, 3,3,3,3,
                                     255,0,0,255, 4,12,0,17, 1,1,1,1, 3,3,3,3};
    constexpr std::uint8_t expected[] = {3,0,0,0, 2,0,0,0,
                                         255,0,0,255, 191,64,32,128, 0,0,0,0,
                                         0,0,255,255, 0,180,60,17, 255,255,255,1};
    const std::string bytes(reinterpret_cast<const char*>(expected), sizeof expected);
    stream.publishPremultipliedBGRA(bgra, 3, 2, 16);
    assert(browser.ws() == bytes);
    stream.publishPremultipliedBGRA(bgra, 3, 2, 16);
    assert(!browser.readable(80));

    Socket second;
    assert101(second, port);
    assert(second.ws() == bytes);
    // A masked PING must be answered without an application-level response.
    browser.write(std::string("\x89\x81\xff\x01\x02\x03\x8f", 7));
    assert(browser.ws(0x8a) == "p");

    Socket third, fourth, overflow;
    assert101(third, port);
    assert101(fourth, port);
    assert(upgrade(overflow, port).find("503 Service Unavailable") != std::string::npos);

    // Exercise every byte/alpha pair, including invalid premultiplied values and the 64-bit frame header.
    std::vector<std::uint8_t> pixels(256 * 256 * 4);
    for (int a = 0; a <= 255; ++a)
        for (int c = 0; c <= 255; ++c) {
            auto* pixel = pixels.data() + (a * 256 + c) * 4;
            pixel[0] = c;
            pixel[1] = 0;
            pixel[2] = c;
            pixel[3] = a;
        }
    stream.publishPremultipliedBGRA(pixels.data(), 256, 256, 1024);
    const auto converted = browser.ws();
    assert(converted.size() == pixels.size() + 8);
    assert(converted.substr(0, 8) == std::string("\0\1\0\0\0\1\0\0", 8));
    for (int a = 0; a <= 255; ++a)
        for (int c = 0; c <= 255; ++c) {
            const auto* pixel = converted.data() + 8 + (a * 256 + c) * 4;
            const auto value = a ? (std::min(a,c) * 255 + a / 2) / a : 0;
            assert(std::uint8_t(pixel[0]) == value && pixel[1] == 0 &&
                   std::uint8_t(pixel[2]) == value && std::uint8_t(pixel[3]) == a);
        }
    stream.stop();
    assert(!stream.hasClients() && !Socket{}.connect(port));
    assert(stream.start(port));
    assert(stream.port() == port);
}

void checkSave(const std::filesystem::path& directory) {
    const auto path = directory / "profile" / "save.json";
    std::filesystem::create_directories(path.parent_path());
    Game game(path);
    assert(game.obsMode == ObsMode::off);
    assert(game.save());

    json_min::Value data;
    {
        std::ifstream input(path);
        data = json_min::parse(std::string{std::istreambuf_iterator<char>(input), {}}, true);
    }
    assert(data.at("format").integer() == 5 && data.at("obsMode").integer() == 0);
    auto& fields = std::get<json_min::Value::Object>(data.data);
    fields.erase("obsMode");
    std::ofstream(path) << data.dump();
    assert(Game(path).obsMode == ObsMode::off);
    data["obsMode"] = 55;
    std::ofstream(path) << data.dump();
    assert(Game(path).obsMode == ObsMode::off);

    setPort("0");
    kitchen::Session session(path);
    assert(session.setObsMode(ObsMode::only, false));
    assert(session.game.obsMode == ObsMode::both && session.obs.port());
    assert(Game(path).obsMode == ObsMode::both);
    assert(session.setObsMode(ObsMode::only, true));
    assert(Game(path).obsMode == ObsMode::only);
    assert(session.restart(1));
    assert(Game(path).obsMode == ObsMode::off && !session.obs.port());
    ObsStream holder;
    assert(holder.start(0));
    setPort(std::to_string(holder.port()).c_str());
    assert(!session.setObsMode(ObsMode::only, true) && session.game.obsMode == ObsMode::off);
    setPort("");
}
} // namespace

int main(int argc, char** argv) {
    assert(argc == 2);
#ifdef _WIN32
    WSADATA data;
    assert(WSAStartup(MAKEWORD(2,2), &data) == 0);
#endif
    checkPortSelection();
    checkStream();
    checkSave(argv[1]);
#ifdef _WIN32
    WSACleanup();
#endif
    std::cout << "OBS loopback, WebSocket, alpha conversion and format-5 settings passed\n";
}
