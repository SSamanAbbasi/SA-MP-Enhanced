#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <span>
#include <stop_token>
#include <string>

namespace sampe {

struct QueryEndpoint {
    std::array<std::uint8_t, 4> address;
    std::uint16_t port;
};

struct ServerInfo {
    bool password_required;
    std::uint16_t players;
    std::uint16_t max_players;
    // Length-prefixed bytes from the server. Decode for display at the UI boundary.
    std::string hostname;
    std::string gamemode;
    std::string language;
};

enum class QueryStatus { success, invalid_request, timeout, cancelled, malformed_reply, socket_error };

struct QueryResult {
    QueryStatus status;
    std::optional<ServerInfo> info{};
    int socket_error{};
};

std::optional<ServerInfo> parse_info_reply(QueryEndpoint endpoint,
    std::span<const std::uint8_t> packet);

// Thread-safe blocking operation for a caller-owned worker. Timeout range is 1 ms to 30 s.
QueryResult query_server_info(QueryEndpoint endpoint, std::chrono::milliseconds timeout,
    std::stop_token stop = {});

} // namespace sampe
