#include "../base/include/arena.h"
#include "../base/include/hash_table.h"
#include "../base/include/string.h"
#include "../include/core.h"
#include "../include/pre_trade_risk.h"

////////////////////////////////
//~ gab : reject reasons

global String8 reject_reason_string_table[] =
{
#define X(name, string) { (u8 *)string, sizeof(string) - 1 },
	RejectReason_XList
#undef X
};

String8 string_from_reject_reason(RejectReason reason)
{
	String8 result = str8_lit("UNKNOWN");
	if (reason < RejectReason_COUNT)
	{
		result = reject_reason_string_table[reason];
	}

	return result;
}

////////////////////////////////
//~ gab : helpers

bool tracked_order_is_working(TrackedOrder *order)
{
	return order->status == OrderStatus_Open || order->status == OrderStatus_PartiallyFilled;
}

RiskDecision risk_decision(OrderId order_id, RejectReason reason)
{
	RiskDecision result = { order_id, reason };
	return result;
}

bool risk_decision_is_accepted(RiskDecision decision)
{
	return decision.reason == RejectReason_None;
}

bool price_passes_tick_size(Price price, Price tick_size)
{
	return tick_size > 0 && (price % tick_size) == 0;
}

Price benchmark_price_from_instrument(InstrumentState *inst)
{
	return (inst->last_trade_price > 0) ? inst->last_trade_price : inst->reference_price;
}

//- gab : |order_price - ref| <= ref * collar_bps / 10000 :: saturates instead of overflowing
bool price_passes_collar(Price order_price, InstrumentState *inst)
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

RaiderRiskTerminal* raider_risk_terminal_alloc(void)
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

void raider_risk_terminal_release(RaiderRiskTerminal *terminal)
{
	arena_release(terminal->arena);
}

InstrumentState* risk_instrument_from_id(RaiderRiskTerminal *terminal, InstrumentId id)
{
	return (InstrumentState *)hash_table_search_u64_raw(terminal->instrument_from_id, (u64)id);
}

AccountLimits* risk_account_from_id(RaiderRiskTerminal *terminal, AccountId id)
{
	return (AccountLimits *)hash_table_search_u64_raw(terminal->account_from_id, (u64)id);
}

TrackedOrder* risk_order_from_id(RaiderRiskTerminal *terminal, OrderId id)
{
	return (TrackedOrder *)hash_table_search_u64_raw(terminal->order_from_id, id);
}

void risk_upsert_instrument(RaiderRiskTerminal *terminal, InstrumentState *inst)
{
	InstrumentState *slot = risk_instrument_from_id(terminal, inst->instrument_id);
	if (slot == nullptr)
	{
		slot = push_array(terminal->arena, InstrumentState, 1);
		hash_table_push_u64_raw(terminal->arena, terminal->instrument_from_id, (u64)inst->instrument_id, slot);
	}

	*slot = *inst;
}

void risk_upsert_account(RaiderRiskTerminal *terminal, AccountLimits *acct)
{
	AccountLimits *slot = risk_account_from_id(terminal, acct->account_id);
	if (slot == nullptr)
	{
		slot = push_array(terminal->arena, AccountLimits, 1);
		hash_table_push_u64_raw(terminal->arena, terminal->account_from_id, (u64)acct->account_id, slot);
	}

	*slot = *acct;
}

void risk_on_market_tick(RaiderRiskTerminal *terminal, InstrumentId id, Price last_price)
{
	InstrumentState *inst = risk_instrument_from_id(terminal, id);
	if (inst != nullptr && last_price > 0)
	{
		inst->last_trade_price = last_price;
	}
}

//- gab : simulated execution callback :: lets us test partial fills before modify/cancel
void risk_on_fill(RaiderRiskTerminal *terminal, OrderId order_id, Quantity fill_qty)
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
RejectReason risk_check_order_economics(RaiderRiskTerminal *terminal, AccountId account_id, InstrumentId instrument_id, OrderType type, Price price, Quantity total_qty, Quantity leaves_qty)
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
RiskDecision risk_validate_new(RaiderRiskTerminal *terminal, Order *order)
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
RiskDecision risk_validate_modify(RaiderRiskTerminal *terminal, ModifyOrderRequest *req)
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
RiskDecision risk_validate_cancel(RaiderRiskTerminal *terminal, CancelOrderRequest *req)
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
