#include "matching_engine/matching_engine.hpp"

#include <cstdlib>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace {

void expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        std::exit(1);
    }
}

void testPriceTimePriority() {
    matching_engine::MatchingEngine engine;

    engine.placeOrder({"AAPL", "SELLER_A", matching_engine::Side::Sell, 101, 5});
    engine.placeOrder({"AAPL", "SELLER_B", matching_engine::Side::Sell, 101, 5});
    engine.placeOrder({"AAPL", "BUYER_C", matching_engine::Side::Buy, 101, 8});

    const auto trades = engine.getTradeLog("AAPL");
    expect(trades.size() == 2, "Expected two trades for partial sweep");
    expect(trades[0].seller == "SELLER_A", "First fill must match first-in order at same price");
    expect(trades[0].quantity == 5, "First fill quantity mismatch");
    expect(trades[1].seller == "SELLER_B", "Second fill must match next resting order");
    expect(trades[1].quantity == 3, "Second fill quantity mismatch");
}

void testCancelOrder() {
    matching_engine::MatchingEngine engine;

    const auto id = engine.placeOrder({"MSFT", "B1", matching_engine::Side::Buy, 200, 10});
    expect(engine.cancelOrder("MSFT", id), "Cancellation should succeed for existing resting order");
    expect(!engine.cancelOrder("MSFT", id), "Cancellation should fail after order is already removed");
    expect(engine.restingOrderCount("MSFT") == 0, "Book should be empty after cancel");
}

void testDepthAndPnL() {
    matching_engine::MatchingEngine engine;

    engine.placeOrder({"NVDA", "BUYER", matching_engine::Side::Buy, 300, 10});
    engine.placeOrder({"NVDA", "SELLER", matching_engine::Side::Sell, 299, 7});

    const auto pnl_buyer = engine.getTraderPnL("NVDA", "BUYER");
    const auto pnl_seller = engine.getTraderPnL("NVDA", "SELLER");
    const auto depth = engine.getDepthSnapshot("NVDA", 3);

    expect(pnl_buyer.net_position == 7, "Buyer position should increase by fill quantity");
    expect(pnl_seller.net_position == -7, "Seller position should decrease by fill quantity");
    expect(engine.restingOrderCount("NVDA") == 1, "One partially filled buy order should remain");
    expect(!depth.bids.empty(), "Bid depth should contain residual quantity");
    expect(depth.bids[0].price == 300 && depth.bids[0].quantity == 3, "Residual bid level mismatch");
}

void testConcurrentPlaceAndCancel() {
    matching_engine::MatchingEngine engine;
    std::mutex ids_mutex;
    std::vector<matching_engine::OrderId> ids;
    ids.reserve(2000);

    auto place_worker = [&](int index) {
        for (int i = 0; i < 500; ++i) {
            const auto id = engine.placeOrder({
                "TSLA",
                "T" + std::to_string(index),
                (i % 2 == 0) ? matching_engine::Side::Buy : matching_engine::Side::Sell,
                250 + (i % 5),
                1 + (i % 3),
            });

            if (i % 3 == 0) {
                std::scoped_lock lock(ids_mutex);
                ids.push_back(id);
            }
        }
    };

    std::thread t1(place_worker, 1);
    std::thread t2(place_worker, 2);
    std::thread t3(place_worker, 3);
    std::thread t4(place_worker, 4);

    t1.join();
    t2.join();
    t3.join();
    t4.join();

    for (const auto id : ids) {
        engine.cancelOrder("TSLA", id);
    }

    const auto trades = engine.getTradeLog("TSLA");
    expect(!trades.empty(), "Concurrent flow should produce at least one trade");
}

} // namespace

int main() {
    testPriceTimePriority();
    testCancelOrder();
    testDepthAndPnL();
    testConcurrentPlaceAndCancel();

    std::cout << "All tests passed" << '\n';
    return 0;
}
