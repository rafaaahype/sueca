#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace sueca {

constexpr unsigned short Port = 45321;
bool initializeNetwork();
void shutdownNetwork();
std::vector<std::string> localIpv4Addresses();

class Tcp {
public:
    Tcp() = default;
    ~Tcp();
    Tcp(const Tcp&) = delete;
    Tcp& operator=(const Tcp&) = delete;
    Tcp(Tcp&& other) noexcept;
    Tcp& operator=(Tcp&& other) noexcept;

    bool listen(unsigned short port);
    bool connect(const std::string& ip, unsigned short port);
    Tcp accept() const;
    void close();
    bool open() const { return handle != Invalid; }
    bool connecting() const { return pending; }
    bool queue(std::string line);
    std::vector<std::string> pump();

private:
    static constexpr std::uintptr_t Invalid = ~std::uintptr_t{0};
    explicit Tcp(std::uintptr_t descriptor) : handle(descriptor) {}
    std::uintptr_t handle = Invalid;
    bool pending = false;
    std::string incoming;
    std::string outgoing;
};

}
