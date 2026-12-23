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
//  cl.exe /nologo /Zi /Od /W3 /std:c++17 /Femain.exe main.cpp

////////////////////////////////
//~ gab : baseline_utils

#include "base/source/arena.cpp"
#include "base/source/cmd_line.cpp"
#include "base/source/core.cpp"
#include "base/source/entry_point.cpp"
#include "base/source/file.cpp"
#include "base/source/hash_table.cpp"
#include "base/source/log.cpp"
#include "base/source/math.cpp"
#include "base/source/string.cpp"
#include "base/source/thread.cpp"
#include "base/source/thread_context.cpp"
#include "base/source/os/win32/core_win32.cpp"

#include <stdio.h>

#define S8Fmt(s) (int)(s).length, (char *)(s).data

////////////////////////////////
//~ gab : basic types

typedef u32 AccountId;
typedef u32 InstrumentId;
typedef u64 OrderId;
typedef u64 TimestampNs;

typedef i64 Price;
typedef i64 Quantity;
typedef i64 Notional;

#define PriceScale (10000ll)
#define BpsScale   (10000ll)

enum Side : u8
{
	Side_Buy  = 1,
	Side_Sell = 2,
};

enum OrderType : u8
{
	OrderType_Limit  = 1,
	OrderType_Market = 2,
};

enum OrderStatus : u8
{
	OrderStatus_Open            = 1,
	OrderStatus_PartiallyFilled = 2,
	OrderStatus_Filled          = 3,
	OrderStatus_Canceled        = 4,
	OrderStatus_Rejected        = 5,
};

//- gab : reject reasons :: one table, enum + strings generated from it

#define RejectReason_XList \
	X(None,                "ACCEPTED")               \
	X(InvalidQuantity,     "INVALID_QUANTITY")       \
	X(InvalidPrice,        "INVALID_PRICE")          \
	X(InvalidTickSize,     "INVALID_TICK_SIZE")      \
	X(SymbolHalted,        "SYMBOL_HALTED")          \
	X(UnknownInstrument,   "UNKNOWN_INSTRUMENT")     \
	X(UnknownAccount,      "UNKNOWN_ACCOUNT")        \
	X(AccountSuspended,    "ACCOUNT_SUSPENDED")      \
	X(MaxOrderQtyExceeded, "MAX_ORDER_QTY_EXCEEDED") \
	X(MaxNotionalExceeded, "MAX_NOTIONAL_EXCEEDED")  \
	X(PriceCollarBreached, "PRICE_COLLAR_BREACHED")  \
	X(NotionalOverflow,    "NOTIONAL_OVERFLOW")      \
	X(DuplicateOrderId,    "DUPLICATE_ORDER_ID")     \
	X(UnknownOrder,        "UNKNOWN_ORDER")          \
	X(OrderNotActive,      "ORDER_NOT_ACTIVE")       \
	X(AccountMismatch,     "ACCOUNT_MISMATCH")       \
	X(InvalidModifyQty,    "INVALID_MODIFY_QTY")

enum RejectReason : u16
{
#define X(name, string) RejectReason_##name,
	RejectReason_XList
#undef X
	RejectReason_COUNT
};

global String8 reject_reason_string_table[] =
{
#define X(name, string) { (u8 *)string, sizeof(string) - 1 },
	RejectReason_XList
#undef X
};

internal String8 string_from_reject_reason(RejectReason reason)
{
	String8 result = str8_lit("UNKNOWN");
	if (reason < RejectReason_COUNT)
	{
		result = reject_reason_string_table[reason];
	}

	return result;
}

////////////////////////////////
//~ gab : messages + state :: zero is initialization

struct Order
{
	OrderId      order_id;
	TimestampNs  timestamp_ns;
	Price        price;
	Quantity     quantity;
	AccountId    account_id;
	InstrumentId instrument_id;
	Side         side;
	OrderType    type;
};

struct ModifyOrderRequest
{
	OrderId     order_id;
	TimestampNs timestamp_ns;
	Price       new_price;
	Quantity    new_quantity;
	AccountId   account_id;
};

struct CancelOrderRequest
{
	OrderId     order_id;
	TimestampNs timestamp_ns;
	AccountId   account_id;
};

struct TrackedOrder
{
	OrderId      order_id;
	Price        price;
	Quantity     total_qty;
	Quantity     filled_qty;
	AccountId    account_id;
	InstrumentId instrument_id;
	Side         side;
	OrderType    type;
	OrderStatus  status;
};

struct InstrumentState
{
	InstrumentId instrument_id;
	Price        last_trade_price;
	Price        reference_price;
	Price        tick_size;
	Quantity     max_order_qty;
	Notional     max_order_notional;
	u32          collar_bps;
	bool         is_halted;
};

struct AccountLimits
{
	AccountId account_id;
	Notional  max_single_order_notional;
	bool      is_suspended;
};

struct RiskDecision
{
	OrderId      order_id;
	RejectReason reason;
};

struct RaiderRiskTerminal
{
	Arena     *arena;
	HashTable *instrument_from_id;
	HashTable *account_from_id;
	HashTable *order_from_id;
};

////////////////////////////////
//~ gab : helpers

internal bool tracked_order_is_working(TrackedOrder *order)
{
	return order->status == OrderStatus_Open || order->status == OrderStatus_PartiallyFilled;
}

internal RiskDecision risk_decision(OrderId order_id, RejectReason reason)
{
	RiskDecision result = { order_id, reason };
	return result;
}

internal bool risk_decision_is_accepted(RiskDecision decision)
{
	return decision.reason == RejectReason_None;
}

internal bool price_passes_tick_size(Price price, Price tick_size)
{
	return tick_size > 0 && (price % tick_size) == 0;
}

internal Price benchmark_price_from_instrument(InstrumentState *inst)
{
	return (inst->last_trade_price > 0) ? inst->last_trade_price : inst->reference_price;
}

//- gab : price * qty without 128-bit ints :: false on i64 overflow
internal bool notional_from_price_qty(Price price, Quantity qty, Notional *notional_out)
{
	bool overflow = 0;
	if (price > 0)
	{
		overflow = (qty > 0) ? (price > max_i64 / qty) : (qty < min_i64 / price);
	}
	else if (price < 0)
	{
		overflow = (qty > 0) ? (price < min_i64 / qty) : (qty != 0 && price < max_i64 / qty);
	}

	if (!overflow)
	{
		*notional_out = price * qty;
	}

	return !overflow;
}

//- gab : |order_price - ref| <= ref * collar_bps / 10000 :: saturates instead of overflowing
internal bool price_passes_collar(Price order_price, InstrumentState *inst)
{
	bool result = 0;
	Price ref = benchmark_price_from_instrument(inst);
	if (ref > 0 && order_price > 0)
	{
		i64 bps    = (i64)inst->collar_bps;
		i64 whole  = ref / BpsScale;
		i64 rem    = ref % BpsScale;
		i64 diff   = (order_price > ref) ? (order_price - ref) : (ref - order_price);
		bool huge  = (bps != 0 && whole > max_i64 / bps);
		i64 max_dev = huge ? max_i64 : (whole * bps + (rem * bps) / BpsScale);
		result = diff <= max_dev;
	}

	return result;
}

////////////////////////////////
//~ gab : terminal

internal RaiderRiskTerminal *raider_risk_terminal_alloc(void)
{
	ArenaParams params = {};
	params.name = (char *)"raider_risk_terminal_arena";
	Arena *arena = arena_alloc(&params);

	RaiderRiskTerminal *terminal = push_array(arena, RaiderRiskTerminal, 1);
	terminal->arena              = arena;
	terminal->instrument_from_id = hash_table_init(arena, 256);
	terminal->account_from_id    = hash_table_init(arena, 256);
	terminal->order_from_id      = hash_table_init(arena, 4096);

	return terminal;
}

internal void raider_risk_terminal_release(RaiderRiskTerminal *terminal)
{
	arena_release(terminal->arena);
}

internal InstrumentState *risk_instrument_from_id(RaiderRiskTerminal *terminal, InstrumentId id)
{
	return (InstrumentState *)hash_table_search_u64_raw(terminal->instrument_from_id, (u64)id);
}

internal AccountLimits *risk_account_from_id(RaiderRiskTerminal *terminal, AccountId id)
{
	return (AccountLimits *)hash_table_search_u64_raw(terminal->account_from_id, (u64)id);
}

internal TrackedOrder *risk_order_from_id(RaiderRiskTerminal *terminal, OrderId id)
{
	return (TrackedOrder *)hash_table_search_u64_raw(terminal->order_from_id, id);
}

internal void risk_upsert_instrument(RaiderRiskTerminal *terminal, InstrumentState *inst)
{
	InstrumentState *slot = risk_instrument_from_id(terminal, inst->instrument_id);
	if (slot == nullptr)
	{
		slot = push_array(terminal->arena, InstrumentState, 1);
		hash_table_push_u64_raw(terminal->arena, terminal->instrument_from_id, (u64)inst->instrument_id, slot);
	}

	*slot = *inst;
}

internal void risk_upsert_account(RaiderRiskTerminal *terminal, AccountLimits *acct)
{
	AccountLimits *slot = risk_account_from_id(terminal, acct->account_id);
	if (slot == nullptr)
	{
		slot = push_array(terminal->arena, AccountLimits, 1);
		hash_table_push_u64_raw(terminal->arena, terminal->account_from_id, (u64)acct->account_id, slot);
	}

	*slot = *acct;
}

internal void risk_on_market_tick(RaiderRiskTerminal *terminal, InstrumentId id, Price last_price)
{
	InstrumentState *inst = risk_instrument_from_id(terminal, id);
	if (inst != nullptr && last_price > 0)
	{
		inst->last_trade_price = last_price;
	}
}

//- gab : simulated execution callback :: lets us test partial fills before modify/cancel
internal void risk_on_fill(RaiderRiskTerminal *terminal, OrderId order_id, Quantity fill_qty)
{
	TrackedOrder *order = risk_order_from_id(terminal, order_id);
	if (order != nullptr && tracked_order_is_working(order))
	{
		order->filled_qty += fill_qty;
		if (order->filled_qty >= order->total_qty)
		{
			order->filled_qty = order->total_qty;
			order->status     = OrderStatus_Filled;
		}
		else
		{
			order->status = OrderStatus_PartiallyFilled;
		}
	}
}

//- gab : shared economics checks for new + modify :: notional is checked on leaves_qty
internal RejectReason risk_check_order_economics(RaiderRiskTerminal *terminal, AccountId account_id, InstrumentId instrument_id, OrderType type, Price price, Quantity total_qty, Quantity leaves_qty)
{
	RejectReason      reason = RejectReason_None;
	InstrumentState  *inst   = risk_instrument_from_id(terminal, instrument_id);
	AccountLimits    *acct   = risk_account_from_id(terminal, account_id);
	Price             effective_price = 0;
	Notional          leaves_notional = 0;

	if (total_qty <= 0 || leaves_qty <= 0)                                   { reason = RejectReason_InvalidQuantity; }
	else if (type == OrderType_Limit && price <= 0)                          { reason = RejectReason_InvalidPrice; }
	else if (inst == nullptr)                                                { reason = RejectReason_UnknownInstrument; }
	else if (acct == nullptr)                                                { reason = RejectReason_UnknownAccount; }
	else if (inst->is_halted)                                                { reason = RejectReason_SymbolHalted; }
	else if (acct->is_suspended)                                             { reason = RejectReason_AccountSuspended; }
	else if (type == OrderType_Limit && !price_passes_tick_size(price, inst->tick_size)) { reason = RejectReason_InvalidTickSize; }
	else if (total_qty > inst->max_order_qty)                                { reason = RejectReason_MaxOrderQtyExceeded; }
	else
	{
		effective_price = (type == OrderType_Limit) ? price : benchmark_price_from_instrument(inst);
		if (effective_price <= 0)                                                         { reason = RejectReason_InvalidPrice; }
		else if (!notional_from_price_qty(effective_price, leaves_qty, &leaves_notional)) { reason = RejectReason_NotionalOverflow; }
		else if (leaves_notional > inst->max_order_notional ||
		         leaves_notional > acct->max_single_order_notional)                       { reason = RejectReason_MaxNotionalExceeded; }
		else if (type == OrderType_Limit && !price_passes_collar(price, inst))            { reason = RejectReason_PriceCollarBreached; }
	}

	return reason;
}

//- gab : 1. validate + register a new order
internal RiskDecision risk_validate_new(RaiderRiskTerminal *terminal, Order *order)
{
	RejectReason reason = RejectReason_None;
	if (risk_order_from_id(terminal, order->order_id) != nullptr)
	{
		reason = RejectReason_DuplicateOrderId;
	}
	else
	{
		reason = risk_check_order_economics(terminal, order->account_id, order->instrument_id, order->type, order->price, order->quantity, order->quantity);
	}

	if (reason == RejectReason_None)
	{
		TrackedOrder *tracked  = push_array(terminal->arena, TrackedOrder, 1);
		tracked->order_id      = order->order_id;
		tracked->price         = order->price;
		tracked->total_qty     = order->quantity;
		tracked->account_id    = order->account_id;
		tracked->instrument_id = order->instrument_id;
		tracked->side          = order->side;
		tracked->type          = order->type;
		tracked->status        = OrderStatus_Open;
		hash_table_push_u64_raw(terminal->arena, terminal->order_from_id, order->order_id, tracked);
	}

	return risk_decision(order->order_id, reason);
}

//- gab : 2. validate + apply a modify (replace)
internal RiskDecision risk_validate_modify(RaiderRiskTerminal *terminal, ModifyOrderRequest *req)
{
	RejectReason  reason   = RejectReason_None;
	TrackedOrder *existing = risk_order_from_id(terminal, req->order_id);

	if (existing == nullptr)                          { reason = RejectReason_UnknownOrder; }
	else if (!tracked_order_is_working(existing))     { reason = RejectReason_OrderNotActive; }
	else if (existing->account_id != req->account_id) { reason = RejectReason_AccountMismatch; }
	else if (req->new_quantity <= existing->filled_qty) { reason = RejectReason_InvalidModifyQty; }
	else
	{
		Quantity new_leaves_qty = req->new_quantity - existing->filled_qty;
		reason = risk_check_order_economics(terminal, existing->account_id, existing->instrument_id, existing->type, req->new_price, req->new_quantity, new_leaves_qty);
	}

	if (reason == RejectReason_None)
	{
		existing->price     = req->new_price;
		existing->total_qty = req->new_quantity;
	}

	return risk_decision(req->order_id, reason);
}

//- gab : 3. validate + apply a cancel :: risk-reducing, so no halt/collar checks
internal RiskDecision risk_validate_cancel(RaiderRiskTerminal *terminal, CancelOrderRequest *req)
{
	RejectReason  reason   = RejectReason_None;
	TrackedOrder *existing = risk_order_from_id(terminal, req->order_id);

	if (existing == nullptr)                          { reason = RejectReason_UnknownOrder; }
	else if (!tracked_order_is_working(existing))     { reason = RejectReason_OrderNotActive; }
	else if (existing->account_id != req->account_id) { reason = RejectReason_AccountMismatch; }

	if (reason == RejectReason_None)
	{
		existing->status = OrderStatus_Canceled;
	}

	return risk_decision(req->order_id, reason);
}

////////////////////////////////
//~ gab : entry point

internal void print_decision(char *label, RiskDecision decision)
{
	String8 reason = string_from_reject_reason(decision.reason);
	printf("%s%.*s\n", label, S8Fmt(reason));
}

void entry_point(CmdLine *cmdline)
{
	RaiderRiskTerminal *terminal = raider_risk_terminal_alloc();

	//- gab : instrument 101 :: tick size 0.0500 (500 units)
	InstrumentState inst = {};
	inst.instrument_id      = 101;
	inst.tick_size          = 500;
	inst.last_trade_price   = 150 * PriceScale;
	inst.reference_price    = 150 * PriceScale;
	inst.max_order_qty      = 1000;
	inst.max_order_notional = 100000 * PriceScale;
	inst.collar_bps         = 500;
	risk_upsert_instrument(terminal, &inst);

	AccountLimits acct = {};
	acct.account_id                = 1;
	acct.max_single_order_notional = 50000 * PriceScale;
	risk_upsert_account(terminal, &acct);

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
	print_decision((char *)"1. Bad tick:   ", risk_validate_new(terminal, &bad_tick));

	//- gab : 2. valid order: 150.05, qty 100 -> ACCEPTED
	Order good_order = bad_tick;
	good_order.order_id = 1002;
	good_order.price    = 150 * PriceScale + 500;
	print_decision((char *)"2. Valid new:  ", risk_validate_new(terminal, &good_order));

	//- gab : simulate a partial fill of 60
	risk_on_fill(terminal, 1002, 60);

	//- gab : 3. invalid modify: total qty 50 is below the 60 already filled -> INVALID_MODIFY_QTY
	ModifyOrderRequest bad_mod = {};
	bad_mod.order_id     = 1002;
	bad_mod.timestamp_ns = 2;
	bad_mod.new_price    = 150 * PriceScale + 500;
	bad_mod.new_quantity = 50;
	bad_mod.account_id   = 1;
	print_decision((char *)"3. Bad modify: ", risk_validate_modify(terminal, &bad_mod));

	//- gab : 4. valid modify: price 151.00, total qty 120 -> ACCEPTED
	ModifyOrderRequest good_mod = {};
	good_mod.order_id     = 1002;
	good_mod.timestamp_ns = 3;
	good_mod.new_price    = 151 * PriceScale;
	good_mod.new_quantity = 120;
	good_mod.account_id   = 1;
	print_decision((char *)"4. Good mod:   ", risk_validate_modify(terminal, &good_mod));

	//- gab : 5. cancel the remaining 60 -> ACCEPTED
	CancelOrderRequest cancel_req = {};
	cancel_req.order_id     = 1002;
	cancel_req.timestamp_ns = 4;
	cancel_req.account_id   = 1;
	print_decision((char *)"5. Cancel:     ", risk_validate_cancel(terminal, &cancel_req));

	//- gab : 6. cancel again on an already-canceled order -> ORDER_NOT_ACTIVE
	print_decision((char *)"6. Re-cancel:  ", risk_validate_cancel(terminal, &cancel_req));

	raider_risk_terminal_release(terminal);
}