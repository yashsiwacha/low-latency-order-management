#include "matching_engine/matching_engine.hpp"

#include <chrono>
#include <iostream>
#include <random>
#include <thread>
#include <vector>

int main() {
    matching_engine::MatchingEngine engine;

    constexpr std::int64_t base_price = 10000;
    constexpr int producer_threads = 4;
    constexpr int orders_per_thread = 5000;

    auto producer = [&](int tid) {
        std::mt19937_64 rng(static_cast<std::uint64_t>(tid) + 42ULL);
        std::uniform_int_distribution<int> side_dist(0, 1);
        std::uniform_int_distribution<int> px_dist(-20, 20);
        std::uniform_int_distribution<int> qty_dist(1, 10);

        for (int i = 0; i < orders_per_thread; ++i) {
            matching_engine::NewOrderRequest request{};
            request.symbol = "EPAM";
            request.trader = "TRADER_" + std::to_string(tid);
            request.side = (side_dist(rng) == 0) ? matching_engine::Side::Buy : matching_engine::Side::Sell;
            request.price = base_price + px_dist(rng);
            request.quantity = qty_dist(rng);
            engine.placeOrder(request);
        }
    };

    const auto start = std::chrono::steady_clock::now();

    std::vector<std::thread> workers;
    workers.reserve(producer_threads);
    for (int t = 0; t < producer_threads; ++t) {
        workers.emplace_back(producer, t);
    }
    for (auto& worker : workers) {
        worker.join();
    }

    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - start);

    const auto trades = engine.getTradeLog("EPAM");
    const auto depth = engine.getDepthSnapshot("EPAM", 5);

    std::cout << "Orders submitted: " << (producer_threads * orders_per_thread) << '\n';
    std::cout << "Trades executed: " << trades.size() << '\n';
    std::cout << "Elapsed (ms): " << elapsed.count() << '\n';

    std::cout << "Top bids:" << '\n';
    for (const auto& level : depth.bids) {
        std::cout << "  " << level.price << " -> " << level.quantity << '\n';
    }

    std::cout << "Top asks:" << '\n';
    for (const auto& level : depth.asks) {
        std::cout << "  " << level.price << " -> " << level.quantity << '\n';
    }

    const auto trader_0 = engine.getTraderPnL("EPAM", "TRADER_0");
    std::cout << "TRADER_0 net position: " << trader_0.net_position << '\n';
    std::cout << "TRADER_0 cash: " << trader_0.cash << '\n';

    return 0;
}
