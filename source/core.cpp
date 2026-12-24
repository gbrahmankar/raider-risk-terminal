#include "../include/core.h"

////////////////////////////////
//~ gab : fixed-point math

//- gab : is price * qty in i64 range ?
//  a neat small trick found online. love it ! :D
//  i don't need to go in the 128-bit range. min and max i64 suffices.
//	price and qty can both be negative.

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