#ifndef RAIDER_RISK_TERMINAL_H
#define RAIDER_RISK_TERMINAL_H

#include "core.h"
#include "pre_trade_risk.h"

#include "../base/include/arena.h"
#include "../base/include/hash_table.h"

////////////////////////////////
//~ gab : terminal :: owns all state; main talks to this

struct RaiderRiskTerminal
{
	Arena     *arena;
	HashTable *instrument_from_id;
	HashTable *account_from_id;
	HashTable *order_from_id;
};

RaiderRiskTerminal* raider_risk_terminal_alloc(void);
void                raider_risk_terminal_release(RaiderRiskTerminal *terminal);

////////////////////////////////
//~ gab : state lookups + updates

void raider_risk_terminal_parse_instruments(RaiderRiskTerminal *terminal, String8 path);
void raider_risk_terminal_parse_messages(RaiderRiskTerminal *terminal, String8 path);

InstrumentState* raider_risk_terminal_instrument_from_id(RaiderRiskTerminal *terminal, InstrumentId id);
AccountLimits*   raider_risk_terminal_account_from_id(RaiderRiskTerminal *terminal, AccountId id);
TrackedOrder*    raider_risk_terminal_order_from_id(RaiderRiskTerminal *terminal, OrderId id);

void raider_risk_terminal_upsert_instrument(RaiderRiskTerminal *terminal, InstrumentState *inst);
void raider_risk_terminal_upsert_account(RaiderRiskTerminal *terminal, AccountLimits *acct);
void raider_risk_terminal_on_market_tick(RaiderRiskTerminal *terminal, InstrumentId id, Price last_price);
void raider_risk_terminal_on_fill(RaiderRiskTerminal *terminal, OrderId order_id, Quantity fill_qty);

////////////////////////////////
//~ gab : order flow :: runs pre_trade_risk checks, then applies the result

RiskDecision raider_risk_terminal_validate_new(RaiderRiskTerminal *terminal, Order *order);
RiskDecision raider_risk_terminal_validate_modify(RaiderRiskTerminal *terminal, ModifyOrderRequest *req);
RiskDecision raider_risk_terminal_validate_cancel(RaiderRiskTerminal *terminal, CancelOrderRequest *req);

#endif // RAIDER_RISK_TERMINAL_H