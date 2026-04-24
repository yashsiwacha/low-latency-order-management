#include "matching_engine/matching_engine.hpp"

#include <mutex>
#include <utility>

namespace matching_engine {

OrderId MatchingEngine::placeOrder(const NewOrderRequest& request) {
    auto* book = getOrCreateBook(request.symbol);
    const auto sequence = sequence_.fetch_add(1, std::memory_order_relaxed);
    return book->placeOrder(request, sequence);
}

bool MatchingEngine::cancelOrder(const std::string& symbol, OrderId order_id) {
    const auto* const_book = getBook(symbol);
    if (const_book == nullptr) {
        return false;
    }

    auto* book = const_cast<OrderBook*>(const_book);
    return book->cancelOrder(order_id);
}

std::vector<Trade> MatchingEngine::getTradeLog(const std::string& symbol) const {
    const auto* book = getBook(symbol);
    if (book == nullptr) {
        return {};
    }

    return book->getTradeLog();
}

DepthSnapshot MatchingEngine::getDepthSnapshot(const std::string& symbol, std::size_t levels) const {
    const auto* book = getBook(symbol);
    if (book == nullptr) {
        return {};
    }

    return book->getDepthSnapshot(levels);
}

TraderPnL MatchingEngine::getTraderPnL(const std::string& symbol, const std::string& trader) const {
    const auto* book = getBook(symbol);
    if (book == nullptr) {
        return {};
    }

    return book->getTraderPnL(trader);
}

std::size_t MatchingEngine::restingOrderCount(const std::string& symbol) const {
    const auto* book = getBook(symbol);
    if (book == nullptr) {
        return 0;
    }

    return book->restingOrderCount();
}

OrderBook* MatchingEngine::getOrCreateBook(const std::string& symbol) {
    {
        std::shared_lock read_lock(books_mutex_);
        const auto it = books_.find(symbol);
        if (it != books_.end()) {
            return it->second.get();
        }
    }

    std::unique_lock write_lock(books_mutex_);
    auto [it, inserted] = books_.try_emplace(symbol);
    if (inserted) {
        it->second = std::make_unique<OrderBook>(symbol);
    }

    return it->second.get();
}

const OrderBook* MatchingEngine::getBook(const std::string& symbol) const {
    std::shared_lock read_lock(books_mutex_);
    const auto it = books_.find(symbol);
    if (it == books_.end()) {
        return nullptr;
    }

    return it->second.get();
}

} // namespace matching_engine
