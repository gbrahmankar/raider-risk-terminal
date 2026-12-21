#include "../include/core.h"

////////////////////////////////
//~ gab : safe casts

u16 safe_cast_u16(u32 x)
{
	AssertAlways(x <= max_u16);
	u16 result = (u16)x;

	return result;
}

u32 safe_cast_u32(u64 x)
{
	AssertAlways(x <= max_u32);
	u32 result = (u32)x;

	return result;
}

i32 safe_cast_i32(i64 x)
{
	AssertAlways(x <= max_i32);
	i32 result = (i32)x;

	return result;
}

////////////////////////////////
//~ gab : text 2D coordinate/range functions

TxtPt txt_pt(i64 line, i64 column)
{
	TxtPt p = { 0 };
	p.line = line;
	p.column = column;
	return p;
}

bool txt_pt_match(TxtPt a, TxtPt b)
{
	return a.line == b.line && a.column == b.column;
}

bool txt_pt_less_than(TxtPt a, TxtPt b)
{
	bool result = 0;
	if (a.line < b.line)
	{
		result = 1;
	}
	else if (a.line == b.line)
	{
		result = a.column < b.column;
	}

	return result;
}

TxtPt txt_pt_min(TxtPt a, TxtPt b)
{
	TxtPt result = b;
	if (txt_pt_less_than(a, b))
	{
		result = a;
	}

 	return result;
}

TxtPt txt_pt_max(TxtPt a, TxtPt b)
{
	TxtPt result = a;
	if (txt_pt_less_than(a, b))
	{
		result = b;
	}

	return result;
}

TxtRng txt_rng(TxtPt min, TxtPt max)
{
	TxtRng range = {0};
	if (txt_pt_less_than(min, max))
	{
		range.min = min;
		range.max = max;
	}
	else
	{
		range.min = max;
		range.max = min;
	}

	return range;
}

TxtRng txt_rng_intersect(TxtRng a, TxtRng b)
{
	TxtRng result = { 0 };
	result.min = txt_pt_max(a.min, b.min);
	result.max = txt_pt_min(a.max, b.max);
	if (txt_pt_less_than(result.max, result.min))
	{
		MemoryZeroStruct(&result);
	}

	return result;
}

TxtRng txt_rng_union(TxtRng a, TxtRng b)
{
	TxtRng result = { 0 };
	result.min = txt_pt_min(a.min, b.min);
	result.max = txt_pt_max(a.max, b.max);
	return result;
}

bool txt_rng_contains(TxtRng r, TxtPt pt)
{
  bool result = ((txt_pt_less_than(r.min, pt) || txt_pt_match(r.min, pt)) &&
                txt_pt_less_than(pt, r.max));
  return result;
}

////////////////////////////////
//~ gab : time functions

DenseTime dense_time_from_date_time(DateTime date_time)
{
	DenseTime result = 0;
	result += date_time.year;
	result *= 12;
	result += date_time.mon;
	result *= 31;
	result += date_time.day;
	result *= 24;
	result += date_time.hour;
	result *= 60;
	result += date_time.min;
	result *= 61;
	result += date_time.sec;
	result *= 1000;
	result += date_time.msec;

	return(result);
}

DateTime date_time_from_dense_time(DenseTime time)
{
	DateTime result = {0};
	result.msec = time%1000;
	time /= 1000;
	result.sec  = time%61;
	time /= 61;
	result.min  = time%60;
	time /= 60;
	result.hour = time%24;
	time /= 24;
	result.day  = time%31;
	time /= 31;
	result.mon  = time%12;
	time /= 12;
	Assert(time <= max_u32);
	result.year = (u32)time;

	return result;
}

DateTime date_time_from_micro_seconds(u64 time)
{
	DateTime result = {0};
	result.micro_sec = time%1000;
	time /= 1000;
	result.msec = time%1000;
	time /= 1000;
	result.sec = time%60;
	time /= 60;
	result.min = time%60;
	time /= 60;
	result.hour = time%24;
	time /= 24;
	result.day = time%31;
	time /= 31;
	result.mon = time%12;
	time /= 12;
	Assert(time <= max_u32);
	result.year = (u32)time;
	return result;
}