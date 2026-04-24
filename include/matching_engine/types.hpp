#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace matching_engine {

using OrderId = std::uint64_t;

enum class Side {
    Buy,
    Sell
};

struct NewOrderRequest {
    std::string symbol;
    std::string trader;
    Side side{};
    std::int64_t price{};
    std::int64_t quantity{};
};

struct Trade {
    std::string symbol;
    OrderId buy_order_id{};
    OrderId sell_order_id{};
    std::string buyer;
    std::string seller;
    std::int64_t price{};
    std::int64_t quantity{};
    std::uint64_t sequence{};
};

struct PriceLevel {
    std::int64_t price{};
    std::int64_t quantity{};
};

struct DepthSnapshot {
    std::vector<PriceLevel> bids;
    std::vector<PriceLevel> asks;
};

struct TraderPnL {
    std::int64_t net_position{};
    double cash{};
};

} // namespace matching_engine
