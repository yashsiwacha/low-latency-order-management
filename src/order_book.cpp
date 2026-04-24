#include "matching_engine/order_book.hpp"

#include <algorithm>
#include <mutex>
#include <utility>

namespace matching_engine {

OrderBook::OrderBook(std::string symbol) : symbol_(std::move(symbol)) {
    trade_log_.reserve(4096);
}

OrderId OrderBook::placeOrder(const NewOrderRequest& request, std::uint64_t sequence) {
    Order incoming{
        .id = sequence,
        .trader = request.trader,
        .side = request.side,
        .price = request.price,
        .quantity = request.quantity,
        .sequence = sequence,
    };

    std::unique_lock lock(mutex_);

    if (incoming.side == Side::Buy) {
        while (incoming.quantity > 0 && !asks_.empty()) {
            auto best_ask = asks_.begin();
            if (best_ask->first > incoming.price) {
                break;
            }

            auto& queue = best_ask->second;
            while (incoming.quantity > 0 && !queue.empty()) {
                auto resting_it = queue.begin();
                auto& resting = *resting_it;
                const std::int64_t fill_qty = std::min(incoming.quantity, resting.quantity);

                Trade trade{
                    .symbol = symbol_,
                    .buy_order_id = incoming.id,
                    .sell_order_id = resting.id,
                    .buyer = incoming.trader,
                    .seller = resting.trader,
                    .price = resting.price,
                    .quantity = fill_qty,
                    .sequence = sequence,
                };

                incoming.quantity -= fill_qty;
                resting.quantity -= fill_qty;

                trade_log_.push_back(trade);
                applyTradePnL(trade);

                if (resting.quantity == 0) {
                    order_index_.erase(resting.id);
                    queue.erase(resting_it);
                }
            }

            if (queue.empty()) {
                asks_.erase(best_ask);
            }
        }
    } else {
        while (incoming.quantity > 0 && !bids_.empty()) {
            auto best_bid = bids_.begin();
            if (best_bid->first < incoming.price) {
                break;
            }

            auto& queue = best_bid->second;
            while (incoming.quantity > 0 && !queue.empty()) {
                auto resting_it = queue.begin();
                auto& resting = *resting_it;
                const std::int64_t fill_qty = std::min(incoming.quantity, resting.quantity);

                Trade trade{
                    .symbol = symbol_,
                    .buy_order_id = resting.id,
                    .sell_order_id = incoming.id,
                    .buyer = resting.trader,
                    .seller = incoming.trader,
                    .price = resting.price,
                    .quantity = fill_qty,
                    .sequence = sequence,
                };

                incoming.quantity -= fill_qty;
                resting.quantity -= fill_qty;

                trade_log_.push_back(trade);
                applyTradePnL(trade);

                if (resting.quantity == 0) {
                    order_index_.erase(resting.id);
                    queue.erase(resting_it);
                }
            }

            if (queue.empty()) {
                bids_.erase(best_bid);
            }
        }
    }

    if (incoming.quantity > 0) {
        addRestingOrder(std::move(incoming));
    }

    return sequence;
}

bool OrderBook::cancelOrder(OrderId order_id) {
    std::unique_lock lock(mutex_);

    const auto index_it = order_index_.find(order_id);
    if (index_it == order_index_.end()) {
        return false;
    }

    const auto locator = index_it->second;

    if (locator.side == Side::Buy) {
        const auto book_it = bids_.find(locator.price);
        if (book_it == bids_.end()) {
            return false;
        }

        book_it->second.erase(locator.it);
        if (book_it->second.empty()) {
            bids_.erase(book_it);
        }
    } else {
        const auto book_it = asks_.find(locator.price);
        if (book_it == asks_.end()) {
            return false;
        }

        book_it->second.erase(locator.it);
        if (book_it->second.empty()) {
            asks_.erase(book_it);
        }
    }

    order_index_.erase(index_it);
    return true;
}

std::vector<Trade> OrderBook::getTradeLog() const {
    std::shared_lock lock(mutex_);
    return trade_log_;
}

DepthSnapshot OrderBook::getDepthSnapshot(std::size_t levels) const {
    std::shared_lock lock(mutex_);

    DepthSnapshot snapshot;
    snapshot.bids.reserve(levels);
    snapshot.asks.reserve(levels);

    std::size_t count = 0;
    for (const auto& [price, orders] : bids_) {
        if (count++ >= levels) {
            break;
        }

        std::int64_t total_qty = 0;
        for (const auto& order : orders) {
            total_qty += order.quantity;
        }
        snapshot.bids.push_back({price, total_qty});
    }

    count = 0;
    for (const auto& [price, orders] : asks_) {
        if (count++ >= levels) {
            break;
        }

        std::int64_t total_qty = 0;
        for (const auto& order : orders) {
            total_qty += order.quantity;
        }
        snapshot.asks.push_back({price, total_qty});
    }

    return snapshot;
}

TraderPnL OrderBook::getTraderPnL(const std::string& trader) const {
    std::shared_lock lock(mutex_);

    const auto it = pnl_by_trader_.find(trader);
    if (it == pnl_by_trader_.end()) {
        return {};
    }

    return it->second;
}

std::size_t OrderBook::restingOrderCount() const {
    std::shared_lock lock(mutex_);
    return order_index_.size();
}

void OrderBook::addRestingOrder(Order&& order) {
    if (order.side == Side::Buy) {
        auto& level = bids_[order.price];
        level.push_back(std::move(order));
        auto it = std::prev(level.end());
        order_index_[it->id] = OrderLocator{Side::Buy, it->price, it};
        return;
    }

    auto& level = asks_[order.price];
    level.push_back(std::move(order));
    auto it = std::prev(level.end());
    order_index_[it->id] = OrderLocator{Side::Sell, it->price, it};
}

void OrderBook::applyTradePnL(const Trade& trade) {
    auto& buyer = pnl_by_trader_[trade.buyer];
    buyer.net_position += trade.quantity;
    buyer.cash -= static_cast<double>(trade.price) * static_cast<double>(trade.quantity);

    auto& seller = pnl_by_trader_[trade.seller];
    seller.net_position -= trade.quantity;
    seller.cash += static_cast<double>(trade.price) * static_cast<double>(trade.quantity);
}

} // namespace matching_engine
