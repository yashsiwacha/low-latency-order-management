#pragma once

#include "matching_engine/types.hpp"

#include <list>
#include <map>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace matching_engine {

class OrderBook {
public:
    explicit OrderBook(std::string symbol);

    OrderId placeOrder(const NewOrderRequest& request, std::uint64_t sequence);
    bool cancelOrder(OrderId order_id);

    [[nodiscard]] std::vector<Trade> getTradeLog() const;
    [[nodiscard]] DepthSnapshot getDepthSnapshot(std::size_t levels) const;
    [[nodiscard]] TraderPnL getTraderPnL(const std::string& trader) const;
    [[nodiscard]] std::size_t restingOrderCount() const;

private:
    struct Order {
        OrderId id{};
        std::string trader;
        Side side{};
        std::int64_t price{};
        std::int64_t quantity{};
        std::uint64_t sequence{};
    };

    struct OrderLocator {
        Side side{};
        std::int64_t price{};
        std::list<Order>::iterator it;
    };

    using BidBook = std::map<std::int64_t, std::list<Order>, std::greater<>>;
    using AskBook = std::map<std::int64_t, std::list<Order>, std::less<>>;

    void addRestingOrder(Order&& order);
    void applyTradePnL(const Trade& trade);

    std::string symbol_;
    mutable std::shared_mutex mutex_;

    BidBook bids_;
    AskBook asks_;
    std::unordered_map<OrderId, OrderLocator> order_index_;

    std::vector<Trade> trade_log_;
    std::unordered_map<std::string, TraderPnL> pnl_by_trader_;
};

} // namespace matching_engine
