#include "sampe/server_query.hpp"

#include <winsock2.h>

#include <algorithm>
#include <cstring>
#include <utility>

namespace sampe {
namespace {

using Clock = std::chrono::steady_clock;
constexpr std::size_t max_reply_bytes = 4096;

std::array<std::uint8_t, 11> info_header(QueryEndpoint endpoint) {
    return {'S', 'A', 'M', 'P', endpoint.address[0], endpoint.address[1],
        endpoint.address[2], endpoint.address[3], static_cast<std::uint8_t>(endpoint.port & 0xff),
        static_cast<std::uint8_t>(endpoint.port >> 8), 'i'};
}

bool read_string(std::span<const std::uint8_t>& payload, std::string& value) {
    if (payload.size() < 4) {
        return false;
    }

    const auto length = static_cast<std::uint32_t>(payload[0]) |
        (static_cast<std::uint32_t>(payload[1]) << 8) |
        (static_cast<std::uint32_t>(payload[2]) << 16) |
        (static_cast<std::uint32_t>(payload[3]) << 24);
    payload = payload.subspan(4);
    if (length > payload.size()) {
        return false;
    }
    value.assign(reinterpret_cast<const char*>(payload.data()), length);
    payload = payload.subspan(length);
    return true;
}

struct Winsock {
    int error;
    Winsock() : error(startup()) {}
    ~Winsock() { if (!error) { WSACleanup(); } }

private:
    static int startup() {
        WSADATA data{};
        return WSAStartup(MAKEWORD(2, 2), &data);
    }
};

struct WsaEvent {
    WSAEVENT handle = WSACreateEvent();
    ~WsaEvent() { if (handle != WSA_INVALID_EVENT) { WSACloseEvent(handle); } }
};

struct UdpSocket {
    SOCKET handle = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    ~UdpSocket() { if (handle != INVALID_SOCKET) { closesocket(handle); } }
};

QueryResult socket_error(int code = WSAGetLastError()) {
    return {QueryStatus::socket_error, std::nullopt, code};
}

} // namespace

std::optional<ServerInfo> parse_info_reply(QueryEndpoint endpoint,
    std::span<const std::uint8_t> packet) {
    const auto header = info_header(endpoint);
    if (packet.size() < header.size() + 5 || packet.size() > max_reply_bytes ||
        !std::ranges::equal(header, packet.first(header.size()))) {
        return std::nullopt;
    }
    auto payload = packet.subspan(header.size());
    if (payload[0] > 1) {
        return std::nullopt;
    }
    ServerInfo info{payload[0] == 1,
        static_cast<std::uint16_t>(payload[1] | (payload[2] << 8)),
        static_cast<std::uint16_t>(payload[3] | (payload[4] << 8)), {}, {}, {}};
    payload = payload.subspan(5);
    if (!read_string(payload, info.hostname) || !read_string(payload, info.gamemode) ||
        !read_string(payload, info.language) || !payload.empty()) {
        return std::nullopt;
    }
    return info;
}

QueryResult query_server_info(QueryEndpoint endpoint, std::chrono::milliseconds timeout,
    std::stop_token stop) {
    if (endpoint.port == 0 || endpoint.address[0] == 0 || endpoint.address[0] >= 224 ||
        timeout < std::chrono::milliseconds(1) || timeout > std::chrono::seconds(30)) {
        return {QueryStatus::invalid_request};
    }
    if (stop.stop_requested()) {
        return {QueryStatus::cancelled};
    }
    const auto deadline = Clock::now() + timeout;
    const Winsock winsock;
    if (winsock.error) {
        return socket_error(winsock.error);
    }
    const WsaEvent cancelled;
    if (cancelled.handle == WSA_INVALID_EVENT) {
        return socket_error();
    }
    const WsaEvent readable;
    if (readable.handle == WSA_INVALID_EVENT) {
        return socket_error();
    }
    const UdpSocket sock;
    if (sock.handle == INVALID_SOCKET) {
        return socket_error();
    }

    sockaddr_in peer{};
    peer.sin_family = AF_INET;
    peer.sin_port = htons(endpoint.port);
    std::memcpy(&peer.sin_addr, endpoint.address.data(), endpoint.address.size());
    if (connect(sock.handle, reinterpret_cast<const sockaddr*>(&peer), sizeof(peer)) == SOCKET_ERROR ||
        WSAEventSelect(sock.handle, readable.handle, FD_READ) == SOCKET_ERROR) {
        return socket_error();
    }

    const std::stop_callback cancel_callback(stop, [event = cancelled.handle] { WSASetEvent(event); });
    if (stop.stop_requested()) {
        return {QueryStatus::cancelled};
    }
    if (Clock::now() >= deadline) {
        return {QueryStatus::timeout};
    }
    const auto header = info_header(endpoint);
    if (send(sock.handle, reinterpret_cast<const char*>(header.data()),
            static_cast<int>(header.size()), 0) == SOCKET_ERROR) {
        return socket_error();
    }

    const WSAEVENT events[]{cancelled.handle, readable.handle};
    for (;;) {
        if (stop.stop_requested()) {
            return {QueryStatus::cancelled};
        }
        const auto remaining = deadline - Clock::now();
        if (remaining <= Clock::duration::zero()) {
            return {QueryStatus::timeout};
        }
        const auto wait_ms = static_cast<DWORD>(std::chrono::ceil<std::chrono::milliseconds>(remaining).count());
        const auto wait = WSAWaitForMultipleEvents(2, events, FALSE, wait_ms, FALSE);
        if (wait == WSA_WAIT_FAILED) {
            return socket_error();
        }
        if (wait == WSA_WAIT_EVENT_0 + 1) {
            break;
        }
        // A Windows wait may return slightly early. Recheck the monotonic deadline.
    }
    if (stop.stop_requested()) {
        return {QueryStatus::cancelled};
    }
    if (Clock::now() >= deadline) {
        return {QueryStatus::timeout};
    }

    std::array<std::uint8_t, max_reply_bytes> packet{};
    const int bytes = recv(sock.handle, reinterpret_cast<char*>(packet.data()),
        static_cast<int>(packet.size()), 0);
    if (stop.stop_requested()) {
        return {QueryStatus::cancelled};
    }
    if (bytes == SOCKET_ERROR) {
        const auto error = WSAGetLastError();
        return error == WSAEMSGSIZE ? QueryResult{QueryStatus::malformed_reply} : socket_error(error);
    }
    auto info = parse_info_reply(endpoint, std::span(packet).first(static_cast<std::size_t>(bytes)));
    if (!info) {
        return {QueryStatus::malformed_reply};
    }
    return {QueryStatus::success, std::move(info)};
}

} // namespace sampe
