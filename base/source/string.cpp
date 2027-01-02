#include <stdarg.h>
#include <stdio.h>

#include "../include/arena.h"
#include "../include/math.h"
#include "../include/string.h"
#include "../include/thread_context.h"

////////////////////////////////
//~ String <-> Integer Tables

global u8 integer_symbols[16] =
{
  '0','1','2','3','4','5','6','7','8','9','A','B','C','D','E','F',
};

// Includes reverses for uppercase and lowercase hex.
global u8 integer_symbol_reverse[128] =
{
 	0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
	0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
	0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
	0x00,0x01,0x02,0x03,0x04,0x05,0x06,0x07,0x08,0x09,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
	0xFF,0x0A,0x0B,0x0C,0x0D,0x0E,0x0F,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
	0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
	0xFF,0x0A,0x0B,0x0C,0x0D,0x0E,0x0F,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
	0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
};

bool char_is_whitespace(u8 c)
{
	return (c == ' ' || c == '\n' || c == '\t' || c == '\r' || c == '\f' || c == '\v');
}

bool char_is_lower(u8 c)
{
	return ('a' <= c && c <= 'z');
}

bool char_is_upper(u8 c)
{
	return ('A' <= c && c <= 'Z');
}

bool char_is_slash(u8 c)
{
	return (c == '/' || c == '\\');
}

bool char_is_digit(u8 c, u32 base)
{
	bool result = false;
	if (0 < base && base <= 16)
	{
		u8 val = integer_symbol_reverse[c];
		if (val < base)
		{
			result = true;
		}
	}

	return result;
}

bool char_is_alpha(u8 c)
{
	return (char_is_upper(c) || char_is_lower(c));
}

u8 lower_from_char(u8 c)
{
	if (char_is_upper(c))
	{
		c += ('a' - 'A');
	}

	return c;
}

u8 upper_from_char(u8 c)
{
	if (char_is_lower(c))
	{
		c += ('A' - 'a');
	}

	return c;
}

u8 correct_slash_from_char(u8 c)
{
	if (char_is_slash(c))
	{
		c = '/';
	}

	return c;
}

u64 cstr8_length(u8* c_str)
{
	u8* p = c_str;
	for (; *p != 0; p += 1);
	return (p - c_str);
}

String8 str8(u8* str, u32 size)
{
	return { str, size };
}

String8 str8_cstring(const char* c_str)
{
	String8 result = { (u8*)c_str, (u32)cstr8_length((u8*)c_str) };
	return result;
}

String8 str8_range(u8* first, u8* one_past_last)
{
	return { first, (u32)(one_past_last - first) };
}

String8 str8_zero()
{
	return { nullptr, 0 };
}

String8 str8_cstring_capped(const char* c_str, const char* cap)
{
	char* it = (char*)c_str;

	for (; it < cap && it != nullptr; it += 1);
	u32 size = (u32)(it - (char *)c_str);
	return str8((u8*)c_str, size);
}

String8 backslashed_from_str8(Arena* arena, String8 string)
{
	string = push_str8_copy(arena, string);
	for(u64 idx = 0; idx < string.length; idx += 1)
	{
		string.data[idx] = char_is_slash(string.data[idx]) ? '\\' : string.data[idx];
	}

	return string;
}

bool str8_match(String8 a, String8 b, StringMatchFlags flags)
{
	bool result = false;
	if (a.length == b.length && flags == 0)
	{
		result = MemoryMatch(a.data, b.data, b.length);
	}
	else if (a.length == b.length || (flags & StringMatchFlag_RightSideSloppy))
	{
		bool case_insensitive  = (flags & StringMatchFlag_CaseInsensitive);
		bool slash_insensitive = (flags & StringMatchFlag_SlashInsensitive);

		u64 size = Min(a.length, b.length);
		result = true;
		for (u64 i = 0; i < size; i += 1)
		{
			u8 at = a.data[i];
			u8 bt = b.data[i];
			if (case_insensitive)
			{
				at = upper_from_char(at);
				bt = upper_from_char(bt);
			}

			if (slash_insensitive)
			{
				at = correct_slash_from_char(at);
				bt = correct_slash_from_char(bt);
			}

			if (at != bt)
			{
				result = false;
				break;
			}
		}
	}

	return result;
}

bool str8_char_match(u8 a, u8 b, StringMatchFlags flags)
{
	u8 at = a;
	u8 bt = b;

	if (flags & StringMatchFlag_CaseInsensitive)
	{
		at = upper_from_char(at);
		bt = upper_from_char(bt);
	}

	if (flags & StringMatchFlag_SlashInsensitive)
	{
		if (at == '\\') { at = '/'; }
		if (bt == '\\') { bt = '/'; }
	}

	return (at == bt);
}

bool str8_match_wildcard(String8 string, String8 pattern, StringMatchFlags flags)
{
	bool matched = 0;

	u64 pattern_cursor = 0;
	u64 string_cursor  = 0;

	u64 pattern_start = max_u64;
	u64 string_start  = 0;

	for (;;)
	{
		if (pattern_cursor == pattern.length)
		{
			if (string_cursor == string.length || (flags & StringMatchFlag_RightSideSloppy))
			{
				matched = 1;
				break;
			}
		}

		if (string_cursor == string.length)
		{
			while (pattern_cursor < pattern.length && pattern.data[pattern_cursor] == '*')
			{
				pattern_cursor += 1;
			}

			matched = (pattern_cursor == pattern.length);
			break;
		}

		if (pattern_cursor < pattern.length && pattern.data[pattern_cursor] == '*')
		{
			pattern_start = pattern_cursor;
			string_start = string_cursor;
			pattern_cursor += 1;

			continue;
		}


		if (pattern_cursor < pattern.length &&
			(pattern.data[pattern_cursor] == '?' || str8_char_match(string.data[string_cursor], pattern.data[pattern_cursor], flags)))
		{
			string_cursor  += 1;
			pattern_cursor += 1;

			continue;
		}

		if (pattern_start != max_u64)
		{
			pattern_cursor = pattern_start + 1;
			string_start += 1;
			string_cursor = string_start;

			continue;
		}

		break;
	}

	return matched;
}

u64 str8_find_needle(String8 string, u64 start_pos, String8 needle, StringMatchFlags flags)
{
	u8 *p = string.data + start_pos;
  	u64 stop_offset = Max(string.length + 1, needle.length) - needle.length;
  	u8 *stop_p = string.data + stop_offset;
	if (needle.length > 0)
	{
		u8 *string_opl = string.data + string.length;
		String8 needle_tail = str8_skip(needle, 1);
		StringMatchFlags adjusted_flags = (StringMatchFlags)(flags | StringMatchFlag_RightSideSloppy);
		u8 needle_first_char_adjusted = needle.data[0];
		if (adjusted_flags & StringMatchFlag_CaseInsensitive)
		{
			needle_first_char_adjusted = upper_from_char(needle_first_char_adjusted);
		}

		for (;p < stop_p; p += 1)
		{
			u8 haystack_char_adjusted = *p;
			if (adjusted_flags & StringMatchFlag_CaseInsensitive)
			{
				haystack_char_adjusted = upper_from_char(haystack_char_adjusted);
			}

			if (haystack_char_adjusted == needle_first_char_adjusted)
			{
				if (str8_match(str8_range(p + 1, string_opl), needle_tail, adjusted_flags))
				{
					break;
				}
			}
		}
	}

	u64 result = string.length;
	if (p < stop_p)
	{
		result = (u64)(p - string.data);
	}

	return result;
}

u64 str8_find_needle_reverse(String8 string, u64 start_pos, String8 needle, StringMatchFlags flags)
{
	u64 result = 0;
	for (i64 i = string.length - start_pos - needle.length; i >= 0; --i)
	{
		String8 haystack = str8_substr(string, rng_1u64(i, i + needle.length));
		if (str8_match(haystack, needle, flags))
		{
			result = (u64)i + needle.length;
			break;
		}
	}

	return result;
}

bool str8_is_before(String8 a, String8 b)
{
	bool result = 0;
	{
		u64 common_size = Min(a.length, b.length);
		for (u64 off = 0; off < common_size; off += 1)
		{
			if (a.data[off] < b.data[off])
			{
				result = 1;
				break;
			}
			else if(a.data[off] > b.data[off])
			{
				result = 0;
				break;
			}
			else if(off+1 == common_size)
			{
				result = (a.data < b.data);
			}
		}
	}

	return result;
}

String8 str8_substr(String8 str, Rng1u64 range)
{
	range.min = ClampTop(range.min, str.length);
	range.max = ClampTop(range.max, str.length);
	str.data += range.min;
	str.length = (u32)dim_1u64(range);
	return str;
}

String8 str8_prefix(String8 str, u64 size)
{
	str.length = ClampTop(size, str.length);
	return str;
}

String8 str8_skip(String8 str, u64 amt)
{
	amt = ClampTop(amt, str.length);
	str.data += amt;
	str.length -= amt;
	return str;
}

String8 str8_postfix(String8 str, u64 size)
{
	size = ClampTop(size, str.length);
	str.data = (str.data + str.length) - size;
	str.length = size;
	return str;
}

String8 push_str8_cat(Arena* arena, String8 s1, String8 s2)
{
	String8 str;
	str.length = s1.length + s2.length;
	str.data = push_array_no_zero(arena, u8, str.length + 1);
	MemoryCopy(str.data, s1.data, s1.length);
	MemoryCopy(str.data + s1.length, s2.data, s2.length);
	str.data[str.length] = 0;

	return str;
}

String8 push_str8_copy(Arena* arena, String8 s)
{
	String8 str;
	str.length = s.length;
	str.data = push_array_no_zero(arena, u8, str.length + 1);
	MemoryCopy(str.data, s.data, s.length);
	str.data[str.length] = 0;
	return str;
}

String8 push_str8fv(Arena* arena, const char* fmt, va_list args)
{
	va_list args2;
	va_copy(args2, args);
	u32 needed_bytes = vsnprintf(0, 0, fmt, args) + 1;
	String8 result = { 0 };
	result.data = push_array_no_zero(arena, u8, needed_bytes);
	result.length = vsnprintf((char*)result.data, needed_bytes, fmt, args2);
	result.data[result.length] = 0;
	va_end(args2);
	return(result);
}

String8 push_str8f(Arena* arena, const char *fmt, ...)
{
	va_list args;
	va_start(args, fmt);
	String8 result = push_str8fv(arena, fmt, args);
	va_end(args);
	return result;
}

String8 push_cstr(Arena* arena, String8 str)
{
	u64 buffer_size = str.length + 1;
	u8* buffer = push_array_no_zero(arena, u8, buffer_size);
	MemoryCopy(buffer, str.data, str.length);
	buffer[str.length] = 0;

	String8 result = str8(buffer, buffer_size);
	return result;
}

i64 sign_from_str8(String8 string, String8* string_tail)
{
	u64 neg_count = 0;
	u64 i = 0;
	for (; i < string.length; i += 1)
	{
	    if (string.data[i] == '-')
	    {
			neg_count += 1;
	    }
	    else if (string.data[i] != '+')
	    {
			break;
	    }
	}

  	*string_tail = str8_skip(string, i);

  	return (neg_count & 1) ? -1 : +1;
}

bool str8_is_integer(String8 string, u32 radix)
{
	bool result = 0;
    if (string.length > 0 && 1 < radix && radix <= 16)
    {
		result = 1;
		for (u64 i = 0; i < string.length; i += 1)
		{
			u8 c = string.data[i];
			if (!(c < 0x80) || integer_symbol_reverse[c] >= radix)
			{
				result = 0;
				break;
	        }
		}
	}

	return result;
}

u64 u64_from_str8(String8 string, u32 radix)
{
	u64 x = 0;
	if (1 < radix && radix <= 16)
	{
    	for (u64 i = 0; i < string.length; i += 1)
    	{
      		x *= radix;
      		x += integer_symbol_reverse[string.data[i] & 0x7F];
    	}
  	}

  	return x;
}

i64 i64_from_str8(String8 string, u32 radix)
{
	i64 sign = sign_from_str8(string, &string);
	i64 x = (i64)u64_from_str8(string, radix) * sign;

	return x;
}

u32 u32_from_str8(String8 string, u32 radix)
{
	u64 x64 = u64_from_str8(string, radix);
	u32 x32 = safe_cast_u32(x64);

	return x32;
}

i32 i32_from_str8(String8 string, u32 radix)
{
	i64 x64 = i64_from_str8(string, radix);
  	i32 x32 = safe_cast_i32(x64);

  	return x32;
}

bool try_u64_from_str8_c_rules(String8 string, u64* x)
{
	u64 radix;
	u64 prefix_size;
  	// hex
  	if (str8_match(str8_prefix(string, 2), str8_lit("0x"), StringMatchFlag_CaseInsensitive))
  	{
    	radix = 0x10;
    	prefix_size = 2;
  	}
  	// binary
  	else if (str8_match(str8_prefix(string, 2), str8_lit("0b"), StringMatchFlag_CaseInsensitive))
  	{
    	radix = 2;
    	prefix_size = 2;
  	}
  	// octal
  	else if (str8_match(str8_prefix(string, 1), str8_lit("0"), StringMatchFlag_CaseInsensitive) && string.length > 1)
  	{
    	radix = 010;
    	prefix_size = 1;
  	}
	// decimal
	else
	{
    	radix = 10;
    	prefix_size = 0;
  	}

	String8 integer = str8_skip(string, prefix_size);
	bool is_integer = str8_is_integer(integer, radix);
  	if (is_integer)
  	{
    	*x = u64_from_str8(integer, radix);
  	}

	return is_integer;
}

bool try_s64_from_str8_c_rules(String8 string, i64* x)
{
	String8 string_tail = { 0 };
	i64 sign = sign_from_str8(string, &string_tail);

	u64 x_u64 = 0;
	bool is_integer = try_u64_from_str8_c_rules(string_tail, &x_u64);
	*x = x_u64 * sign;

	return is_integer;
}

String8 str8_from_memory_size(Arena* arena, u64 size)
{
	String8 result;
	if (size < KB(1))
	{
		result = push_str8f(arena, "%llu Bytes", size);
	}
	else if (size < MB(1))
	{
		result = push_str8f(arena, "%llu.%02llu KiB", size / KB(1), ((size * 100) / KB(1)) % 100);
	}
	else if (size < GB(1))
	{
		result = push_str8f(arena, "%llu.%02llu MiB", size / MB(1), ((size * 100) / MB(1)) % 100);
	}
	else if (size < TB(1))
	{
		result = push_str8f(arena, "%llu.%02llu GiB", size / GB(1), ((size * 100) / GB(1)) % 100);
	}
	else
	{
		result = push_str8f(arena, "%llu.%02llu TiB", size / TB(1), ((size * 100) / TB(1)) % 100);
	}

	return result;
}

String8 str8_from_count(Arena* arena, u64 count)
{
	String8 result;

	if (count < 1 * 1000)
  	{
    	result = push_str8f(arena, "%llu", count);
  	}
  	else if (count < 1000000)
  	{
    	u64 frac = ((count * 100) / 1000) % 100;
    	if (frac > 0)
    	{
      		result = push_str8f(arena, "%llu.%02lluK", count / 1000, frac);
    	}
    	else
    	{
      		result = push_str8f(arena, "%lluK", count / 1000);
    	}
  	}
  	else if (count < 1000000000)
  	{
    	u64 frac = ((count * 100) / 1000000) % 100;
    	if (frac > 0)
    	{
      		result = push_str8f(arena, "%llu.%02lluM", count / 1000000, frac);
    	}
    	else
    	{
      		result = push_str8f(arena, "%lluM", count / 1000000);
    	}
  	}
  	else
  	{
    	u64 frac = ((count * 100) * 1000000000) % 100;
    	if (frac > 0)
    	{
      		result = push_str8f(arena, "%llu.%02lluB", count / 1000000000, frac);
    	}
    	else
    	{
      		result = push_str8f(arena, "%lluB", count / 1000000000, frac);
    	}
  	}

	return result;
}

String8 str8_from_bits_u32(Arena* arena, u32 x)
{
	u8 c0 = 'a' + ((x >> 28) & 0xf);
	u8 c1 = 'a' + ((x >> 24) & 0xf);
	u8 c2 = 'a' + ((x >> 20) & 0xf);
	u8 c3 = 'a' + ((x >> 16) & 0xf);
	u8 c4 = 'a' + ((x >> 12) & 0xf);
	u8 c5 = 'a' + ((x >>  8) & 0xf);
	u8 c6 = 'a' + ((x >>  4) & 0xf);
	u8 c7 = 'a' + ((x >>  0) & 0xf);
	String8 result = push_str8f(arena, "%c%c%c%c%c%c%c%c", c0, c1, c2, c3, c4, c5, c6, c7);

	return result;
}

String8 str8_from_bits_u64(Arena* arena, u64 x)
{
	u8 c0 = 'a' + ((x >> 60) & 0xf);
	u8 c1 = 'a' + ((x >> 56) & 0xf);
	u8 c2 = 'a' + ((x >> 52) & 0xf);
	u8 c3 = 'a' + ((x >> 48) & 0xf);
	u8 c4 = 'a' + ((x >> 44) & 0xf);
	u8 c5 = 'a' + ((x >> 40) & 0xf);
	u8 c6 = 'a' + ((x >> 36) & 0xf);
	u8 c7 = 'a' + ((x >> 32) & 0xf);
	u8 c8 = 'a' + ((x >> 28) & 0xf);
	u8 c9 = 'a' + ((x >> 24) & 0xf);
	u8 ca = 'a' + ((x >> 20) & 0xf);
	u8 cb = 'a' + ((x >> 16) & 0xf);
	u8 cc = 'a' + ((x >> 12) & 0xf);
	u8 cd = 'a' + ((x >>  8) & 0xf);
	u8 ce = 'a' + ((x >>  4) & 0xf);
	u8 cf = 'a' + ((x >>  0) & 0xf);
	String8 result = push_str8f(arena,
	                          "%c%c%c%c%c%c%c%c%c%c%c%c%c%c%c%c",
	                          c0, c1, c2, c3, c4, c5, c6, c7, c8,
	                          c9, ca, cb, cc, cd, ce, cf);
	return result;
}

String8 str8_from_u64(Arena* arena, u64 unsigned_int64, u32 radix, u8 min_digits, u8 digit_group_separator)
{
	String8 result = { 0 };

	String8 prefix = { 0 };
    switch (radix)
    {
		case 16 :
		{
			prefix = str8_lit("0x");
			break;
		}
      	case 8 :
      	{
      		prefix = str8_lit("0o");
			break;
      	}
      	case 2 :
  		{
  			prefix = str8_lit("0b");
			break;
  		}
    }

    u8 digit_group_size = 3;
    switch (radix)
    {
		case 2 :
      	case 8 :
      	case 16 :
      	{
      		digit_group_size = 4;
			break;
      	}
    }

	u64 needed_leading_0s = 0;
	{
		u64 needed_digits = 1;
		{
			u64 u64_reduce = unsigned_int64;
			for (;;)
			{
				u64_reduce /= radix;
				if (u64_reduce == 0)
				{
					break;
				}

				needed_digits += 1;
			}
		}
		needed_leading_0s = (min_digits > needed_digits) ? min_digits - needed_digits : 0;

		u64 needed_separators = 0;
		if (digit_group_separator != 0)
		{
			needed_separators = (needed_digits + needed_leading_0s) / digit_group_size;
			if (needed_separators > 0 && ((needed_digits + needed_leading_0s) % digit_group_size == 0))
			{
				needed_separators -= 1;
			}
		}

		result.length = prefix.length + needed_leading_0s + needed_separators + needed_digits;
		result.data = push_array_no_zero(arena, u8, result.length + 1);
		result.data[result.length] = 0;
	}

	{
		u64 u64_reduce = unsigned_int64;
		u64 digits_until_separator = digit_group_size;
		for (u64 idx = 0; idx < result.length; idx += 1)
		{
			if (digits_until_separator == 0 && digit_group_separator != 0)
			{
				result.data[result.length - idx - 1] = digit_group_separator;
				digits_until_separator = digit_group_size + 1;
			}
			else
			{
				result.data[result.length - idx - 1] = lower_from_char(integer_symbols[u64_reduce % radix]);
				u64_reduce /= radix;
			}

			digits_until_separator -= 1;
		}

		for (u64 leading_0_idx = 0; leading_0_idx < needed_leading_0s; leading_0_idx += 1)
		{
			result.data[prefix.length + leading_0_idx] = '0';
		}
	}

	if (prefix.length != 0)
	{
		MemoryCopy(result.data, prefix.data, prefix.length);
	}

	return result;
}

f64 f64_from_str8(String8 string)
{
	if (string.length <= 0)
	{
		return 0.f;
	}

    f64 sign = +1.0;
    if (string.data[0] == '-')
    {
		sign = -1.0;
    }
    else if (string.data[0] == '+')
    {
		sign = +1.0;
    }

	f64 result = 0.f;
    u64 num_valid_chars = 0;
    char buffer[64];
    bool exp = 0;
    for (u64 idx = 0; idx < string.length && num_valid_chars < sizeof(buffer) - 1; idx += 1)
    {
		if(char_is_digit(string.data[idx], 10) ||
		string.data[idx] == '.' ||
		string.data[idx] == 'e' ||
		(exp && (string.data[idx] == '+' || string.data[idx] == '-')))
      {
			buffer[num_valid_chars] = string.data[idx];
			num_valid_chars += 1;
			exp = (string.data[idx] == 'e');
      }
    }

    buffer[num_valid_chars] = 0;

	return sign * atof(buffer);
}

String8Node* str8_list_push_node(String8List *list, String8Node *node)
{
	SLLQueuePush(list->first, list->last, node);
	list->node_count += 1;
	list->total_length += node->string.length;

	return node;
}

String8Node* str8_list_push_node_set_string(String8List *list, String8Node *node, String8 string)
{
	SLLQueuePush(list->first, list->last, node);
	list->node_count += 1;
	list->total_length += string.length;
	node->string = string;

	return node;
}

String8Node* str8_list_push_node_front(String8List *list, String8Node *node)
{
	SLLQueuePushFront(list->first, list->last, node);
	list->node_count += 1;
	list->total_length += node->string.length;

	return node;
}

String8Node* str8_list_push_node_front_set_string(String8List *list, String8Node *node, String8 string)
{
	SLLQueuePushFront(list->first, list->last, node);
	list->node_count += 1;
	list->total_length += string.length;
	node->string = string;

	return node;
}

String8Node* str8_list_push(Arena *arena, String8List *list, String8 string)
{
	String8Node *node = push_array_no_zero(arena, String8Node, 1);
	str8_list_push_node_set_string(list, node, string);

	return node;
}

String8Node* str8_list_push_front(Arena *arena, String8List *list, String8 string)
{
	String8Node *node = push_array_no_zero(arena, String8Node, 1);
	str8_list_push_node_front_set_string(list, node, string);

	return node;
}

void str8_list_concat_in_place(String8List *list, String8List *to_push)
{
	if (to_push->node_count != 0)
	{
		if (list->last)
		{
			list->node_count += to_push->node_count;
			list->total_length += to_push->total_length;
			list->last->next = to_push->first;
			list->last = to_push->last;
		}
		else
		{
			*list = *to_push;
		}

		MemoryZeroStruct(to_push);
  	}
}

String8Node* str8_list_push_aligner(Arena *arena, String8List *list, u64 min, u64 align)
{
	String8Node *node = push_array_no_zero(arena, String8Node, 1);
	u64 new_length = list->total_length + min;
	u64 increase_in_length = 0;
	if (align > 1)
	{
		Assert(((align - 1) & align) == 0);
		u64 mask = align - 1;
		new_length += mask;
		new_length &= ~mask;
		increase_in_length = new_length - list->total_length;
	}

	local_persist const u8 zeroes_buffer[64] = { 0 };
	Assert(increase_in_length <= ArrayCount(zeroes_buffer));
	SLLQueuePush(list->first, list->last, node);
	list->node_count += 1;
	list->total_length = new_length;
	node->string.data = (u8*)zeroes_buffer;
	node->string.length = increase_in_length;

	return node;
}

String8Node* str8_list_pushf(Arena *arena, String8List *list, char *fmt, ...)
{
	va_list args;
	va_start(args, fmt);
	String8 string = push_str8fv(arena, fmt, args);
	String8Node *result = str8_list_push(arena, list, string);
	va_end(args);

	return result;
}

String8Node* str8_list_push_frontf(Arena *arena, String8List *list, char *fmt, ...)
{
	va_list args;
	va_start(args, fmt);
	String8 string = push_str8fv(arena, fmt, args);
	String8Node *result = str8_list_push_front(arena, list, string);
	va_end(args);

	return result;
}

String8List  str8_list_copy(Arena *arena, String8List *list)
{
	String8List result = { 0 };
	for (String8Node *node = list->first; node != nullptr; node = node->next)
	{
		String8Node *new_node = push_array_no_zero(arena, String8Node, 1);
		String8 new_string = push_str8_copy(arena, node->string);
		str8_list_push_node_set_string(&result, new_node, new_string);
	}

	return result;
}

String8List str8_split(Arena *arena, String8 string, u8 *split_chars, u64 split_char_count, StringSplitFlags flags)
{
	String8List list = { 0 };

	bool keep_empties = (flags & StringSplitFlag_KeepEmpties);

	u8 *ptr = string.data;
	u8 *opl = string.data + string.length;
	while (ptr < opl)
	{
    	u8 *first = ptr;
    	for (;ptr < opl; ptr += 1)
		{
			u8 c = *ptr;
			bool is_split = 0;
			for (u64 i = 0; i < split_char_count; i += 1)
			{
				if (split_chars[i] == c)
				{
					is_split = 1;
					break;
				}
			}

			if (is_split)
			{
        		break;
      		}
    	}

		String8 string = str8_range(first, ptr);
		if (keep_empties || string.length > 0)
		{
			str8_list_push(arena, &list, string);
		}

		ptr += 1;
	}

	return list;
}

String8List str8_split_by_string_chars(Arena *arena, String8 string, String8 split_chars, StringSplitFlags flags)
{
	String8List list = str8_split(arena, string, split_chars.data, split_chars.length, flags);
	return list;
}

String8List str8_list_split_by_string_chars(Arena *arena, String8List list, String8 split_chars, StringSplitFlags flags)
{
	String8List result = { 0 };
	for (String8Node *node = list.first; node != nullptr; node = node->next)
	{
		String8List split = str8_split_by_string_chars(arena, node->string, split_chars, flags);
		str8_list_concat_in_place(&result, &split);
	}

	return result;
}

String8 str8_list_join(Arena *arena, String8List *list, StringJoin *optional_params)
{
	StringJoin join = { 0 };
	if (optional_params != 0)
	{
		MemoryCopyStruct(&join, optional_params);
	}

	u64 sep_count = 0;
	if (list->node_count > 0)
	{
		sep_count = list->node_count - 1;
	}

	String8 result;
	result.length = join.pre.length + join.post.length + sep_count*join.sep.length + list->total_length;
	u8 *ptr = result.data = push_array_no_zero(arena, u8, result.length + 1);

	MemoryCopy(ptr, join.pre.data, join.pre.length);
	ptr += join.pre.length;
	for (String8Node *node = list->first; node != nullptr; node = node->next)
	{
		MemoryCopy(ptr, node->string.data, node->string.length);
		ptr += node->string.length;
		if (node->next != nullptr)
		{
			MemoryCopy(ptr, join.sep.data, join.sep.length);
			ptr += join.sep.length;
		}
	}

	MemoryCopy(ptr, join.post.data, join.post.length);
	ptr += join.post.length;

	*ptr = 0;

	return result;
}

void str8_list_from_flags(Arena *arena, String8List *list, u32 flags, String8 *flag_string_table, u32 flag_string_count)
{
	for (u32 i = 0; i < flag_string_count; i += 1)
	{
		u32 flag = (1 << i);
		if (flags & flag)
		{
			str8_list_push(arena, list, flag_string_table[i]);
		}
	}
}

String8Array str8_array_from_list(Arena *arena, String8List *list)
{
	String8Array array;
	array.count = list->node_count;
	array.v = push_array_no_zero(arena, String8, array.count);

	u64 idx = 0;
	for (String8Node *n = list->first; n != nullptr; n = n->next, idx += 1)
	{
		array.v[idx] = n->string;
	}

	return array;
}

String8Array str8_array_reserve(Arena *arena, u64 count)
{
	String8Array arr;
	arr.count = 0;
	arr.v = push_array(arena, String8, count);

	return arr;
}

String8 str8_chop_last_slash(String8 string)
{
	if (string.length > 0)
  	{
		u8 *ptr = string.data + string.length - 1;
		for (; ptr >= string.data; ptr -= 1)
		{
			if (*ptr == '/' || *ptr == '\\')
			{
				break;
			}
		}

		if (ptr >= string.data)
		{
			string.length = (u64)(ptr - string.data);
		}
		else
		{
			string.length = 0;
		}
  	}

  	return string;
}

String8 str8_skip_last_slash(String8 string)
{
	if (string.length > 0)
	{
		u8 *ptr = string.data + string.length - 1;
		for (; ptr >= string.data; ptr -= 1)
		{
			if (*ptr == '/' || *ptr == '\\')
			{
				break;
			}
		}

		if (ptr >= string.data)
		{
			ptr += 1;
			string.length = (u64)(string.data + string.length - ptr);
			string.data = ptr;
		}
	}

	return string;
}

String8 str8_chop_last_dot(String8 string)
{
	String8 result = string;
	u64 p = string.length;
	for (; p > 0;)
	{
		p -= 1;
		if (string.data[p] == '.')
		{
			result = str8_prefix(string, p);
			break;
		}
	}

	return result;
}

String8 str8_skip_last_dot(String8 string)
{
	String8 result = string;
	u64 p = string.length;
	for (; p > 0;)
	{
		p -= 1;
		if (string.data[p] == '.')
		{
			result = str8_skip(string, p + 1);
			break;
		}
	}

	return result;
}

PathStyle path_style_from_str8(String8 string)
{
	PathStyle result = PathStyle_Relative;
	if (string.length >= 1 && string.data[0] == '/')
	{
		result = PathStyle_UnixAbsolute;
	}
	else if (string.length >= 2 && char_is_alpha(string.data[0]) && string.data[1] == ':')
  	{
		if (string.length == 2 || char_is_slash(string.data[2]))
		{
			result = PathStyle_WindowsAbsolute;
		}
  	}

	return result;
}

String8List str8_split_path(Arena *arena, String8 string)
{
	String8List result = str8_split(arena, string, (u8*)"/\\", 2, (StringSplitFlags)0);
 	return result;
}

void str8_path_list_resolve_dots_in_place(String8List *path, PathStyle style)
{
	Temp scratch = scratch_begin(0, 0);

	struct String8MetaNode
	{
		String8MetaNode *next;
		String8Node *node;
	};
	String8MetaNode *stack = 0;
	String8MetaNode *free_meta_node = 0;

	String8Node *first = path->first;
	MemoryZeroStruct(path);
	for (String8Node *node = first, *next = 0; node != 0; node = next)
	{
		// save next now
		next = node->next;

		// cases:
		if (node == first && style == PathStyle_WindowsAbsolute)
		{
			goto save_without_stack;
		}

		if (node->string.length == 1 && node->string.data[0] == '.')
		{
			goto do_nothing;
		}

		if (node->string.length == 2 && node->string.data[0] == '.' && node->string.data[1] == '.')
		{
			if (stack != 0)
			{
				goto eliminate_stack_top;
			}
			else
			{
				goto save_without_stack;
			}
		}

		goto save_with_stack;

		// handlers:
		save_with_stack:
		{
			str8_list_push_node(path, node);

			String8MetaNode *stack_node = free_meta_node;
			if (stack_node != 0)
			{
				SLLStackPop(free_meta_node);
			}
			else
			{
				stack_node = push_array_no_zero(scratch.arena, String8MetaNode, 1);
			}

			SLLStackPush(stack, stack_node);
			stack_node->node = node;

			continue;
		}

		save_without_stack:
		{
			str8_list_push_node(path, node);

			continue;
		}

		eliminate_stack_top:
		{
			path->node_count -= 1;
			path->total_length -= stack->node->string.length;
			SLLStackPop(stack);
			if (stack == 0)
			{
				path->last = path->first;
			}
			else
			{
				path->last = stack->node;
			}

			continue;
		}

		do_nothing: continue;
	}

	scratch_end(scratch);
}

String8 str8_path_list_join_by_style(Arena *arena, String8List *path, PathStyle style)
{
	StringJoin params = { 0 };
	switch (style)
	{
		case PathStyle_Null: {} break;
		case PathStyle_Relative:
		case PathStyle_WindowsAbsolute:
		{
			params.sep = str8_lit("/");
		} break;

		case PathStyle_UnixAbsolute:
		{
			params.pre = str8_lit("/");
			params.sep = str8_lit("/");
		} break;
	}

	String8 result = str8_list_join(arena, path, &params);
	return result;
}

String8TxtPtPair str8_txt_pt_pair_from_string(String8 string)
{
	String8TxtPtPair pair = { 0 };
	{
		String8 file_part = { 0 };
		String8 line_part = { 0 };
		String8 col_part = { 0 };

		// gab : grab file part
		for (u64 idx = 0; idx <= string.length; idx += 1)
		{
			u8 byte = (idx < string.length) ? (string.data[idx]) : 0;
			u8 next_byte = ((idx+1 < string.length) ? (string.data[idx+1]) : 0);
			if (byte == ':' && next_byte != '/' && next_byte != '\\')
			{
				file_part = str8_prefix(string, idx);
				line_part = str8_skip(string, idx+1);

				break;
			}
			else if (byte == 0)
			{
				file_part = string;
				break;
			}
		}

		// gab : grab line/column
		{
			u64 colon_pos = str8_find_needle(line_part, 0, str8_lit(":"), (StringMatchFlags)0);
			if (colon_pos < line_part.length)
			{
				col_part = str8_skip(line_part, colon_pos+1);
				line_part = str8_prefix(line_part, colon_pos);
			}
		}

		// gab : convert line/column strings to numerics
		u64 line = 0;
		u64 column = 0;
		try_u64_from_str8_c_rules(line_part, &line);
		try_u64_from_str8_c_rules(col_part, &column);

		// gab : fill
		pair.string = file_part;
		pair.pt = txt_pt((i64)line, (i64)column);
		if (pair.pt.line == 0) { pair.pt.line = 1; }
		if (pair.pt.column == 0) { pair.pt.column = 1; }
	}

	return pair;
}

////////////////////////////////
//~ gab : missing character / slicing / formatting helpers

bool char_is_space(u8 c)
{
	return char_is_whitespace(c);
}

String8 str8_chop(String8 str, u64 amt)
{
	amt = ClampTop(amt, str.length);
	str.length -= (u32)amt;
	return str;
}

String8 str8_skip_chop_whitespace(String8 string)
{
	u8 *first = string.data;
	u8 *opl = first + string.length;
	for (; first < opl; first += 1)
	{
		if (!char_is_whitespace(*first))
		{
			break;
		}
	}
	for (; opl > first;)
	{
		opl -= 1;
		if (!char_is_whitespace(*opl))
		{
			opl += 1;
			break;
		}
	}
	String8 result = str8_range(first, opl);
	return result;
}

String8 str8_skip_chop_slashes(String8 string)
{
	u8 *first = string.data;
	u8 *opl = first + string.length;
	for (; first < opl; first += 1)
	{
		if (!char_is_slash(*first))
		{
			break;
		}
	}
	for (; opl > first;)
	{
		opl -= 1;
		if (!char_is_slash(*opl))
		{
			opl += 1;
			break;
		}
	}
	String8 result = str8_range(first, opl);
	return result;
}

String8 str8_from_s64(Arena* arena, i64 s_int_64, u32 radix, u8 min_digits, u8 digit_group_separator)
{
	String8 result = { 0 };
	if (s_int_64 < 0)
	{
		Temp scratch = scratch_begin(&arena, 1);
		u64 magnitude = (u64)0 - (u64)s_int_64;
		String8 numeric_part = str8_from_u64(scratch.arena, magnitude, radix, min_digits, digit_group_separator);
		result = push_str8_cat(arena, str8_lit("-"), numeric_part);
		scratch_end(scratch);
	}
	else
	{
		result = str8_from_u64(arena, (u64)s_int_64, radix, min_digits, digit_group_separator);
	}
	return result;
}

////////////////////////////////
//~ gab : string16 constructors

String16 str16(u16 *str, u64 size)
{
	String16 result = { str, size };
	return result;
}

String16 str16_zero()
{
	String16 result = { 0 };
	return result;
}

String16 str16_cstring(u16 *c)
{
	u16 *p = c;
	for (; *p != 0; p += 1);
	String16 result = str16(c, (u64)(p - c));
	return result;
}

////////////////////////////////
//~ gab : utf-8 & utf-16 decoding/encoding

read_only global u8 utf8_class[32] =
{
	1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0,0,0,0,0,0,2,2,2,2,3,3,4,5,
};

UnicodeDecode utf8_decode(u8 *str, u64 max)
{
	UnicodeDecode result = { 1, max_u32 };
	u8 byte = str[0];
	u8 byte_class = utf8_class[byte >> 3];
	switch (byte_class)
	{
		case 1:
		{
			result.codepoint = byte;
		} break;

		case 2:
		{
			if (1 < max)
			{
				u8 cont_byte = str[1];
				if (utf8_class[cont_byte >> 3] == 0)
				{
					result.codepoint = (byte & bitmask5) << 6;
					result.codepoint |= (cont_byte & bitmask6);
					result.inc = 2;
				}
			}
		} break;

		case 3:
		{
			if (2 < max)
			{
				u8 cont_byte[2] = { str[1], str[2] };
				if (utf8_class[cont_byte[0] >> 3] == 0 &&
					utf8_class[cont_byte[1] >> 3] == 0)
				{
					result.codepoint = (byte & bitmask4) << 12;
					result.codepoint |= ((cont_byte[0] & bitmask6) << 6);
					result.codepoint |= (cont_byte[1] & bitmask6);
					result.inc = 3;
				}
			}
		} break;

		case 4:
		{
			if (3 < max)
			{
				u8 cont_byte[3] = { str[1], str[2], str[3] };
				if (utf8_class[cont_byte[0] >> 3] == 0 &&
					utf8_class[cont_byte[1] >> 3] == 0 &&
					utf8_class[cont_byte[2] >> 3] == 0)
				{
					result.codepoint = (byte & bitmask3) << 18;
					result.codepoint |= ((cont_byte[0] & bitmask6) << 12);
					result.codepoint |= ((cont_byte[1] & bitmask6) << 6);
					result.codepoint |= (cont_byte[2] & bitmask6);
					result.inc = 4;
				}
			}
		} break;
	}
	return result;
}

UnicodeDecode utf16_decode(u16 *str, u64 max)
{
	UnicodeDecode result = { 1, max_u32 };
	result.codepoint = str[0];
	result.inc = 1;
	if (max > 1 && 0xD800 <= str[0] && str[0] < 0xDC00 && 0xDC00 <= str[1] && str[1] < 0xE000)
	{
		result.codepoint = ((str[0] - 0xD800) << 10) | ((str[1] - 0xDC00) + 0x10000);
		result.inc = 2;
	}
	return result;
}

u32 utf8_encode(u8 *str, u32 codepoint)
{
	u32 inc = 0;
	if (codepoint <= 0x7F)
	{
		str[0] = (u8)codepoint;
		inc = 1;
	}
	else if (codepoint <= 0x7FF)
	{
		str[0] = (u8)((bitmask2 << 6) | ((codepoint >> 6) & bitmask5));
		str[1] = (u8)(bit8 | (codepoint & bitmask6));
		inc = 2;
	}
	else if (codepoint <= 0xFFFF)
	{
		str[0] = (u8)((bitmask3 << 5) | ((codepoint >> 12) & bitmask4));
		str[1] = (u8)(bit8 | ((codepoint >> 6) & bitmask6));
		str[2] = (u8)(bit8 | (codepoint & bitmask6));
		inc = 3;
	}
	else if (codepoint <= 0x10FFFF)
	{
		str[0] = (u8)((bitmask4 << 4) | ((codepoint >> 18) & bitmask3));
		str[1] = (u8)(bit8 | ((codepoint >> 12) & bitmask6));
		str[2] = (u8)(bit8 | ((codepoint >> 6) & bitmask6));
		str[3] = (u8)(bit8 | (codepoint & bitmask6));
		inc = 4;
	}
	else
	{
		str[0] = '?';
		inc = 1;
	}
	return inc;
}

u32 utf16_encode(u16 *str, u32 codepoint)
{
	u32 inc = 1;
	if (codepoint == max_u32)
	{
		str[0] = (u16)'?';
	}
	else if (codepoint < 0x10000)
	{
		str[0] = (u16)codepoint;
	}
	else
	{
		u32 v = codepoint - 0x10000;
		str[0] = safe_cast_u16(0xD800 + (v >> 10));
		str[1] = safe_cast_u16(0xDC00 + (v & bitmask10));
		inc = 2;
	}
	return inc;
}

////////////////////////////////
//~ gab : unicode string conversions

String8 str8_from_16(Arena *arena, String16 in)
{
	String8 result = str8_zero();
	if (in.length)
	{
		u64 cap = in.length * 3;
		u8 *str = push_array_no_zero(arena, u8, cap + 1);
		u16 *ptr = in.data;
		u16 *opl = ptr + in.length;
		u64 size = 0;
		UnicodeDecode consume;
		for (; ptr < opl; ptr += consume.inc)
		{
			consume = utf16_decode(ptr, (u64)(opl - ptr));
			size += utf8_encode(str + size, consume.codepoint);
		}
		str[size] = 0;
		arena_pop(arena, (cap - size));
		result = str8(str, (u32)size);
	}
	return result;
}

String16 str16_from_8(Arena *arena, String8 in)
{
	String16 result = str16_zero();
	if (in.length)
	{
		u64 cap = (u64)in.length * 2;
		u16 *str = push_array_no_zero(arena, u16, cap + 1);
		u8 *ptr = in.data;
		u8 *opl = ptr + in.length;
		u64 size = 0;
		UnicodeDecode consume;
		for (; ptr < opl; ptr += consume.inc)
		{
			consume = utf8_decode(ptr, (u64)(opl - ptr));
			size += utf16_encode(str + size, consume.codepoint);
		}
		str[size] = 0;
		arena_pop(arena, (cap - size) * 2);
		result = str16(str, size);
	}
	return result;
}

////////////////////////////////
//~ gab : basic string hashes
//
// NOTE(gab): raddbg uses xxhash here; this is djb2 so we stay dependency-free.

u64 u64_hash_from_seed_str8(u64 seed, String8 string)
{
	u64 result = seed;
	for (u64 i = 0; i < string.length; i += 1)
	{
		result = ((result << 5) + result) + string.data[i];
	}
	return result;
}

u64 u64_hash_from_str8(String8 string)
{
	u64 result = u64_hash_from_seed_str8(5381, string);
	return result;
}
