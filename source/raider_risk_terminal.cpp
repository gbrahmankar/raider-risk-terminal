#include "../base/include/arena.h"
#include "../base/include/hash_table.h"

#include "../include/core.h"
#include "../include/pre_trade_risk.h"
#include "../include/raider_risk_terminal.h"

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

////////////////////////////////
//~ gab : state lookups + updates

void raider_risk_terminal_parse_instruments(RaiderRiskTerminal *terminal, String8 path)
{
	String8 instrument_blob = data_from_file_path(terminal->arena, path);

	u8 splits[] = { '\n' };
	String8List instrument_list = str8_split(terminal->arena, instrument_blob,
		splits, ArrayCount(splits), (StringSplitFlags)0);

	for (String8Node *instrument_node = instrument_list.first; instrument_node; instrument_node = instrument_node->next)
	{
		String8 instrument_string = str8_skip_chop_whitespace(instrument_node->string);
		if ((char)instrument_string.data[0] == '#')
		{
			continue;
		}

		u8 splits[] = { ',' };
		String8List instrument_field_list = str8_split(terminal->arena, instrument_string,
			splits, ArrayCount(splits), (StringSplitFlags)0);
		String8Array instrument_field_array = str8_array_from_list(terminal->arena, &instrument_field_list);

		InstrumentState inst = {};
		for (u8 i = 0; i < instrument_field_array.count; i++)
		{
			String8 instrument_field = str8_skip_chop_whitespace(instrument_field_array.v[i]);
			switch (i)
			{
				case 0 :
				{
					// 0 instrument_id,
					inst.instrument_id = u32_from_str8(instrument_field, 10);
					break;
				}
				case 1 :
				{
					// 1 last_trade_price,
					inst.last_trade_price = i64_from_str8(instrument_field, 10);
					break;
				}
				case 2 :
				{
					// 2 reference_price,
					inst.reference_price = i64_from_str8(instrument_field, 10);
					break;
				}
				case 3 :
				{
					// 3 tick_size,
					inst.tick_size = i64_from_str8(instrument_field, 10);
					break;
				}
				case 4 :
				{
					// 4 max_order_qty,
					inst.max_order_qty = i64_from_str8(instrument_field, 10);
					break;
				}
				case 5 :
				{
					// 5 max_order_notional,
					inst.max_order_notional = i64_from_str8(instrument_field, 10);
					break;
				}
				case 6 :
				{
					// 6 collar_bps,
					inst.collar_bps = u32_from_str8(instrument_field, 10);
					break;
				}
				case 7 :
				{
					// 7 is_halted
					if (str8_match_lit("0", instrument_field, (StringMatchFlags)0))
					{
						inst.is_halted = false;
					}
					else
					{
						inst.is_halted = true;
					}
					break;
				}
				default :
				{
					// assert;
				}
			}
		}

		raider_risk_terminal_upsert_instrument(terminal, &inst);
	}
}

void raider_risk_terminal_parse_messages(RaiderRiskTerminal *terminal, String8 path)
{
	String8 message_blob = data_from_file_path(terminal->arena, path);

	u8 splits[] = { '\n' };
	String8List message_list = str8_split(terminal->arena, message_blob,
		splits, ArrayCount(splits), (StringSplitFlags)0);

	for (String8Node *message_node = message_list.first; message_node; message_node = message_node->next)
	{
		String8 message_string = str8_skip_chop_whitespace(message_node->string);
		if ((char)message_string.data[0] == '#')
		{
			continue;
		}

		u8 splits[] = { ',' };
		String8List message_field_list = str8_split(terminal->arena, message_string,
			splits, ArrayCount(splits), (StringSplitFlags)0);
		String8Array message_field_array = str8_array_from_list(terminal->arena, &message_field_list);

		u64 message_timestamp_ns = u64_from_str8(str8_skip_chop_whitespace(message_field_array.v[0]), 10);

		String8 message_type = str8_skip_chop_whitespace(message_field_array.v[1]);
		if (str8_match_lit("ORDER", message_type, (StringMatchFlags)0))
		{
			Order order_info;
			order_info.timestamp_ns = message_timestamp_ns;
			order_info.order_id = u64_from_str8(str8_skip_chop_whitespace(message_field_array.v[2]), 10);
			order_info.account_id = u32_from_str8(str8_skip_chop_whitespace(message_field_array.v[3]), 10);
			order_info.instrument_id = u32_from_str8(str8_skip_chop_whitespace(message_field_array.v[4]), 10);
			order_info.quantity = i64_from_str8(str8_skip_chop_whitespace(message_field_array.v[6]), 10);
			order_info.price = i64_from_str8(str8_skip_chop_whitespace(message_field_array.v[7]), 10);

			if (str8_match_lit("BUY", str8_skip_chop_whitespace(message_field_array.v[5]), (StringMatchFlags)0))
			{
				order_info.side = Side_Buy;
			}
			else
			{
				order_info.side = Side_Sell;
			}

			printf("ORDER MESSAGE\n");
		}
		else if (str8_match_lit("TICK", message_type, (StringMatchFlags)0))
		{
			Tick tick_info;
			tick_info.timestamp_ns = message_timestamp_ns;
			tick_info.instrument_id = u32_from_str8(str8_skip_chop_whitespace(message_field_array.v[2]), 10);
			tick_info.bid_scaled = i64_from_str8(str8_skip_chop_whitespace(message_field_array.v[3]), 10);
			tick_info.ask_scaled = i64_from_str8(str8_skip_chop_whitespace(message_field_array.v[4]), 10);
			tick_info.last_scaled = i64_from_str8(str8_skip_chop_whitespace(message_field_array.v[5]), 10);
			printf("TICK MESSAGE\n");
		}
	}
}

InstrumentState* raider_risk_terminal_instrument_from_id(RaiderRiskTerminal *terminal, InstrumentId id)
{
	return (InstrumentState *)hash_table_search_u64_raw(terminal->instrument_from_id, (u64)id);
}

AccountLimits* raider_risk_terminal_account_from_id(RaiderRiskTerminal *terminal, AccountId id)
{
	return (AccountLimits *)hash_table_search_u64_raw(terminal->account_from_id, (u64)id);
}

TrackedOrder* raider_risk_terminal_order_from_id(RaiderRiskTerminal *terminal, OrderId id)
{
	return (TrackedOrder *)hash_table_search_u64_raw(terminal->order_from_id, id);
}

void raider_risk_terminal_upsert_instrument(RaiderRiskTerminal *terminal, InstrumentState *inst)
{
	InstrumentState *slot = raider_risk_terminal_instrument_from_id(terminal, inst->instrument_id);
	if (slot == nullptr)
	{
		slot = push_array(terminal->arena, InstrumentState, 1);
		hash_table_push_u64_raw(terminal->arena, terminal->instrument_from_id, (u64)inst->instrument_id, slot);
	}

	*slot = *inst;
}

void raider_risk_terminal_upsert_account(RaiderRiskTerminal *terminal, AccountLimits *acct)
{
	AccountLimits *slot = raider_risk_terminal_account_from_id(terminal, acct->account_id);
	if (slot == nullptr)
	{
		slot = push_array(terminal->arena, AccountLimits, 1);
		hash_table_push_u64_raw(terminal->arena, terminal->account_from_id, (u64)acct->account_id, slot);
	}

	*slot = *acct;
}

void raider_risk_terminal_on_market_tick(RaiderRiskTerminal *terminal, InstrumentId id, Price last_price)
{
	InstrumentState *inst = raider_risk_terminal_instrument_from_id(terminal, id);
	if (inst != nullptr && last_price > 0)
	{
		inst->last_trade_price = last_price;
	}
}

//- gab : simulated execution callback :: lets us test partial fills before modify/cancel
void raider_risk_terminal_on_fill(RaiderRiskTerminal *terminal, OrderId order_id, Quantity fill_qty)
{
	TrackedOrder *order = raider_risk_terminal_order_from_id(terminal, order_id);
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

////////////////////////////////
//~ gab : order flow

//- gab : 1. validate + register a new order
RiskDecision raider_risk_terminal_validate_new(RaiderRiskTerminal *terminal, Order *order)
{
	RejectReason reason = RejectReason_None;
	if (raider_risk_terminal_order_from_id(terminal, order->order_id) != nullptr)
	{
		reason = RejectReason_DuplicateOrderId;
	}
	else
	{
		InstrumentState *inst = raider_risk_terminal_instrument_from_id(terminal, order->instrument_id);
		AccountLimits   *acct = raider_risk_terminal_account_from_id(terminal, order->account_id);
		reason = pre_trade_risk_check_order_economics(inst, acct, order->type, order->price, order->quantity, order->quantity);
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

	return pre_trade_risk_decision(order->order_id, reason);
}

//- gab : 2. validate + apply a modify (replace)
RiskDecision raider_risk_terminal_validate_modify(RaiderRiskTerminal *terminal, ModifyOrderRequest *req)
{
	RejectReason  reason   = RejectReason_None;
	TrackedOrder *existing = raider_risk_terminal_order_from_id(terminal, req->order_id);

	if (existing == nullptr)
	{
		reason = RejectReason_UnknownOrder;
	}
	else if (!tracked_order_is_working(existing))
	{
		reason = RejectReason_OrderNotActive;
	}
	else if (existing->account_id != req->account_id)
	{
		reason = RejectReason_AccountMismatch;
	}
	else if (req->new_quantity <= existing->filled_qty)
	{
		reason = RejectReason_InvalidModifyQty;
	}
	else
	{
		Quantity         new_leaves_qty = req->new_quantity - existing->filled_qty;
		InstrumentState *inst           = raider_risk_terminal_instrument_from_id(terminal, existing->instrument_id);
		AccountLimits   *acct           = raider_risk_terminal_account_from_id(terminal, existing->account_id);
		reason = pre_trade_risk_check_order_economics(inst, acct, existing->type, req->new_price, req->new_quantity, new_leaves_qty);
	}

	if (reason == RejectReason_None)
	{
		existing->price     = req->new_price;
		existing->total_qty = req->new_quantity;
	}

	return pre_trade_risk_decision(req->order_id, reason);
}

//- gab : 3. validate + apply a cancel :: risk-reducing, so no halt/collar checks
RiskDecision raider_risk_terminal_validate_cancel(RaiderRiskTerminal *terminal, CancelOrderRequest *req)
{
	RejectReason  reason   = RejectReason_None;
	TrackedOrder *existing = raider_risk_terminal_order_from_id(terminal, req->order_id);

	if (existing == nullptr)
	{
		reason = RejectReason_UnknownOrder;
	}
	else if (!tracked_order_is_working(existing))
	{
		reason = RejectReason_OrderNotActive;
	}
	else if (existing->account_id != req->account_id)
	{
		reason = RejectReason_AccountMismatch;
	}

	if (reason == RejectReason_None)
	{
		existing->status = OrderStatus_Canceled;
	}

	return pre_trade_risk_decision(req->order_id, reason);
}
