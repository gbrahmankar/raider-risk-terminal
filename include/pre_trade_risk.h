#ifndef RAIDER_PRE_TRADE_RISK_H
#define RAIDER_PRE_TRADE_RISK_H

#include "core.h"
#include "../base/include/arena.h"
#include "../base/include/hash_table.h"
#include "../base/include/string.h"

////////////////////////////////
//~ gab : reject reasons :: one table, enum + strings generated from it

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

////////////////////////////////
//~ gab : state :: zero is initialization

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

String8      string_from_reject_reason(RejectReason reason);
bool         tracked_order_is_working(TrackedOrder *order);
RiskDecision risk_decision(OrderId order_id, RejectReason reason);
bool         risk_decision_is_accepted(RiskDecision decision);
bool         price_passes_tick_size(Price price, Price tick_size);
Price        benchmark_price_from_instrument(InstrumentState *inst);
bool         price_passes_collar(Price order_price, InstrumentState *inst);

////////////////////////////////
//~ gab : terminal

RaiderRiskTerminal* raider_risk_terminal_alloc(void);
void                raider_risk_terminal_release(RaiderRiskTerminal *terminal);

InstrumentState* risk_instrument_from_id(RaiderRiskTerminal *terminal, InstrumentId id);
AccountLimits*   risk_account_from_id(RaiderRiskTerminal *terminal, AccountId id);
TrackedOrder*    risk_order_from_id(RaiderRiskTerminal *terminal, OrderId id);

void risk_upsert_instrument(RaiderRiskTerminal *terminal, InstrumentState *inst);
void risk_upsert_account(RaiderRiskTerminal *terminal, AccountLimits *acct);
void risk_on_market_tick(RaiderRiskTerminal *terminal, InstrumentId id, Price last_price);
void risk_on_fill(RaiderRiskTerminal *terminal, OrderId order_id, Quantity fill_qty);

RejectReason risk_check_order_economics(RaiderRiskTerminal *terminal, AccountId account_id, InstrumentId instrument_id, OrderType type, Price price, Quantity total_qty, Quantity leaves_qty);
RiskDecision risk_validate_new(RaiderRiskTerminal *terminal, Order *order);
RiskDecision risk_validate_modify(RaiderRiskTerminal *terminal, ModifyOrderRequest *req);
RiskDecision risk_validate_cancel(RaiderRiskTerminal *terminal, CancelOrderRequest *req);

#endif // RAIDER_PRE_TRADE_RISK_H
