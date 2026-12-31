#ifndef RAIDER_CORE_H
#define RAIDER_CORE_H

#include "../base/include/core.h"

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

////////////////////////////////
//~ gab : messages :: zero is initialization

struct Tick
{
	TimestampNs  timestamp_ns;
	InstrumentId instrument_id;
	Price bid_scaled;
	Price ask_scaled;
	Price last_scaled;
};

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

////////////////////////////////
//~ gab : fixed-point math

bool notional_from_price_qty(Price price, Quantity qty, Notional *notional_out);

#endif // RAIDER_CORE_H
