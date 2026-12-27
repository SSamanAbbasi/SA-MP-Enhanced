#include "sampe/server_query.hpp"

#include <winsock2.h>

#include <algorithm>
#include <iostream>
#include <thread>
#include <vector>

namespace {

using namespace std::chrono_literals;
using sampe::QueryEndpoint;
using sampe::QueryStatus;
using Bytes = std::vector<std::uint8_t>;

bool check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << message << '\n';
    }
    return condition;
}

Bytes header(std::uint16_t port) {
    return {0x53, 0x41, 0x4d, 0x50, 127, 0, 0, 1, static_cast<std::uint8_t>(port % 256),
        static_cast<std::uint8_t>(port / 256), 0x69};
}

Bytes info_reply(std::uint16_t port) {
    auto packet = header(port);
    packet.insert(packet.end(), {
        1, 2, 1, 0, 2,
        4, 0, 0, 0, 'T', 'e', 's', 't',
        3, 0, 0, 0, 'R', 'P', 'G',
        2, 0, 0, 0, 'f', 'a'});
    return packet;
}

bool parser_tests() {
    const QueryEndpoint endpoint{{127, 0, 0, 1}, 17777};
    const auto valid = info_reply(endpoint.port);
    const auto info = sampe::parse_info_reply(endpoint, valid);
    if (!check(info && info->password_required && info->players == 258 && info->max_players == 512 &&
            info->hostname == "Test" && info->gamemode == "RPG" && info->language == "fa",
            "The valid information packet did not decode correctly.")) {
        return false;
    }
    for (std::size_t length = 0; length < valid.size(); ++length) {
        if (!check(!sampe::parse_info_reply(endpoint, std::span(valid).first(length)),
                "A truncated information packet was accepted.")) {
            return false;
        }
    }

    auto packet = valid;
    packet[19] = 0xff;
    if (!check(!sampe::parse_info_reply(endpoint, packet), "A hostile string length was accepted.")) {
        return false;
    }
    packet = valid;
    packet[11] = 2;
    if (!check(!sampe::parse_info_reply(endpoint, packet), "An invalid password flag was accepted.")) {
        return false;
    }
    packet = valid;
    packet.push_back(0);
    if (!check(!sampe::parse_info_reply(endpoint, packet), "An unsupported trailing byte was accepted.")) {
        return false;
    }
    auto other = endpoint;
    ++other.port;
    if (!check(!sampe::parse_info_reply(other, valid), "A mismatched response header was accepted.")) {
        return false;
    }
    packet = header(endpoint.port);
    packet.resize(28);
    const auto empty_text = sampe::parse_info_reply(endpoint, packet);
    return check(empty_text && !empty_text->password_required && empty_text->language.empty(),
        "Valid empty text fields were rejected.");
}

struct LoopbackSocket {
    SOCKET socket_handle = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    QueryEndpoint endpoint{{127, 0, 0, 1}, 0};

    LoopbackSocket() {
        if (socket_handle == INVALID_SOCKET) {
            return;
        }
        sockaddr_in bound{};
        bound.sin_family = AF_INET;
        bound.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        const DWORD timeout = 1500;
        int size = sizeof(bound);
        if (setsockopt(socket_handle, SOL_SOCKET, SO_RCVTIMEO,
                reinterpret_cast<const char*>(&timeout), sizeof(timeout)) != SOCKET_ERROR &&
            bind(socket_handle, reinterpret_cast<const sockaddr*>(&bound), sizeof(bound)) != SOCKET_ERROR &&
            getsockname(socket_handle, reinterpret_cast<sockaddr*>(&bound), &size) != SOCKET_ERROR) {
            endpoint.port = ntohs(bound.sin_port);
        }
    }

    ~LoopbackSocket() {
        if (socket_handle != INVALID_SOCKET) {
            closesocket(socket_handle);
        }
    }

    bool receive_query(sockaddr_in& sender) const {
        std::array<std::uint8_t, 64> packet{};
        int size = sizeof(sender);
        const int length = recvfrom(socket_handle, reinterpret_cast<char*>(packet.data()),
            static_cast<int>(packet.size()), 0, reinterpret_cast<sockaddr*>(&sender), &size);
        return length == 11 && std::ranges::equal(std::span(packet).first(11), header(endpoint.port));
    }

    bool send_reply(const Bytes& data, const sockaddr_in& destination) const {
        const int size = static_cast<int>(data.size());
        return sendto(socket_handle, reinterpret_cast<const char*>(data.data()), size, 0,
            reinterpret_cast<const sockaddr*>(&destination), sizeof(destination)) == size;
    }

    bool has_no_pending_query() const {
        fd_set readable{};
        FD_SET(socket_handle, &readable);
        const timeval immediate{};
        return select(0, &readable, nullptr, nullptr, &immediate) == 0;
    }
};

bool exchange(QueryStatus expected, bool oversized = false, bool wrong_source = false) {
    const LoopbackSocket receiver;
    if (!check(receiver.endpoint.port != 0, "Could not bind synthetic query server.")) {
        return false;
    }
    auto reply = info_reply(receiver.endpoint.port);
    if (oversized) {
        reply.resize(4097);
    } else if (expected == QueryStatus::malformed_reply) {
        reply.pop_back();
    }
    sampe::QueryResult result{QueryStatus::invalid_request};
    std::jthread worker([&](std::stop_token stop) {
        result = sampe::query_server_info(receiver.endpoint, wrong_source ? 400ms : 2s, stop);
    });
    sockaddr_in client{};
    if (!check(receiver.receive_query(client), "The request bytes did not match the wire protocol.")) {
        return false;
    }
    const LoopbackSocket unrelated;
    const auto& sender = wrong_source ? unrelated : receiver;
    if (!check(sender.send_reply(reply, client), "The synthetic response could not be sent.")) {
        return false;
    }
    worker.join();
    return check(result.status == expected &&
        (expected == QueryStatus::success ? result.info && result.info->hostname == "Test" : !result.info),
        "The query returned the wrong status or payload.");
}

bool timeouts_and_cancel() {
    const LoopbackSocket receiver;
    const auto start = std::chrono::steady_clock::now();
    const auto expired = sampe::query_server_info(receiver.endpoint, 100ms);
    if (!check(expired.status == QueryStatus::timeout && !expired.info &&
            std::chrono::steady_clock::now() - start >= 100ms,
            "A silent server should time out at the deadline.")) {
        return false;
    }
    sockaddr_in client{};
    if (!check(receiver.receive_query(client) && receiver.has_no_pending_query(),
            "The timed-out request should have been sent once.")) {
        return false;
    }
    std::stop_source already_stopped;
    already_stopped.request_stop();
    if (!check(sampe::query_server_info(receiver.endpoint, 2s, already_stopped.get_token()).status ==
            QueryStatus::cancelled && receiver.has_no_pending_query(),
            "A pre-cancelled query should return without sending a datagram.")) {
        return false;
    }

    sampe::QueryResult cancelled{QueryStatus::invalid_request};
    std::jthread worker([&](std::stop_token stop) {
        cancelled = sampe::query_server_info(receiver.endpoint, 5s, stop);
    });
    if (!check(receiver.receive_query(client), "The cancellable request did not reach the server.")) {
        return false;
    }
    const auto cancel_started = std::chrono::steady_clock::now();
    worker.request_stop();
    worker.join();
    return check(cancelled.status == QueryStatus::cancelled && !cancelled.info &&
        std::chrono::steady_clock::now() - cancel_started < 2s,
        "An in-flight cancellation should wake the socket wait.");
}

bool transport_tests() {
    WSADATA data{};
    if (!check(WSAStartup(MAKEWORD(2, 2), &data) == 0, "Could not initialize Winsock.")) {
        return false;
    }
    const bool success =
        check(sampe::query_server_info({{127, 0, 0, 1}, 0}, 100ms).status == QueryStatus::invalid_request &&
            sampe::query_server_info({{127, 0, 0, 1}, 17777}, 0ms).status == QueryStatus::invalid_request,
            "Invalid endpoint and timeout should be rejected.") &&
        exchange(QueryStatus::success) && exchange(QueryStatus::malformed_reply) &&
        exchange(QueryStatus::malformed_reply, true) && exchange(QueryStatus::timeout, false, true) &&
        timeouts_and_cancel();
    WSACleanup();
    return success;
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        return 2;
    }
    const std::string_view mode = argv[1];
    if (mode == "parser") {
        return parser_tests() ? 0 : 1;
    }
    if (mode == "loopback") {
        return transport_tests() ? 0 : 1;
    }
    return 2;
}
