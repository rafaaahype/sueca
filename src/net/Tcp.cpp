#include "Tcp.h"

#include <algorithm>
#include <iomanip>
#include <memory>
#include <sstream>
#include <utility>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace sueca {
namespace {

#ifdef _WIN32
using Socket = SOCKET;
using Length = int;
constexpr Socket Bad = INVALID_SOCKET;
constexpr int SendFlags = 0;
bool wouldWait() {
    const int error = WSAGetLastError();
    return error == WSAEWOULDBLOCK || error == WSAEINPROGRESS || error == WSAEINTR;
}
bool nonblocking(Socket socket) {
    u_long mode = 1;
    return ioctlsocket(socket, FIONBIO, &mode) == 0;
}
void closeSocket(Socket socket) { closesocket(socket); }
int pollConnect(Socket socket) {
    WSAPOLLFD fd{socket, POLLWRNORM, 0};
    return WSAPoll(&fd, 1, 0);
}
#else
using Socket = int;
using Length = socklen_t;
constexpr Socket Bad = -1;
#ifdef MSG_NOSIGNAL
constexpr int SendFlags = MSG_NOSIGNAL;
#else
constexpr int SendFlags = 0;
#endif
bool wouldWait() {
    return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINPROGRESS || errno == EINTR;
}
bool nonblocking(Socket socket) {
#ifdef SO_NOSIGPIPE
    const int enabled = 1;
    setsockopt(socket, SOL_SOCKET, SO_NOSIGPIPE, &enabled, sizeof(enabled));
#endif
    const int flags = fcntl(socket, F_GETFL);
    return flags >= 0 && fcntl(socket, F_SETFL, flags | O_NONBLOCK) == 0;
}
void closeSocket(Socket socket) { ::close(socket); }
int pollConnect(Socket socket) {
    pollfd fd{socket, POLLOUT, 0};
    return poll(&fd, 1, 0);
}
#endif

constexpr std::size_t BufferLimit = 16384;

}

bool initializeNetwork() {
#ifdef _WIN32
    WSADATA data{};
    return WSAStartup(MAKEWORD(2, 2), &data) == 0;
#else
    return true;
#endif
}

void shutdownNetwork() {
#ifdef _WIN32
    WSACleanup();
#endif
}

std::vector<std::string> localIpv4Addresses() {
    std::vector<std::string> addresses;
    const auto add = [&](const sockaddr_in& address) {
        const auto ip = ntohl(address.sin_addr.s_addr);
        if (ip == 0 || (ip >> 24) == 127) return;
        char buffer[INET_ADDRSTRLEN]{};
        if (inet_ntop(AF_INET, &address.sin_addr, buffer, sizeof(buffer)))
            addresses.emplace_back(buffer);
    };
#ifdef _WIN32
    constexpr ULONG flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER;
    ULONG size = 15000;
    std::unique_ptr<unsigned char[]> buffer;
    ULONG result;
    do {
        buffer = std::make_unique<unsigned char[]>(size);
        result = GetAdaptersAddresses(AF_INET, flags, nullptr,
            reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.get()), &size);
    } while (result == ERROR_BUFFER_OVERFLOW);
    if (result == NO_ERROR) {
        for (auto* adapter = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.get());
             adapter; adapter = adapter->Next) {
            if (adapter->OperStatus != IfOperStatusUp) continue;
            for (auto* entry = adapter->FirstUnicastAddress; entry; entry = entry->Next) {
                const auto* address = entry->Address.lpSockaddr;
                if (address && address->sa_family == AF_INET)
                    add(*reinterpret_cast<const sockaddr_in*>(address));
            }
        }
    }
#else
    ifaddrs* interfaces = nullptr;
    if (getifaddrs(&interfaces) == 0) {
        const std::unique_ptr<ifaddrs, decltype(&freeifaddrs)> list(interfaces, freeifaddrs);
        for (const auto* entry = list.get(); entry; entry = entry->ifa_next) {
            if (entry->ifa_addr && entry->ifa_addr->sa_family == AF_INET &&
                (entry->ifa_flags & IFF_UP))
                add(*reinterpret_cast<const sockaddr_in*>(entry->ifa_addr));
        }
    }
#endif
    std::sort(addresses.begin(), addresses.end());
    addresses.erase(std::unique(addresses.begin(), addresses.end()), addresses.end());
    return addresses;
}

Discovery::~Discovery() { close(); }

void Discovery::close() {
    if (handle != Invalid) closeSocket(static_cast<Socket>(handle));
    handle = Invalid;
    entries.clear();
    ownAddresses.clear();
}

bool Discovery::start(bool host) {
    close();
    hosting = host;
    untilQuery = 0;
    if (!host) ownAddresses = localIpv4Addresses();
    const Socket socket = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (socket == Bad) return false;
    handle = static_cast<std::uintptr_t>(socket);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(host ? Port : 0);
    const int enabled = 1;
    if (!nonblocking(socket) ||
        (!host && setsockopt(socket, SOL_SOCKET, SO_BROADCAST,
                            reinterpret_cast<const char*>(&enabled), sizeof(enabled)) != 0) ||
        ::bind(socket, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0) {
        close();
    }
    return handle != Invalid;
}

void Discovery::update(float elapsed, const LanTable* table) {
    if (handle == Invalid) return;
    static const std::string Tag = "SUECA" + std::to_string(SuecaProtocol);
    static const std::string Query = Tag + "?";
    static const std::string Reply = Tag + "!";
    const auto socket = static_cast<Socket>(handle);
    const auto sendPacket = [&](const std::string& payload, const sockaddr_in& address) {
        sendto(socket, payload.data(), static_cast<int>(payload.size()), SendFlags,
               reinterpret_cast<const sockaddr*>(&address), sizeof(address));
    };
    if (!hosting) {
        for (auto& entry : entries) entry.age += elapsed;
        entries.erase(std::remove_if(entries.begin(), entries.end(),
            [](const LanTable& entry) { return entry.age >= 6; }), entries.end());
        untilQuery -= elapsed;
        if (untilQuery <= 0) {
            untilQuery = 1.5f;
            sockaddr_in address{};
            address.sin_family = AF_INET;
            address.sin_port = htons(Port);
            address.sin_addr.s_addr = htonl(INADDR_BROADCAST);
            sendPacket(Query, address);
            address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            sendPacket(Query, address);
        }
    }
    for (int batch = 0; batch < 32; ++batch) {
        sockaddr_in address{};
        Length length = sizeof(address);
        char bytes[256];
        const auto count = recvfrom(socket, bytes, sizeof(bytes), 0,
                                    reinterpret_cast<sockaddr*>(&address), &length);
        if (count <= 0) break;
        const std::string payload(bytes, static_cast<std::size_t>(count));
        if (hosting) {
            if (table && payload == Query) {
                std::ostringstream reply;
                reply << Reply << ' ' << table->seats << ' ' << table->vacancies << ' '
                      << table->playing << ' ' << std::quoted(table->host);
                sendPacket(reply.str(), address);
            }
            continue;
        }
        if (ntohs(address.sin_port) != Port) continue;
        std::istringstream input(payload);
        std::string tag;
        LanTable entry;
        if (!(input >> tag >> entry.seats >> entry.vacancies >> entry.playing >> std::quoted(entry.host)) ||
            tag != Reply || !(input >> std::ws).eof() || (entry.seats != 4 && entry.seats != 6) ||
            entry.vacancies < 0 || entry.vacancies >= entry.seats ||
            entry.host.empty() || entry.host.size() > 48 ||
            std::any_of(entry.host.begin(), entry.host.end(), [](unsigned char c) { return c < 32 || c == 127; }))
            continue;
        char ip[INET_ADDRSTRLEN]{};
        if (!inet_ntop(AF_INET, &address.sin_addr, ip, sizeof(ip))) continue;
        // Prefer the loopback entry for a host on this machine.
        if (std::find(ownAddresses.begin(), ownAddresses.end(), ip) != ownAddresses.end()) continue;
        entry.ip = ip;
        const auto existing = std::find_if(entries.begin(), entries.end(),
            [&](const LanTable& known) { return known.ip == entry.ip; });
        if (existing != entries.end()) *existing = std::move(entry);
        else if (entries.size() < 128) entries.push_back(std::move(entry));
    }
}

Tcp::~Tcp() { close(); }
Tcp::Tcp(Tcp&& other) noexcept { *this = std::move(other); }
Tcp& Tcp::operator=(Tcp&& other) noexcept {
    if (this != &other) {
        close();
        handle = std::exchange(other.handle, Invalid);
        pending = std::exchange(other.pending, false);
        incoming = std::move(other.incoming);
        outgoing = std::move(other.outgoing);
    }
    return *this;
}

void Tcp::close() {
    if (open()) closeSocket(static_cast<Socket>(handle));
    handle = Invalid;
    pending = false;
    incoming.clear();
    outgoing.clear();
}

bool Tcp::listen(unsigned short port) {
    close();
    const Socket socket = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (socket == Bad) return false;
    handle = static_cast<std::uintptr_t>(socket);
    const int enabled = 1;
#ifdef _WIN32
    constexpr int option = SO_EXCLUSIVEADDRUSE;
#else
    constexpr int option = SO_REUSEADDR;
#endif
    setsockopt(socket, SOL_SOCKET, option, reinterpret_cast<const char*>(&enabled), sizeof(enabled));
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    if (!nonblocking(socket) ||
        ::bind(socket, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0 ||
        ::listen(socket, SOMAXCONN) != 0) {
        close();
    }
    return open();
}

bool Tcp::connect(const std::string& ip, unsigned short port) {
    close();
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    if (inet_pton(AF_INET, ip.c_str(), &address.sin_addr) != 1) return false;
    const Socket socket = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (socket == Bad) return false;
    handle = static_cast<std::uintptr_t>(socket);
    if (!nonblocking(socket)) {
        close();
        return false;
    }
    if (::connect(socket, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
        if (wouldWait()) pending = true;
        else close();
    }
    return open();
}

Tcp Tcp::accept() const {
    if (!open()) return {};
    const Socket socket = ::accept(static_cast<Socket>(handle), nullptr, nullptr);
    if (socket == Bad) return {};
    if (!nonblocking(socket)) {
        closeSocket(socket);
        return {};
    }
    return Tcp(static_cast<std::uintptr_t>(socket));
}

bool Tcp::queue(std::string line) {
    if (!open()) return false;
    if (outgoing.size() + line.size() + 1 > BufferLimit) {
        close();
        return false;
    }
    outgoing += line;
    outgoing += '\n';
    return true;
}

std::vector<std::string> Tcp::pump() {
    std::vector<std::string> lines;
    if (!open()) return lines;
    const auto socket = static_cast<Socket>(handle);
    if (pending) {
        const int ready = pollConnect(socket);
        if (ready == 0 || (ready < 0 && wouldWait())) return lines;
        int error = 0;
        Length size = sizeof(error);
        if (ready < 0 ||
            getsockopt(socket, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&error), &size) != 0 ||
            error != 0) {
            close();
            return lines;
        }
        pending = false;
    }
    if (!outgoing.empty()) {
        const auto written = send(socket, outgoing.data(), static_cast<int>(outgoing.size()), SendFlags);
        if (written > 0) outgoing.erase(0, static_cast<std::size_t>(written));
        else if (written == 0 || !wouldWait()) {
            close();
            return lines;
        }
    }
    char bytes[2048];
    for (int batch = 0; batch < 4; ++batch) {
        const auto count = recv(socket, bytes, sizeof(bytes), 0);
        if (count <= 0) {
            if (count == 0 || !wouldWait()) close();
            break;
        }
        incoming.append(bytes, static_cast<std::size_t>(count));
        if (incoming.size() > BufferLimit) {
            close();
            break;
        }
        std::size_t newline;
        while ((newline = incoming.find('\n')) != std::string::npos) {
            lines.push_back(incoming.substr(0, newline));
            incoming.erase(0, newline + 1);
        }
    }
    return lines;
}

}
