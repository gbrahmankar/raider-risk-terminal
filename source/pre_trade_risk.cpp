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

RiskDecision pre_trade_risk_decision(OrderId order_id, RejectReason reason)
{
	RiskDecision result = { order_id, reason };
	return result;
}

bool pre_trade_risk_decision_is_accepted(RiskDecision decision)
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
//~ gab : order economics

//- gab : shared checks for new + modify :: notional is checked on leaves_qty. inst / acct may be null (unknown ids)
RejectReason pre_trade_risk_check_order_economics(InstrumentState *inst, AccountLimits *acct, OrderType type, Price price, Quantity total_qty, Quantity leaves_qty)
{
	RejectReason reason          = RejectReason_None;
	Price        effective_price = 0;
	Notional     leaves_notional = 0;

	if (total_qty <= 0 || leaves_qty <= 0)
	{
		reason = RejectReason_InvalidQuantity;
	}
	else if (type == OrderType_Limit && price <= 0)
	{
		reason = RejectReason_InvalidPrice;
	}
	else if (inst == nullptr)
	{
		reason = RejectReason_UnknownInstrument;
	}
	else if (acct == nullptr)
	{
		reason = RejectReason_UnknownAccount;
	}
	else if (inst->is_halted)
	{
		reason = RejectReason_SymbolHalted;
	}
	else if (acct->is_suspended)
	{
		reason = RejectReason_AccountSuspended;
	}
	else if (type == OrderType_Limit && !price_passes_tick_size(price, inst->tick_size))
	{
		reason = RejectReason_InvalidTickSize;
	}
	else if (total_qty > inst->max_order_qty)
	{
		reason = RejectReason_MaxOrderQtyExceeded;
	}
	else
	{
		effective_price = (type == OrderType_Limit) ? price : benchmark_price_from_instrument(inst);
		if (effective_price <= 0)
		{
			reason = RejectReason_InvalidPrice;
		}
		else if (!notional_from_price_qty(effective_price, leaves_qty, &leaves_notional))
		{
			reason = RejectReason_NotionalOverflow;
		}
		else if (leaves_notional > inst->max_order_notional || leaves_notional > acct->max_single_order_notional)
		{
			reason = RejectReason_MaxNotionalExceeded;
		}
		else if (type == OrderType_Limit && !price_passes_collar(price, inst))
		{
			reason = RejectReason_PriceCollarBreached;
		}
	}

	return reason;
}
