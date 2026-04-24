# Low-Latency Order Matching Engine

![C++](https://img.shields.io/badge/C%2B%2B-20-0B5FFF)
![Architecture](https://img.shields.io/badge/Architecture-CLOB-1F7A8C)
![Execution](https://img.shields.io/badge/Execution-Price--Time%20Priority-2D9C5A)
![Design](https://img.shields.io/badge/Design-Multithreaded-E67E22)

A production-style exchange matching core built in modern C++, designed to process buy and sell limit orders with deterministic price-time priority, low-latency data paths, and thread-safe order book operations.

---

## What This System Does

This engine models the heart of an electronic exchange.

- Accepts incoming buy and sell orders.
- Executes trades when opposite-side prices cross.
- Preserves strict market fairness through price-time priority.
- Leaves unmatched quantity resting in the order book.
- Supports order cancellation by order id.
- Produces real-time trade events, depth snapshots, and trader-level PnL.

---

## Visual Architecture

```mermaid
flowchart LR
    A[Client Order Flow] --> B[MatchingEngine]
    B --> C{Symbol Router}
    C --> D[OrderBook: EPAM]
    C --> E[OrderBook: AAPL]

    D --> F[Bids: price desc + FIFO queue]
    D --> G[Asks: price asc + FIFO queue]
    D --> H[Order Index: id -> location]
    D --> I[Trade Log]
    D --> J[Trader PnL]
```

---

## How Matching Works

### Price Priority

- Highest bid has priority among buyers.
- Lowest ask has priority among sellers.
- A trade is possible when bid price >= ask price.

### Time Priority

- At the same price level, earlier orders execute first.
- FIFO is enforced using queue-like ordering per price level.

### Fill Lifecycle

1. New order arrives.
2. Engine checks best opposite-side price.
3. If crossing, engine fills against oldest resting order at best price.
4. Fill repeats until incoming order is fully filled or no crossing remains.
5. Residual quantity, if any, is inserted into the book as resting liquidity.

---

## Concurrency Model

The design minimizes lock contention while keeping deterministic behavior.

- One global symbol registry in MatchingEngine.
- One lock domain per symbol OrderBook.
- Reads (depth, trade log, PnL) are shared-lock operations.
- Writes (place/cancel/match) are unique-lock operations.

Result:

- Different symbols can be processed in parallel.
- Same-symbol writes remain serialized for correctness.
- Read-heavy workloads scale better through shared access.

---

## Data Structures For Low Latency

| Component | Structure | Why It Is Used |
|---|---|---|
| Bid Ladder | map<price, list<Order>, greater<>> | Fast best-bid access and ordered traversal |
| Ask Ladder | map<price, list<Order>, less<>> | Fast best-ask access and ordered traversal |
| Price Queue | list<Order> | Stable iterators and FIFO semantics |
| Cancellation Index | unordered_map<OrderId, locator> | O(1)-style lookup for cancels |
| Trade Journal | vector<Trade> | Cache-friendly append/read of events |
| PnL Ledger | unordered_map<trader, stats> | Fast trader-level updates |

---

## Market Outputs

### Trade Stream

Each execution records:

- symbol
- buyer and seller identifiers
- buy/sell order ids
- execution price
- execution quantity
- sequence number

### Market Depth Snapshot

Returns top N price levels:

- bids (best to worse)
- asks (best to worse)
- aggregated quantity per level

### Trader PnL

- Buyer: position increases, cash decreases.
- Seller: position decreases, cash increases.

---

## Production Readiness Characteristics

- Deterministic matching under concurrent submission.
- Clear separation of routing (MatchingEngine) and execution (OrderBook).
- Lock-scoped mutation paths for state consistency.
- Memory-efficient container choices for predictable runtime behavior.
- Extensible baseline for risk checks, persistence, and market-data streaming.

---

## CV Summary

Built a production-style C++ matching engine implementing exchange-grade price-time priority, symbol-partitioned concurrency, low-latency STL container design, and real-time execution analytics (trade log, market depth, and trader-level PnL).
