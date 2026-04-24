#pragma once

#include "matching_engine/order_book.hpp"

#include <atomic>
#include <memory>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace matching_engine {

class MatchingEngine {
public:
    MatchingEngine() = default;

    OrderId placeOrder(const NewOrderRequest& request);
    bool cancelOrder(const std::string& symbol, OrderId order_id);

    [[nodiscard]] std::vector<Trade> getTradeLog(const std::string& symbol) const;
    [[nodiscard]] DepthSnapshot getDepthSnapshot(const std::string& symbol, std::size_t levels) const;
    [[nodiscard]] TraderPnL getTraderPnL(const std::string& symbol, const std::string& trader) const;
    [[nodiscard]] std::size_t restingOrderCount(const std::string& symbol) const;

private:
    OrderBook* getOrCreateBook(const std::string& symbol);
    const OrderBook* getBook(const std::string& symbol) const;

    mutable std::shared_mutex books_mutex_;
    std::unordered_map<std::string, std::unique_ptr<OrderBook>> books_;

    std::atomic<std::uint64_t> sequence_{1};
};

} // namespace matching_engine
