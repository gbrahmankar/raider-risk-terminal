#ifndef BASE_STRINGS_H
#define BASE_STRINGS_H

#include <stdarg.h>

#include "core.h"
#include "math.h"

struct Arena;

////////////////////////////////
//~ gab : string_types and string_array_types

struct String8
{
	u8 *data;
	u32 length;
};

struct String8Node
{
	String8Node *next;
	String8 string;
};

struct String8List
{
	String8Node *first;
	String8Node *last;
	u64 node_count;
	u64 total_length;
};

struct String8Array
{
	String8 *v;
	u64 count;
};

struct String16
{
	u16 *data;
	u64 length;
};

////////////////////////////////
//~ gab : utf decoding types

struct UnicodeDecode
{
	u32 inc;
	u32 codepoint;
};

////////////////////////////////
//~ gab : string matching, splitting, & joining types

enum StringMatchFlags
{
	StringMatchFlag_CaseInsensitive  = (1 << 0),
	StringMatchFlag_RightSideSloppy  = (1 << 1),
	StringMatchFlag_SlashInsensitive = (1 << 2),
};

enum StringSplitFlags
{
	StringSplitFlag_KeepEmpties = (1 << 0),
};

enum PathStyle
{
	PathStyle_Null,
	PathStyle_Relative,
	PathStyle_WindowsAbsolute,
	PathStyle_UnixAbsolute,

#if OS_WINDOWS
	PathStyle_SystemAbsolute = PathStyle_WindowsAbsolute
#elif OS_LINUX
	PathStyle_SystemAbsolute = PathStyle_UnixAbsolute
#else
# error absolute path style is undefined for this os.
#endif
};

struct StringJoin
{
	String8 pre;
	String8 sep;
	String8 post;
};

////////////////////////////////
//~ gab : string pair types

struct String8TxtPtPair
{
	String8 string;
	TxtPt pt;
};

////////////////////////////////
//~ gab : character classification & conversion functions

bool char_is_space(u8 c);
bool char_is_whitespace(u8 c);
bool char_is_upper(u8 c);
bool char_is_lower(u8 c);
bool char_is_slash(u8 c);
bool char_is_digit(u8 c, u32 base);
bool char_is_alpha(u8 c);
u8 lower_from_char(u8 c);
u8 upper_from_char(u8 c);
u8 correct_slash_from_char(u8 c);

////////////////////////////////
//~ gab : string_measurement

u64 cstr8_length(u8* c);

////////////////////////////////
//~ gab : string_constructors

String8 str8(u8* str, u32 size);
String8 str8_cstring(const char* c);
String8 str8_range(u8* first, u8* one_past_last);
String8 str8_zero();
String8 str8_cstring_capped(const char* c_str, const char* cap);

#define str8_struct(ptr) str8((u8*)(ptr), sizeof(*(ptr)))
#define str8_lit(S)  str8((u8*)(S), sizeof(S) - 1)

String16 str16(u16 *str, u64 size);
String16 str16_zero();
String16 str16_cstring(u16 *c);

////////////////////////////////
//~ gab : string stylization

String8 backslashed_from_str8(Arena* arena, String8 string);

////////////////////////////////
//~ gab : string matching

#define str8_match_lit(a_lit, b, flags)   str8_match(str8_lit(a_lit), (b), (flags))
#define str8_match_cstr(a_cstr, b, flags) str8_match(str8_cstring(a_cstr), (b), (flags))
bool str8_match(String8 a, String8 b, StringMatchFlags flags);
bool str8_match_wildcard(String8 string, String8 pattern, StringMatchFlags flags);
u64 str8_find_needle(String8 string, u64 start_pos, String8 needle, StringMatchFlags flags);
u64 str8_find_needle_reverse(String8 string, u64 start_pos, String8 needle, StringMatchFlags flags);
bool str8_is_before(String8 a, String8 b);
#define str8_ends_with(string, end, flags) str8_match(str8_postfix((string), (end).length), (end), (flags))

////////////////////////////////
//~ gab : string slicing

String8 str8_prefix(String8 str, u64 size);
String8 str8_skip(String8 str, u64 amt);
String8 str8_postfix(String8 str, u64 size);
String8 str8_substr(String8 str, Rng1u64 range);
String8 str8_chop(String8 str, u64 amt);
String8 str8_skip_chop_whitespace(String8 string);
String8 str8_skip_chop_slashes(String8 string);

////////////////////////////////
//~ gab : string formatting & copying

String8 push_str8_cat(Arena* arena, String8 s1, String8 s2);
String8 push_str8_copy(Arena* arena, String8 s);
String8 push_str8fv(Arena* arena, const char* fmt, va_list args);
String8 push_str8f(Arena* arena, char* fmt, ...);
String8 push_cstr(Arena* arena, String8 str);

////////////////////////////////
//~ gab : string <=> integer conversions

//- gab : string -> integer
i64 sign_from_str8(String8 string, String8* string_tail);
bool str8_is_integer(String8 string, u32 radix);
u64 u64_from_str8(String8 string, u32 radix);
i64 i64_from_str8(String8 string, u32 radix);
u32 u32_from_str8(String8 string, u32 radix);
i32 i32_from_str8(String8 string, u32 radix);
bool try_u64_from_str8_c_rules(String8 string, u64* x);
bool try_s64_from_str8_c_rules(String8 string, i64* x);

//- gab : integer -> string
String8 str8_from_memory_size(Arena* arena, u64 size);
String8 str8_from_count(Arena* arena, u64 count);
String8 str8_from_bits_u32(Arena* arena, u32 x);
String8 str8_from_bits_u64(Arena* arena, u64 x);
String8 str8_from_u64(Arena* arena, u64 u_int_64, u32 radix, u8 min_digits, u8 digit_group_separator);
String8 str8_from_s64(Arena* arena, i64 s_int_64, u32 radix, u8 min_digits, u8 digit_group_separator);

////////////////////////////////
//~ gab : string <=> float conversions

f64 f64_from_str8(String8 string);

////////////////////////////////
//~ gab : string_list construction functions

String8Node* str8_list_push_node(String8List *list, String8Node *node);
String8Node* str8_list_push_node_set_string(String8List *list, String8Node *node, String8 string);
String8Node* str8_list_push_node_front(String8List *list, String8Node *node);
String8Node* str8_list_push_node_front_set_string(String8List *list, String8Node *node, String8 string);
String8Node* str8_list_push(Arena *arena, String8List *list, String8 string);
String8Node* str8_list_push_front(Arena *arena, String8List *list, String8 string);
void str8_list_concat_in_place(String8List *list, String8List *to_push);
String8Node* str8_list_push_aligner(Arena *arena, String8List *list, u64 min, u64 align);
String8Node* str8_list_pushf(Arena *arena, String8List *list, char *fmt, ...);
String8Node* str8_list_push_frontf(Arena *arena, String8List *list, char *fmt, ...);
String8List str8_list_copy(Arena *arena, String8List *list);
#define str8_list_first(list) ((list)->first ? (list)->first->string : str8_zero())

////////////////////////////////
//~ gab : string splitting & joining

String8List str8_split(Arena *arena, String8 string, u8 *split_chars, u64 split_char_count, StringSplitFlags flags);
String8List str8_split_by_string_chars(Arena *arena, String8 string, String8 split_chars, StringSplitFlags flags);
String8List str8_list_split_by_string_chars(Arena *arena, String8List list, String8 split_chars, StringSplitFlags flags);
String8 str8_list_join(Arena *arena, String8List *list, StringJoin *optional_params);
void str8_list_from_flags(Arena *arena, String8List *list, u32 flags, String8 *flag_string_table, u32 flag_string_count);

////////////////////////////////
//~ gab : string arrays

String8Array str8_array_from_list(Arena *arena, String8List *list);
String8Array str8_array_reserve(Arena *arena, u64 count);

////////////////////////////////
//~ gab : string path helpers

String8 str8_chop_last_slash(String8 string);
String8 str8_skip_last_slash(String8 string);
String8 str8_chop_last_dot(String8 string);
String8 str8_skip_last_dot(String8 string);

PathStyle path_style_from_str8(String8 string);
String8List str8_split_path(Arena *arena, String8 string);
void str8_path_list_resolve_dots_in_place(String8List *path, PathStyle style);
String8 str8_path_list_join_by_style(Arena *arena, String8List *path, PathStyle style);

String8TxtPtPair str8_txt_pt_pair_from_string(String8 string);

////////////////////////////////
//~ gab : utf-8 & utf-16 decoding/encoding

UnicodeDecode utf8_decode(u8 *str, u64 max);
UnicodeDecode utf16_decode(u16 *str, u64 max);
u32 utf8_encode(u8 *str, u32 codepoint);
u32 utf16_encode(u16 *str, u32 codepoint);

////////////////////////////////
//~ gab : unicode string conversions

String8 str8_from_16(Arena *arena, String16 in);
String16 str16_from_8(Arena *arena, String8 in);

////////////////////////////////
//~ gab : basic string hashes

u64 u64_hash_from_seed_str8(u64 seed, String8 string);
u64 u64_hash_from_str8(String8 string);

#endif // BASE_STRINGS_H