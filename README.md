# Low-Latency Order Matching Engine

![C++](https://img.shields.io/badge/C%2B%2B-20-blue.svg)
![Build](https://img.shields.io/badge/Build-CMake-brightgreen.svg)
![Tests](https://img.shields.io/badge/Tests-Enabled-success.svg)
![Concurrency](https://img.shields.io/badge/Concurrency-Multithreaded-orange.svg)

Production-style exchange matching core implemented in modern C++ with deterministic price-time priority, symbol-level concurrency, cancellation support, trade event capture, market depth snapshots, and trader-level PnL accounting.

## 1. System Overview

This project models a simplified but realistic central limit order book (CLOB) used by exchanges.

Core responsibilities:

- Accept buy and sell limit orders.
- Match crossing orders immediately using price-time priority.
- Keep non-filled quantities as resting liquidity in the book.
- Support cancellation by order id.
- Expose real-time trade history.
- Expose depth snapshots (top N price levels).
- Track per-trader net position and cash PnL.

The implementation is designed for low-latency behavior under concurrent access using efficient STL containers and lock-scoping strategies.

## 2. High-Level Architecture

```text
+-------------------------+
|      MatchingEngine     |
| symbol -> OrderBook map |
+-----------+-------------+
						|
						| route by symbol
						v
+-------------------------+
|        OrderBook        |
|-------------------------|
| bids: map<price, list>  |
| asks: map<price, list>  |
| index: id -> iterator   |
| trades: vector<Trade>   |
| pnl: trader -> stats    |
+-------------------------+
```

Component responsibilities:

- MatchingEngine:
	- Owns all symbol books.
	- Creates books lazily when first order for symbol arrives.
	- Assigns monotonic sequence ids to incoming orders.
	- Provides external API for place, cancel, depth, trade log, and PnL.

- OrderBook:
	- Executes matching logic for one symbol.
	- Maintains bid/ask ladders and FIFO queues at each price level.
	- Stores order locator index for O(1)-style cancellation lookup.
	- Appends trade events and updates PnL atomically with matching.

## 3. Order Model And Data Flow

Incoming order fields:

- symbol: instrument key.
- trader: trader/account identifier.
- side: Buy or Sell.
- price: limit price.
- quantity: remaining units.

Lifecycle:

1. Client submits NewOrderRequest.
2. MatchingEngine routes by symbol and assigns sequence id.
3. OrderBook takes write lock and attempts immediate matching.
4. For each fill:
	 - create Trade event,
	 - decrement incoming and resting quantities,
	 - remove fully filled resting orders from index and queue,
	 - update buyer/seller PnL.
5. If incoming quantity remains after matching, add residual as resting order preserving FIFO at its price level.
6. Return order id (sequence id) to caller.

## 4. Matching Algorithm (Price-Time Priority)

Buy order path:

1. Read best ask (lowest ask price).
2. While best ask price <= buy limit and incoming quantity > 0:
	 - consume from head of ask FIFO queue (oldest first),
	 - fill min(incoming.qty, resting.qty),
	 - continue until price no longer crosses or incoming fully filled.

Sell order path:

1. Read best bid (highest bid price).
2. While best bid price >= sell limit and incoming quantity > 0:
	 - consume from head of bid FIFO queue,
	 - fill min(incoming.qty, resting.qty),
	 - continue until no crossing or incoming fully filled.

Determinism guarantees:

- Better price executes first due to ordered maps.
- Earlier arrival executes first at same price due to list FIFO ordering.

## 5. Data Structures And Complexity

- Bid ladder: std::map<int64_t, std::list<Order>, std::greater<>>
	- Best bid is begin().
- Ask ladder: std::map<int64_t, std::list<Order>, std::less<>>
	- Best ask is begin().
- Price queue: std::list<Order>
	- Stable iterators allow safe order index references.
- Order index: std::unordered_map<OrderId, locator>
	- locator contains side, price, and list iterator.

Typical operations:

- Place/match: O(number of fills + price-level transitions).
- Cancel: O(1)-style index lookup + O(log N) price-level map access.
- Depth snapshot top K: O(K + traversed queue sizes for aggregate quantity).
- Trade log read: O(T) copy cost, where T is number of trades.

## 6. Concurrency Design

Synchronization strategy:

- MatchingEngine uses shared_mutex around symbol book map.
	- shared lock for read-only lookup,
	- unique lock only when creating a new symbol book.
- Each OrderBook has its own shared_mutex.
	- unique lock for place/cancel (state mutation),
	- shared lock for trade log, depth, PnL, and count reads.

Concurrency implications:

- Different symbols can progress in parallel (lock partitioning by book).
- Reads can run concurrently with other reads for the same symbol.
- Writes on same symbol are serialized to preserve deterministic matching and consistency.

## 7. Cancellation Semantics

Cancel flow:

1. Locate order in order_index using id.
2. Resolve side and price level.
3. Erase from corresponding FIFO list.
4. Remove empty price level from map.
5. Remove from order_index.

Behavioral notes:

- Returns false when order id does not exist (already filled, canceled, or invalid).
- Cancellation cannot remove already executed quantity.

## 8. Trade Events, PnL, And Market Depth

Trade event contents:

- symbol
- buy_order_id
- sell_order_id
- buyer
- seller
- price
- quantity
- sequence

PnL accounting:

- Buyer:
	- net_position += quantity
	- cash -= price * quantity
- Seller:
	- net_position -= quantity
	- cash += price * quantity

Depth snapshot:

- Returns top N bid and ask price levels.
- Aggregates total remaining quantity per level.
- Preserves natural market ordering (best-to-worse).

## 9. Reliability And Correctness Considerations

Implemented correctness guards:

- Single-writer critical sections for consistent book mutation.
- Removal from index when orders are fully filled/canceled.
- FIFO preservation through list head consumption.
- Resting residual insertion after matching completes.

Current scope limits:

- In-memory engine only (no persistence/replay).
- No risk checks (credit, fat-finger, position limits).
- No session controls (halts, auctions, market states).
- No time-in-force variants beyond standard resting behavior.

## 10. Performance Characteristics

Latency-focused choices:

- STL containers chosen for predictable iterator behavior and low overhead.
- Per-symbol locking reduces global contention.
- Lock duration limited to mutation-critical paths.
- Trade log reserve to reduce reallocations.

Potential production upgrades:

- Custom allocators and object pools.
- Lock-free ingestion queue ahead of book workers.
- CPU pinning and NUMA-aware book sharding.
- Snapshot delta streams instead of full copies.

## 11. Project Structure

```text
low-latency-order-matching-engine/
	include/matching_engine/
		matching_engine.hpp
		order_book.hpp
		types.hpp
	src/
		matching_engine.cpp
		order_book.cpp
		main.cpp
	tests/
		test_matching_engine.cpp
	CMakeLists.txt
	README.md
```

## 12. Build And Run

### Windows (MinGW)

```powershell
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_CXX_COMPILER="C:/mingw64/bin/g++.exe" -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./build/matching_engine_app.exe
```

### Linux / macOS

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./build/matching_engine_app
```

## 13. Test Strategy

The test executable validates:

- Price-time ordering at same price level.
- Partial fill handling.
- Cancellation correctness and idempotence behavior.
- PnL and depth state after executions.
- Multi-threaded order flow stability.

Run tests:

```powershell
ctest --test-dir build --output-on-failure
```

## 14. Example Runtime Output

```text
Orders submitted: 20000
Trades executed: 14386
Elapsed (ms): 11
Top bids:
	9993 -> 11
	9992 -> 3
Top asks:
	10000 -> 1
	10003 -> 12
TRADER_0 net position: -641
TRADER_0 cash: 6.41038e+06
```

## 15. CV Summary

Built a production-style C++ matching engine with deterministic price-time execution, symbol-level concurrent order books, cancellation and fill lifecycle management, real-time depth and trade analytics, and trader-level PnL accounting.
#   l o w - l a t e n c y - o r d e r - m a n a g e m e n t  
 