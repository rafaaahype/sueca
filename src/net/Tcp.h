#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace sueca {

constexpr unsigned short Port = 45321;
constexpr int SuecaProtocol = 4;
bool initializeNetwork();
void shutdownNetwork();
std::vector<std::string> localIpv4Addresses();

struct LanTable {
    std::string ip;
    std::string host;
    int seats = 0;
    int vacancies = 0;
    bool playing = false;
    float age = 0;
};

class Discovery {
public:
    Discovery() = default;
    ~Discovery();
    Discovery(const Discovery&) = delete;
    Discovery& operator=(const Discovery&) = delete;
    bool start(bool host);
    void close();
    void update(float elapsed, const LanTable* table = nullptr);
    const std::vector<LanTable>& tables() const { return entries; }

private:
    static constexpr std::uintptr_t Invalid = ~std::uintptr_t{0};
    std::uintptr_t handle = Invalid;
    bool hosting = false;
    float untilQuery = 0;
    std::vector<LanTable> entries;
    std::vector<std::string> ownAddresses;
};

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
