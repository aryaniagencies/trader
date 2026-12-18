# Trader

A small Linux-first C++20 scaffold for an Indian-market trading system. It separates the polling loop, strategy, broker adapter, and browser control plane so a small team can extend each piece independently.

## Current scope

- A one-second market-data and order-update polling loop with separate Analyzer and Trader modules.
- A versioned `AnalysisResult` handoff carrying signed target positions, strategy ID, sequence number, freshness deadline, rationale, and optional option-contract metadata.
- An Analyzer that loads historical bars through `MarketDataProvider`, initializes business logic, and scopes/validates candidates.
- A Trader that converts desired positions into order deltas after accounting for current positions and pending orders, then independently rechecks freshness, strategy identity, lot size, capital, margin, and risk limits.
- A `Trader` lifecycle and state module with configured-symbol, lot-size, capital, position-size, stop-loss, and drawdown checks.
- Active-order tracking, cumulative partial-fill accounting, realized/unrealized PnL, cancel/modify hooks, and square-off support.
- F&O contract metadata, Black-Scholes Greeks/implied-volatility calculation, strike selection, expiry cutoff and rollover hooks, broker-provided margin checks, multi-leg submission, and delta/gamma hedge hooks.
- A broker interface with a paper implementation selected by default and a Zerodha Kite Connect REST adapter.
- A local WebSocket server on `127.0.0.1:8765` and a minimal browser page in `web/index.html`.
- Timestamped logging using the standard library.

This is not a production trading application. The paper broker supplies no market data. The Kite Connect adapter supports REST quote polling, historical candles, regular order placement/cancel/modify, order updates, and order margin queries. Kite credentials are never stored in the repository. The adapter expects a daily access token obtained through Zerodha's login flow; token generation/refresh and Kite's streaming ticker WebSocket are not implemented. Live orders remain disabled unless explicitly enabled, and the configured risk limits must be reviewed before use.

The scheduler is the central process: it owns the broker and Trader, routes market data and timer events to separate Analyzer worker processes, and sends their versioned `AnalysisResult` blocks through Trader's existing validation and risk checks. A fixed Analyzer thread pool is started before connections are accepted. The scheduler's main thread listens and accepts worker connections, then dispatches each persistent worker connection to one of those prestarted threads. A separate polling thread retrieves broker updates and market data. Analyzer workers connect over loopback TCP and receive their assigned symbol subset and historical bars during initialization. The scheduler assigns a single monotonic sequence to results from all workers. The browser-facing WebSocket remains a separate local interface.

Inter-process messages use UTF-8 text blocks with a `BEGIN <type>` line, escaped `key=value` fields, and an `END` line. The protocol currently supports one scheduler with a pool of Analyzer processes partitioned by configured symbols. Each Analyzer process runs the base `BusinessLogic`, which is deliberately a skeleton; add the desired strategy logic in the worker before using this as a trading system. The scheduler-worker channel binds to loopback and has no authentication; do not expose it to untrusted networks.

Risk limits set to zero are disabled. Configure meaningful limits before enabling any real broker. `max_drawdown` and `stop_loss_limit` are currency amounts; `max_position_size` is absolute quantity per exchange-qualified symbol.

The executable reads `TRADER_BROKER`, `TRADER_STRATEGY_ID`, comma-separated `TRADER_SYMBOLS`, `TRADER_ALLOCATED_CAPITAL`, `TRADER_MAX_DRAWDOWN`, `TRADER_STOP_LOSS_LIMIT`, `TRADER_MAX_POSITION_SIZE`, and `TRADER_LIVE_ORDERS`. Defaults are the paper broker, a paper strategy over `RELIANCE,TCS`, INR 100,000 allocated, and disabled risk limits. `TRADER_SYMBOLS` can use `EXCHANGE:SYMBOL` entries (for example `NSE:RELIANCE,NFO:NIFTY...`); unqualified symbols use `TRADER_KITE_DEFAULT_EXCHANGE`, which defaults to `NSE`.

## Build

Dependencies: a C++20 compiler, CMake 3.20+, Boost.System/Boost.Beast headers, and OpenSSL.

On Debian or Ubuntu:

```sh
sudo apt install build-essential cmake libboost-dev libssl-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

Start the scheduler, then launch one or more Analyzer workers in separate terminals (worker count must not exceed configured symbols):

```sh
./build/trader scheduler 8766 2
./build/trader analyzer
./build/trader analyzer
```

The default `scheduler` port is `8766`; an Analyzer connects to `127.0.0.1:8766`. The scheduler's browser WebSocket is still on `127.0.0.1:8765`. Open `web/index.html` in a browser and connect to the local backend. Neither local endpoint has authentication; do not expose them to an untrusted network.

To select Zerodha, export credentials and set the adapter configuration before starting the scheduler:

```sh
export TRADER_BROKER=zerodha
export TRADER_KITE_API_KEY=your_api_key
export TRADER_KITE_ACCESS_TOKEN=your_daily_access_token
export TRADER_KITE_DEFAULT_EXCHANGE=NSE
export TRADER_KITE_PRODUCT=CNC
export TRADER_KITE_HISTORY_INTERVAL=day
export TRADER_KITE_HISTORY_DAYS=30
export TRADER_SYMBOLS=NSE:RELIANCE,NSE:TCS
# Leave false until credentials, risk limits, and orders have been validated.
export TRADER_LIVE_ORDERS=false
./build/trader scheduler 8766 2
```

The credentials must be provisioned out-of-band from the Kite Connect login flow; the API secret is not required by the adapter and must not be put in the application environment. Choose `CNC`, `MIS`, or `NRML` to match the instruments and trading plan (for example, derivatives generally require `NRML` or `MIS`). First validate the integration with the paper broker and review instrument symbols, market-hours behavior, risk limits, and order semantics before enabling live orders. Quotes are polled over REST once per scheduler cycle, not streamed.

The adapter follows Zerodha's [Kite Connect v3 authentication](https://kite.trade/docs/connect/v3/user/), [market-data and instruments](https://kite.trade/docs/connect/v3/market-data-and-instruments/), [historical candles](https://kite.trade/docs/connect/v3/historical/), [orders](https://kite.trade/docs/connect/v3/orders/), and [margin calculation](https://kite.trade/docs/connect/v3/margins/) endpoints.

## WebSocket methods

Messages are UTF-8 text commands; server responses are pipe-delimited text.

| Request | Response / behavior |
| --- | --- |
| `get_status` | `status|ok|broker=paper|live_orders=disabled` |
| `subscribe_market_data` | `subscribed|market_data`; subsequent ticks are `tick|exchange|symbol|last_price|timestamp_ms` |
| `unsubscribe_market_data` | `unsubscribed|market_data` |
| `place_order` | `error|live_orders_disabled` |

The protocol is deliberately small and versionable. Validate every command and add authentication before exposing it beyond localhost.

## Extension points

- `KiteBroker` implements Kite Connect REST operations; implement `Broker` for other providers in their own adapter. Keep broker credentials and token handling out of the strategy and frontend.
- Map broker instruments to explicit exchange-qualified symbols, such as `NSE|...` and `BSE|...`; NSE/BSE access depends on the chosen broker account and instrument availability.
- Derive from `BusinessLogic` and implement `evaluate_signals`, `on_bar`, and `on_timer`; these callbacks return desired signed target positions, not broker orders. Analyzer wraps candidates in `AnalysisResult`; Trader converts target positions into orders.
- Candidate sequences must increase per strategy. Results use schema version 1 and default to a three-second freshness window. `generated_at_ms` and `expires_at_ms` are Unix epoch milliseconds; the Trader rejects stale, duplicate, mismatched-strategy, malformed, or expired inputs.
- Configure the strategy and complete symbol universe in the scheduler; it assigns disjoint symbol subsets to workers. Keep Analyzer output declarative: the Trader owns broker state, order timing, and final risk decisions.
- Broker adapters should implement historical data, cumulative order updates, cancel/modify, and `get_margin`. F&O order placement fails closed when the broker does not return valid margin data.
- Greeks use European Black-Scholes without dividends; the default risk-free rate is 6%, theta is per calendar day, and vega is per one volatility percentage point. Validate market conventions and model assumptions for the specific contract.
- Expiry checks receive the exchange-local date and minutes after midnight; the default cutoff is 15:15 local time and must be set according to the broker/exchange rules. No background scheduler invokes the cutoff automatically yet.
- Multi-leg orders are sequential, not atomic. A failed later leg triggers best-effort cancellation of earlier working orders; already-filled legs require separate recovery.
- `stop()` cancels working orders but intentionally leaves positions open. Call `square_off_all()` explicitly when the operational policy requires liquidation.
- Run `ctest --test-dir build --output-on-failure` after building. Persistence, reconnect/backoff, and broker certification are still needed before unattended operation.

## HOW THIS ACTUALLY WORKS

Big picture
This is a C++20 trading-system scaffold. Its central boundary is: strategy logic proposes desired positions; the Trader decides whether and how to turn those targets into orders.


The browser connection is separate from the scheduler-to-worker connection. Both bind to loopback, on different ports.

Modules
Startup and configuration — main.cpp
The same executable runs in either scheduler or analyzer role. In scheduler mode, it reads strategy and broker settings from environment variables, selects the paper or Zerodha adapter, creates the Trader and WebSocket server, then starts the Scheduler. Analyzer mode connects to the scheduler’s worker port.

Shared data model and interfaces — types.hpp, broker.hpp, market_data_provider.hpp
These define the common vocabulary: ticks, historical bars, target candidates, orders, fills, positions, risk limits, and F&O contracts. The Broker interface combines market-data access with connection, polling, order, and optional margin operations. This lets the Trader and Scheduler work with either broker implementation.

Scheduler and worker coordination — scheduler.cpp, scheduler.hpp
The Scheduler owns the main trading loop and coordinates the broker, Trader, web server, and Analyzer workers. It fetches history, partitions configured symbols across workers, and sends each worker its configuration and historical bars. It also polls broker updates and market data once per cycle, routes ticks to the appropriate worker, and passes returned analysis results to the Trader.

Analysis and strategy logic — analyzer.cpp, business_logic.cpp, business_logic.hpp
Analyzer initializes the strategy with its assigned symbols and history, calls strategy callbacks for ticks and timers, and wraps valid proposals in an AnalysisResult. BusinessLogic is the extension point for a real strategy. As currently implemented, its callbacks return no candidates, so the scaffold does not generate trading signals on its own.

Order management and risk — trader.cpp, trader.hpp
The Trader owns runtime positions and active orders. It checks each analysis result’s schema, strategy ID, sequence, and freshness; interprets candidates as desired signed target quantities; and accounts for positions and remaining working orders to calculate the order delta. Before submission it checks symbol scope, quantity and lot size, capital or margin, and configured risk limits. It tracks cumulative fills and calculates realized and unrealized P&L. It also contains F&O utilities, including Greeks, strike selection, expiry/rollover hooks, and hedging helpers; these are not automatically scheduled by the main loop.

Broker adapters — paper_broker.cpp, kite_broker.cpp, kite_broker.hpp
PaperBroker accepts orders for demonstration but supplies no market data. KiteBroker implements the Zerodha REST integration for historical data, quote polling, order operations, updates, and margin queries. For non-paper brokers, order submission is gated by the live-orders setting.

Scheduler/worker wire format — text_protocol.cpp, text_protocol.hpp
Worker communication uses UTF-8 text blocks with BEGIN, escaped key=value fields, and END. The protocol encodes initialization data, ticks, and analysis results. The Scheduler assigns a shared increasing sequence to results from all workers before the Trader sees them.

Browser monitoring — websocket_server.cpp, web/index.html
The server listens on 127.0.0.1:8765; the browser page connects to it and can subscribe to receive ticks. It is a small monitoring interface, not an order-entry UI. The worker TCP endpoint defaults to 127.0.0.1:8766.

Support and tests — log.hpp, tests/test_trader.cpp, CMakeLists.txt
Logging is a small header-only utility. CMake builds the trader executable and a test target covering areas such as lifecycle, analysis handoff, fill accounting, risk limits, F&O helpers, and protocol round trips.

Control flow at runtime
Start the scheduler. It loads configuration, creates the selected broker, and initializes and starts the Trader. It also launches the WebSocket server.
Prepare worker inputs. The Scheduler fetches historical bars, starts its worker thread pool, and accepts Analyzer processes connecting over TCP. It assigns each worker a disjoint subset of the configured symbols and corresponding history.
Initialize each worker. The worker builds an Analyzer and BusinessLogic, initializes them with the received configuration and history, then replies that it is ready.
Poll and dispatch. Each scheduler cycle polls order updates and market data. Updates go to the Trader; each tick is also published to WebSocket subscribers, passed to the Trader for marking positions and recalculating P&L, and sent to the worker responsible for that symbol. The Scheduler also sends timer events to workers.
Analyze and return proposals. A worker passes a tick or timer event to Analyzer, which invokes the relevant strategy callback and packages any candidates into an AnalysisResult. Results travel back over the worker’s persistent TCP connection.
Validate and trade. The Scheduler sequences each result and sends it to the Trader. The Trader checks it again, computes the difference between the requested target and projected position, applies risk checks, then submits accepted orders through the broker.
Reconcile fills. Later broker polls report order updates. The Trader applies new cumulative fills to positions, removes completed orders, and updates P&L.
One implementation detail: although Analyzer has an on_bar callback, the current Scheduler sends workers ticks and timer events; historical bars are supplied during initialization, not streamed as live bar events.

Also, with the defaults, the paper broker produces no ticks and the base BusinessLogic produces no candidates, so the system starts but does not make trading decisions until market data and strategy logic are implemented or configured.

## Getting it running and making requests

Build the executable and tests as described above, then start the scheduler:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
./build/trader scheduler 8766 2
```

The final scheduler argument is the number of Analyzer worker connections to accept. Start that many Analyzer processes in other terminals, without exceeding the number of configured symbols:

```sh
./build/trader analyzer
./build/trader analyzer
```

The scheduler defaults to the paper broker and `RELIANCE,TCS`. The paper broker does not supply ticks, and the base strategy emits no candidates, so a successful startup does not mean that market data or trading signals are flowing. For live-market integration, configure the Zerodha environment variables shown above and provision the daily access token out-of-band. Keep live orders disabled until the integration and risk configuration have been reviewed.

There are two client-facing ways to interact with a running instance:

* **Browser/WebSocket monitoring:** open `web/index.html` and connect it to `ws://127.0.0.1:8765`. Send the plain-text command `get_status`; a normal response is `status|ok|broker=paper|live_orders=disabled`. Send `subscribe_market_data` to receive `subscribed|market_data`, followed by tick messages in the form `tick|exchange|symbol|last_price|timestamp_ms`. Send `unsubscribe_market_data` to stop the subscription. `place_order` currently returns `error|live_orders_disabled` when live orders are disabled. The WebSocket is a small monitoring interface, not a general order-entry API; its documented commands do not expose strategy configuration or arbitrary order placement.
* **Analyzer worker/TCP protocol:** run `./build/trader analyzer` to connect to the scheduler's worker endpoint. This is a persistent process-to-process channel, not an interactive browser API. Messages are UTF-8 text blocks framed by `BEGIN <type>`, escaped `key=value` fields, and `END`. The scheduler sends initialization data (including the worker's symbol subset and historical bars), then tick/timer events; workers return analysis results. The exact message fields are defined by `text_protocol.hpp` and `text_protocol.cpp`. Results are sequenced centrally and pass through Trader validation and risk checks before any order is submitted.

## Sockets and client access

| Endpoint | Listener/client | Purpose | Typical use |
| --- | --- | --- | --- |
| `127.0.0.1:8765` | Scheduler's WebSocket server | Browser monitoring commands and subscribed market-data ticks | Browser page or a WebSocket client on the same host |
| `127.0.0.1:8766` by default | Scheduler's worker TCP listener; Analyzer processes connect as clients | Persistent initialization, event, and analysis-result messages | Start Analyzer processes on the scheduler host |
| Broker HTTPS endpoints | Outbound connections from the selected broker adapter | REST quotes, history, orders, updates, and margin operations as supported by the adapter | Configured by the broker adapter; not an application listener |

The scheduler's worker port can be changed with its command-line port argument. The WebSocket listener remains on port 8765. Neither local listener has authentication, and the worker protocol is not designed for untrusted peers. Keep both bound to loopback and do not expose them directly to the Internet or an untrusted LAN.

A remote browser/client can reach the WebSocket without changing the bind address by using an authenticated SSH port forward from the client machine:

```sh
ssh -N -L 8765:127.0.0.1:8765 user@trading-host
```

Keep that SSH session open, then connect the browser page or a WebSocket client on the client machine to `ws://127.0.0.1:8765`. The local port is forwarded through SSH to the scheduler's loopback listener. Treat access to the SSH account and forwarded port as privileged: the application endpoint itself still has no authentication. Do not bind the application to a public interface as a substitute for a secured gateway. Analyzer workers are expected to connect locally; do not make the worker protocol remotely reachable without adding peer authentication and transport security.

## Operational logic and control flow

1. **Configure and start.** The scheduler reads environment configuration, chooses the paper or Kite adapter, creates the Trader and WebSocket server, then starts the Scheduler. Risk limits set to zero are disabled; review and set meaningful limits before enabling live orders.
2. **Prepare workers.** The scheduler loads historical bars through the broker, partitions the configured symbol universe, starts its fixed Analyzer thread pool, and accepts persistent Analyzer connections. Each worker receives its symbol assignment and history and reports readiness.
3. **Poll and distribute.** A separate polling thread obtains broker order updates and market data. Order updates go to Trader. Each tick is published to WebSocket subscribers, used by Trader to mark positions and update P&L, and routed to the responsible Analyzer worker. Timer events are also sent to workers. The current scheduler does not stream live bars to `on_bar`; historical bars are supplied at initialization.
4. **Analyze.** A worker invokes the relevant `BusinessLogic` callback through Analyzer. The base `BusinessLogic` returns no candidates; a real strategy must be implemented before signals are expected. Analysis results describe desired signed target positions, rather than orders.
5. **Validate and submit.** The scheduler assigns a shared increasing sequence to results from all workers. Trader checks schema version, strategy identity, sequence and freshness, then derives order deltas from desired targets, current positions, and remaining working orders. It independently enforces configured symbol, quantity/lot-size, capital or margin, and risk checks before calling the broker. Live non-paper order submission is gated by the live-orders setting.
6. **Reconcile.** Later broker polls report cumulative order updates. Trader applies only newly reported fills, updates positions and realized/unrealized P&L, and removes completed orders. Shutdown cancels working orders but does not automatically liquidate positions; call square-off explicitly when required by the operational policy.

## What to improve before broader or unattended use

This repository is a scaffold, not a production-ready trading service. A sensible upgrade path is:

* Add authenticated client access, authorization per command, WebSocket origin checks, input/rate limits, and TLS at a suitably configured gateway before allowing remote users. Keep secrets and broker tokens out of source control and logs.
* Authenticate Analyzer peers and validate message sizes, fields, versions, and symbol assignments. Add connection timeouts, reconnect/backoff, worker health reporting, and explicit handling for missing or duplicate workers.
* Persist order/position state and audit events, and reconcile that state against the broker after restarts or disconnects. Define a safe recovery policy for partially filled and multi-leg orders.
* Add operational safeguards: readiness/health endpoints, structured metrics and alerts, clock checks, market-hours controls, a kill switch, startup configuration validation, and tested shutdown/square-off procedures.
* Expand automated tests with protocol compatibility, broker failure and timeout cases, reconnect/restart scenarios, risk-boundary cases, and integration tests against a broker sandbox where available. Keep paper-mode defaults and require deliberate review for live trading.
* Consider a versioned, documented client API and configurable, least-privilege network boundaries if external clients or additional worker hosts become a requirement. Do not expose the current unauthenticated loopback protocols as-is.

Only enable unattended or live operation after broker certification, operational procedures, risk limits, security controls, and recovery behavior have been independently validated.