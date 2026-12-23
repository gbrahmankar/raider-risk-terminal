#include "../include/core.h"

////////////////////////////////
//~ gab : fixed-point math

//- gab : price * qty without 128-bit ints :: false on i64 overflow
bool notional_from_price_qty(Price price, Quantity qty, Notional *notional_out)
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
