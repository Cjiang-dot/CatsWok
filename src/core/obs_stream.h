#pragma once
#include <cstdint>
#include <memory>
#include <optional>
#include <string>

namespace kitchen {

// Start, stop and publish are called by the desktop thread. Socket I/O runs on
// the worker, which retains at most one in-flight frame per connected browser.
class ObsStream {
public:
    ObsStream();
    ~ObsStream();
    ObsStream(const ObsStream&) = delete;
    ObsStream& operator=(const ObsStream&) = delete;

    bool start(std::optional<std::uint16_t> requestedPort = std::nullopt);
    void stop();
    std::uint16_t port() const;
    std::string url() const;
    bool hasClients() const;
    void publishPremultipliedBGRA(const std::uint8_t* bgra, int width, int height, int stride);

private:
    struct Worker;
    std::unique_ptr<Worker> worker_;
};

}
