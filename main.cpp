/*
Building a trading risk terminal in C/C++ is an awesome project for learning low-latency systems, clean architecture, and financial engineering.
To get a working, demonstrable terminal fast without getting bogged down in complex math or networking early on, start with a single-threaded, deterministic pre-trade risk check terminal using mock market data, then scale up to multi-threading and real-time portfolio analytics.
Here is a practical, four-phase roadmap to take your project from a basic prototype to a high-performance system.

Project Roadmap Overview


Phase   Core Focus  Key Deliverable Primary C++ Concepts
Phase 1: Core Engine
    Synchronous pre-trade checks    Single-threaded order validator Value semantics, fixed-point math, RAII
Phase 2: State & PnL
    Real-time position & exposure tracking  Live portfolio & margin calculator  Hash maps, custom allocators, cache locality
Phase 3: Concurrency
    Low-latency multi-threading Lock-free ingestion & risk pipeline Atomics, SPSC/MPMC queues, thread pinning
Phase 4: Advanced & Ops
    Market risk & production readiness  VaR terminal, replay tool & metrics   SIMD, memory-mapped files, benchmarking


Phase 1: The Core Pre-Trade Gatekeeper (Weeks 1–2)


Goal: Validate incoming orders synchronously before they reach a simulated matching terminal.

• Define core data structures. Build compact, cache-friendly structs for Order, ExecutionReport, Instrument, and Account. Avoid double for prices and quantities; use 64-bit integers (int64_t) with fixed-point scaling (e.g., multiplying prices by 10⁴) to prevent floating-point rounding bugs.
• Implement basic fat-finger checks. Build a modular rule pipeline that rejects orders failing basic sanity limits: maximum order size, maximum notional value, price collar bands (e.g., order price cannot deviate more than 5% from the last traded price), and restricted symbol lists.
• Build a deterministic simulator. Create a simple CLI harness that reads a CSV or binary file of mock orders and market ticks, passes them through your risk terminal, and outputs ACCEPT or REJECT with exact reason codes.
• Set up strict testing. Integrate GoogleTest or Catch2 early to verify edge cases like zero quantities, negative prices, and integer overflows.

Phase 2: Position Tracking & Real-Time PnL (Weeks 3–4)


Goal: Maintain live state across orders, fills, and market price updates.

• Track open orders vs. filled positions. Distinguish between settled/filled positions and working (open) orders. Your risk terminal must calculate worst-case exposure assuming all open buy orders fill or all open sell orders fill.
• Compute live PnL and margin. Track Unrealized PnL (mark-to-market using live tick updates) and Realized PnL (using FIFO or average-cost accounting). Add a simple buying-power check that rejects new orders if available margin drops below zero.
• Optimize data lookups. Replace standard std::unordered_map with flat, open-addressing hash maps (like absl::flat_hash_map or a custom linear-probing table) keyed by integer InstrumentID and AccountID to avoid pointer chasing and heap allocations on the hot path.
• Add rate limiting. Implement a token-bucket or sliding-window counter per account to catch runaway algorithms (e.g., max 50 orders per second).

Phase 3: Low-Latency Concurrency & Networking (Weeks 5–7)


Goal: Decouple market data, order ingestion, and risk checks across threads.

• Introduce lock-free queues. Move away from mutexes on the critical path. Implement or integrate a Single-Producer Single-Consumer (SPSC) ring buffer to pass incoming market data ticks and order requests into your risk terminal thread.
• Design a single-writer risk thread. Keep all account and position state owned by a single pinned risk thread. Having one thread mutate state eliminates race conditions and lock contention while keeping CPU L1/L2 caches hot.
• Add binary wire protocols. Build a parser for a realistic binary protocol—such as ITCH for market data and OUCH or FIX (Simple Binary Encoding) for orders—using zero-copy std::span views over raw socket buffers.
• Implement a kill switch. Add an out-of-band control channel that lets an operator immediately halt trading for a specific symbol, account, or the entire system, automatically generating cancel requests for all working orders.

Phase 4: Portfolio Risk, Replay & Benchmarking (Weeks 8+)


Goal: Add quantitative risk metrics and prove your system's performance.

• Build an asynchronous risk worker. Offload heavier math—like Parametric Value at Risk (VaR), Greeks aggregation (Delta/Gamma/Vega), or stress-test scenarios—to a background thread that reads periodic snapshots of the portfolio without blocking order checks.
• Add deterministic event sourcing. Log every incoming tick, order, and risk decision to a memory-mapped file (mmap). Build a replay mode that can reconstruct the exact risk state at any nanosecond in history for debugging or compliance audits.
• Measure tail latency. Instrument your code with std::chrono::steady_clock or hardware timestamp counters (rdtsc) and compute histograms (p50, p99, p99.9 latency) using HdrHistogram. Tune memory alignment (alignas(64)) to eliminate false sharing between threads.

Recommended Tech Stack & Next Step

• Language & Build: C++20 (for std::span, concepts, and std::atomic improvements) with CMake, Ninja, and Clang/GCC with -O3 -march=native and Address/UndefinedBehavior Sanitizers enabled in debug builds.
• First Step Today: Create your repository, set up CMake with a unit-test framework, and write the fixed-point Price and Quantity types along with your core Order struct before writing any risk logic.
To help you tailor the architecture and code structure, let me know:
• Asset class you want to target (equities, crypto, or futures/options)
• Primary learning goal (ultra-low-latency C++ techniques, quantitative risk math, or distributed system design)
• Target OS (Linux for epoll/thread pinning, or macOS/Windows)

*/

////////////////////////////////
//~ gab : raider-risk-terminal :: pre-trade risk terminal
//
//  build.bat [debug|release] -> build\raider_risk_terminal.exe
//  unity build : build.bat pulls in every .cpp under base\source and source, then this file last.

#include <stdio.h>

#include "base/include/cmd_line.h"
#include "base/include/file.h"
#include "base/include/string.h"

#include "include/raider_risk_terminal.h"

////////////////////////////////
//~ gab : clay

#include "vendor/clay/clay.h"

void HandleClayErrors(Clay_ErrorData errorData)
{
    printf("%s", errorData.errorText.chars);
}

////////////////////////////////
//~ gab : entry point

internal void print_decision(char *label, RiskDecision decision)
{
	String8 reason = string_from_reject_reason(decision.reason);
	printf("%s%.*s\n", label, (int)(reason).length, (char *)(reason).data);
}

void entry_point(CmdLine *cmdline)
{
	RaiderRiskTerminal *terminal = raider_risk_terminal_alloc();

	String8 instruments_path = str8_lit("C:\\Users\\gaura\\projects\\raider-risk-terminal\\financial_instruments.csv");
	raider_risk_terminal_parse_instruments(terminal, instruments_path);

	String8 messages_path = str8_lit("C:\\Users\\gaura\\projects\\raider-risk-terminal\\financial_notifications.csv");
	raider_risk_terminal_parse_messages(terminal, messages_path);

	////////////////////////////////
	//~ gab : clay

    Clay_Raylib_Initialize(1024, 768, "Introducing Clay Demo", FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIGHDPI | FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT);

    uint64_t clayRequiredMemory = Clay_MinMemorySize();
    Clay_Arena clayMemory = Clay_CreateArenaWithCapacityAndMemory(clayRequiredMemory, malloc(clayRequiredMemory));
    Clay_Initialize(
        clayMemory,
        Clay_Dimensions{
            .width = (float)GetScreenWidth(),
            .height = (float)GetScreenHeight()
        },
        Clay_ErrorHandler{ HandleClayErrors }
    );

    const int FONT_ID_BODY_16 = 0;
    Font fonts[1];
    fonts[FONT_ID_BODY_16] = LoadFontEx("vendor/clay/raylib/Roboto-Regular.ttf", 48, 0, 400);
    SetTextureFilter(fonts[FONT_ID_BODY_16].texture, TEXTURE_FILTER_BILINEAR);
    Clay_SetMeasureTextFunction(Raylib_MeasureText, fonts);

    ClayVideoDemo_Data data = ClayVideoDemo_Initialize();

    while (!WindowShouldClose()) {
        // Run once per frame
        Clay_SetLayoutDimensions(Clay_Dimensions{
            .width = (float)GetScreenWidth(),
            .height = (float)GetScreenHeight()
        });

        Vector2 mousePosition = GetMousePosition();
        Vector2 scrollDelta = GetMouseWheelMoveV();
        Clay_SetPointerState(
            Clay_Vector2{ mousePosition.x, mousePosition.y },
            IsMouseButtonDown(0)
        );
        Clay_UpdateScrollContainers(
            true,
            Clay_Vector2{ scrollDelta.x, scrollDelta.y },
            GetFrameTime()
        );

        Clay_RenderCommandArray renderCommands = ClayVideoDemo_CreateLayout(&data);

        BeginDrawing();
        ClearBackground(BLACK);
        Clay_Raylib_Render(renderCommands, fonts);
        EndDrawing();
    }

    Clay_Raylib_Close();

	/*
	//- gab : instrument 101 :: tick size 0.0500 (500 units)
	InstrumentState inst = {};
	inst.instrument_id      = 101;
	inst.tick_size          = 500;
	inst.last_trade_price   = 150 * PriceScale;
	inst.reference_price    = 150 * PriceScale;
	inst.max_order_qty      = 1000;
	inst.max_order_notional = 100000 * PriceScale;
	inst.collar_bps         = 500;
	raider_risk_terminal_upsert_instrument(terminal, &inst);

	AccountLimits acct = {};
	acct.account_id                = 1;
	acct.max_single_order_notional = 50000 * PriceScale;
	raider_risk_terminal_upsert_account(terminal, &acct);

	//- gab : 1. bad tick size: 150.02 is not a multiple of 0.05 -> INVALID_TICK_SIZE
	Order bad_tick = {};
	bad_tick.instrument_id = 101;
	bad_tick.account_id    = 1;
	bad_tick.order_id      = 1001;
	bad_tick.price         = 150 * PriceScale + 200;
	bad_tick.quantity      = 100;
	bad_tick.timestamp_ns  = 1;
	bad_tick.side          = Side_Buy;
	bad_tick.type          = OrderType_Limit;
	print_decision((char *)"1. Bad tick:   ", raider_risk_terminal_validate_new(terminal, &bad_tick));

	//- gab : 2. valid order: 150.05, qty 100 -> ACCEPTED
	Order good_order = bad_tick;
	good_order.order_id = 1002;
	good_order.price    = 150 * PriceScale + 500;
	print_decision((char *)"2. Valid new:  ", raider_risk_terminal_validate_new(terminal, &good_order));

	//- gab : simulate a partial fill of 60
	raider_risk_terminal_on_fill(terminal, 1002, 60);

	//- gab : 3. invalid modify: total qty 50 is below the 60 already filled -> INVALID_MODIFY_QTY
	ModifyOrderRequest bad_mod = {};
	bad_mod.order_id     = 1002;
	bad_mod.timestamp_ns = 2;
	bad_mod.new_price    = 150 * PriceScale + 500;
	bad_mod.new_quantity = 50;
	bad_mod.account_id   = 1;
	print_decision((char *)"3. Bad modify: ", raider_risk_terminal_validate_modify(terminal, &bad_mod));

	//- gab : 4. valid modify: price 151.00, total qty 120 -> ACCEPTED
	ModifyOrderRequest good_mod = {};
	good_mod.order_id     = 1002;
	good_mod.timestamp_ns = 3;
	good_mod.new_price    = 151 * PriceScale;
	good_mod.new_quantity = 120;
	good_mod.account_id   = 1;
	print_decision((char *)"4. Good mod:   ", raider_risk_terminal_validate_modify(terminal, &good_mod));

	//- gab : 5. cancel the remaining 60 -> ACCEPTED
	CancelOrderRequest cancel_req = {};
	cancel_req.order_id     = 1002;
	cancel_req.timestamp_ns = 4;
	cancel_req.account_id   = 1;
	print_decision((char *)"5. Cancel:     ", raider_risk_terminal_validate_cancel(terminal, &cancel_req));

	//- gab : 6. cancel again on an already-canceled order -> ORDER_NOT_ACTIVE
	print_decision((char *)"6. Re-cancel:  ", raider_risk_terminal_validate_cancel(terminal, &cancel_req));
	*/

	raider_risk_terminal_release(terminal);
}