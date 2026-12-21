#ifndef BASE_CORE_H
#define BASE_CORE_H

#include <sanitizer/asan_interface.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "context_cracking.h"

////////////////////////////////
//~ gab : static scopes

#define internal      static
#define global        static
#define local_persist static

////////////////////////////////
//~ gab : custom read_only sections

#if COMPILER_MSVC || (COMPILER_CLANG && OS_WINDOWS)
    #pragma section(".rdata$", read)
    #define read_only __declspec(allocate(".rdata$"))
#elif (COMPILER_CLANG && OS_LINUX)
    #define read_only __attribute__((section(".rodata")))
#else
    #define read_only
#endif

////////////////////////////////
//~ gab : thread_static definition

#if COMPILER_MSVC
    #define thread_static __declspec(thread)
#elif COMPILER_CLANG || COMPILER_GCC
    #define thread_static __thread
#else
    #error thread_static not defined for this compiler.
#endif

////////////////////////////////
//~ gab : inline hints

#if COMPILER_MSVC
    #define force_inline __forceinline
#elif COMPILER_CLANG || COMPILER_GCC
    #define force_inline __attribute__((always_inline))
#else
    #error force_inline not defined for this compiler.
#endif

#if COMPILER_MSVC
    #define no_inline __declspec(noinline)
#elif COMPILER_CLANG || COMPILER_GCC
    #define no_inline __attribute__((noinline))
#else
    #error no_inline not defined for this compiler.
#endif

////////////////////////////////
//~ gab : linkage keyword macros

#if OS_WINDOWS
# define shared_function C_LINKAGE __declspec(dllexport)
#else
# define shared_function C_LINKAGE
#endif

#if LANG_CPP
# define C_LINKAGE_BEGIN extern "C"{
# define C_LINKAGE_END }
# define C_LINKAGE extern "C"
#else
# define C_LINKAGE_BEGIN
# define C_LINKAGE_END
# define C_LINKAGE
#endif

////////////////////////////////
//~ gab : units

using u8 = uint8_t;
using i8 = int8_t;
using u16 = uint16_t;
using i16 = int16_t;
using u32 = uint32_t;
using i32 = int32_t;
using u64 = uint64_t;
using i64 = int64_t;
using f32 = float;
using f64 = double;
using f128 = long double;

constexpr size_t ONE_BYTE = 1;
constexpr size_t KILOBYTE = 1024 * ONE_BYTE;
constexpr size_t MEGABYTE = 1024 * KILOBYTE;
constexpr size_t GIGABYTE = 1024 * MEGABYTE;
constexpr size_t TERABYTE = 1024 * GIGABYTE;

#define KB(n)  (((u64)(n)) << 10)
#define MB(n)  (((u64)(n)) << 20)
#define GB(n)  (((u64)(n)) << 30)
#define TB(n)  (((u64)(n)) << 40)
#define Thousand(n)   ((n)*1000)
#define Million(n)    ((n)*1000000)
#define Billion(n)    ((n)*1000000000)

////////////////////////////////
//~ gab : constants

const i8 min_i8 = (i8)0x80;
const i8 max_i8 = (i8)0x7f;
const u8 max_u8 = 0xff;

const i16 min_i16 = (i16)0x8000;
const i16 max_i16 = (i16)0x7fff;
const u16 max_u16 = 0xffff;

const i32 min_i32 = (i32)0x80000000;
const i32 max_i32 = (i32)0x7fffffff;
const u32 max_u32 = 0xffffffff;

const i64 min_i64 = (i64)0x8000000000000000ll;
const i64 max_i64 = (i64)0x7fffffffffffffffll;
const u64 max_u64 = 0xffffffffffffffffull;

const u32 sign32     = 0x80000000;
const u32 exponent32 = 0x7F800000;
const u32 mantissa32 = 0x007FFFFF;
const f64 machine_epsilon64 = 4.94065645841247e-324;

const u32 bitmask1  = 0x00000001;
const u32 bitmask2  = 0x00000003;
const u32 bitmask3  = 0x00000007;
const u32 bitmask4  = 0x0000000f;
const u32 bitmask5  = 0x0000001f;
const u32 bitmask6  = 0x0000003f;
const u32 bitmask7  = 0x0000007f;
const u32 bitmask8  = 0x000000ff;
const u32 bitmask9  = 0x000001ff;
const u32 bitmask10 = 0x000003ff;
const u32 bitmask11 = 0x000007ff;
const u32 bitmask12 = 0x00000fff;
const u32 bitmask13 = 0x00001fff;
const u32 bitmask14 = 0x00003fff;
const u32 bitmask15 = 0x00007fff;
const u32 bitmask16 = 0x0000ffff;
const u32 bitmask17 = 0x0001ffff;
const u32 bitmask18 = 0x0003ffff;
const u32 bitmask19 = 0x0007ffff;
const u32 bitmask20 = 0x000fffff;
const u32 bitmask21 = 0x001fffff;
const u32 bitmask22 = 0x003fffff;
const u32 bitmask23 = 0x007fffff;
const u32 bitmask24 = 0x00ffffff;
const u32 bitmask25 = 0x01ffffff;
const u32 bitmask26 = 0x03ffffff;
const u32 bitmask27 = 0x07ffffff;
const u32 bitmask28 = 0x0fffffff;
const u32 bitmask29 = 0x1fffffff;
const u32 bitmask30 = 0x3fffffff;
const u32 bitmask31 = 0x7fffffff;
const u32 bitmask32 = 0xffffffff;
const u64 bitmask33 = 0x00000001ffffffffull;
const u64 bitmask34 = 0x00000003ffffffffull;
const u64 bitmask35 = 0x00000007ffffffffull;
const u64 bitmask36 = 0x0000000fffffffffull;
const u64 bitmask37 = 0x0000001fffffffffull;
const u64 bitmask38 = 0x0000003fffffffffull;
const u64 bitmask39 = 0x0000007fffffffffull;
const u64 bitmask40 = 0x000000ffffffffffull;
const u64 bitmask41 = 0x000001ffffffffffull;
const u64 bitmask42 = 0x000003ffffffffffull;
const u64 bitmask43 = 0x000007ffffffffffull;
const u64 bitmask44 = 0x00000fffffffffffull;
const u64 bitmask45 = 0x00001fffffffffffull;
const u64 bitmask46 = 0x00003fffffffffffull;
const u64 bitmask47 = 0x00007fffffffffffull;
const u64 bitmask48 = 0x0000ffffffffffffull;
const u64 bitmask49 = 0x0001ffffffffffffull;
const u64 bitmask50 = 0x0003ffffffffffffull;
const u64 bitmask51 = 0x0007ffffffffffffull;
const u64 bitmask52 = 0x000fffffffffffffull;
const u64 bitmask53 = 0x001fffffffffffffull;
const u64 bitmask54 = 0x003fffffffffffffull;
const u64 bitmask55 = 0x007fffffffffffffull;
const u64 bitmask56 = 0x00ffffffffffffffull;
const u64 bitmask57 = 0x01ffffffffffffffull;
const u64 bitmask58 = 0x03ffffffffffffffull;
const u64 bitmask59 = 0x07ffffffffffffffull;
const u64 bitmask60 = 0x0fffffffffffffffull;
const u64 bitmask61 = 0x1fffffffffffffffull;
const u64 bitmask62 = 0x3fffffffffffffffull;
const u64 bitmask63 = 0x7fffffffffffffffull;
const u64 bitmask64 = 0xffffffffffffffffull;
const u32 bit1  = (1<<0);
const u32 bit2  = (1<<1);
const u32 bit3  = (1<<2);
const u32 bit4  = (1<<3);
const u32 bit5  = (1<<4);
const u32 bit6  = (1<<5);
const u32 bit7  = (1<<6);
const u32 bit8  = (1<<7);
const u32 bit9  = (1<<8);
const u32 bit10 = (1<<9);
const u32 bit11 = (1<<10);
const u32 bit12 = (1<<11);
const u32 bit13 = (1<<12);
const u32 bit14 = (1<<13);
const u32 bit15 = (1<<14);
const u32 bit16 = (1<<15);
const u32 bit17 = (1<<16);
const u32 bit18 = (1<<17);
const u32 bit19 = (1<<18);
const u32 bit20 = (1<<19);
const u32 bit21 = (1<<20);
const u32 bit22 = (1<<21);
const u32 bit23 = (1<<22);
const u32 bit24 = (1<<23);
const u32 bit25 = (1<<24);
const u32 bit26 = (1<<25);
const u32 bit27 = (1<<26);
const u32 bit28 = (1<<27);
const u32 bit29 = (1<<28);
const u32 bit30 = (1<<29);
const u32 bit31 = (1<<30);
const u32 bit32 = (1<<31);
const u64 bit33 = (1ull<<32);
const u64 bit34 = (1ull<<33);
const u64 bit35 = (1ull<<34);
const u64 bit36 = (1ull<<35);
const u64 bit37 = (1ull<<36);
const u64 bit38 = (1ull<<37);
const u64 bit39 = (1ull<<38);
const u64 bit40 = (1ull<<39);
const u64 bit41 = (1ull<<40);
const u64 bit42 = (1ull<<41);
const u64 bit43 = (1ull<<42);
const u64 bit44 = (1ull<<43);
const u64 bit45 = (1ull<<44);
const u64 bit46 = (1ull<<45);
const u64 bit47 = (1ull<<46);
const u64 bit48 = (1ull<<47);
const u64 bit49 = (1ull<<48);
const u64 bit50 = (1ull<<49);
const u64 bit51 = (1ull<<50);
const u64 bit52 = (1ull<<51);
const u64 bit53 = (1ull<<52);
const u64 bit54 = (1ull<<53);
const u64 bit55 = (1ull<<54);
const u64 bit56 = (1ull<<55);
const u64 bit57 = (1ull<<56);
const u64 bit58 = (1ull<<57);
const u64 bit59 = (1ull<<58);
const u64 bit60 = (1ull<<59);
const u64 bit61 = (1ull<<60);
const u64 bit62 = (1ull<<61);
const u64 bit63 = (1ull<<62);
const u64 bit64 = (1ull<<63);

////////////////////////////////
//~ gab : time types

enum WeekDay
{
    WeekDay_Sun,
    WeekDay_Mon,
    WeekDay_Tue,
    WeekDay_Wed,
    WeekDay_Thu,
    WeekDay_Fri,
    WeekDay_Sat,
    WeekDay_COUNT,
};

enum Month
{
    Month_Jan,
    Month_Feb,
    Month_Mar,
    Month_Apr,
    Month_May,
    Month_Jun,
    Month_Jul,
    Month_Aug,
    Month_Sep,
    Month_Oct,
    Month_Nov,
    Month_Dec,
    Month_COUNT,
};

struct DateTime
{
    u16 micro_sec; // [0,999]
    u16 msec; // [0,999]
    u16 sec;  // [0,60]
    u16 min;  // [0,59]
    u16 hour; // [0,24]
    u16 day;  // [0,30]

    union
    {
        WeekDay week_day;
        u32 wday;
    };

    union
    {
        Month month;
        u32 mon;
    };

    u32 year; // 1 = 1 CE, 0 = 1 BC
};

typedef u64 DenseTime;

////////////////////////////////
//~ gab : file types

// typedef u32 FilePropertyFlags;

enum FilePropertyFlags : u32
{
    FilePropertyFlag_IsFolder = (1 << 0),
};

struct FileProperties
{
    u64 size;
    DenseTime modified;
    DenseTime created;
    FilePropertyFlags flags;
};

////////////////////////////////
//~ gab : access flags

enum AccessFlags
{
    AccessFlag_Read        = (1<<0),
    AccessFlag_Write       = (1<<1),
    AccessFlag_Execute     = (1<<2),
    AccessFlag_Append      = (1<<3),
    AccessFlag_ShareRead   = (1<<4),
    AccessFlag_ShareWrite  = (1<<5),
    AccessFlag_Inherited   = (1<<6),
};

////////////////////////////////
//~ gab : for-loop construct macros

#define DeferLoop(begin, end)        for(int _i_ = ((begin), 0); !_i_; _i_ += 1, (end))
#define DeferLoopChecked(begin, end) for(int _i_ = 2 * !(begin); (_i_ == 2 ? ((end), 0) : !_i_); _i_ += 1, (end))

#define EachIndex(it, count) (u64 it = 0; it < (count); it += 1)
#define EachElement(it, array) (u64 it = 0; it < ArrayCount(array); it += 1)
#define EachEnumVal(type, it) (type it = (type)0; it < type##_COUNT; it = (type)(it+1))
#define EachNonZeroEnumVal(type, it) (type it = (type)1; it < type##_COUNT; it = (type)(it+1))
#define EachInRange(it, range) (u64 it = (range).min; it < (range).max; it += 1)
#define EachNode(it, T, first) (T *it = first; it != 0; it = it->next)
#define EachBit(it, flags) (u64 (_i_) = (flags), it = (flags) & -(flags); (_i_) != 0; (_i_) &= ((_i_) - 1), it = (flags) & -(flags))

////////////////////////////////
//~ gab : memory ops macros

#define MemoryCopy(dst, src, size)    memmove((dst), (src), (size))
#define MemorySet(dst, byte, size)    memset((dst), (byte), (size))
#define MemoryCompare(a, b, size)     memcmp((a), (b), (size))
#define MemoryStrlen(ptr)             strlen(ptr)

#define MemoryCopyStruct(d,s)  MemoryCopy((d),(s),sizeof(*(d)))
#define MemoryCopyArray(d,s)   MemoryCopy((d),(s),sizeof(d))
#define MemoryCopyTyped(d,s,c) MemoryCopy((d),(s),sizeof(*(d))*(c))
#define MemoryCopyStr8(dst, s) MemoryCopy(dst, (s).str, (s).size)

#define MemoryZero(s,z)       memset((s),0,(z))
#define MemoryZeroStruct(s)   MemoryZero((s),sizeof(*(s)))
#define MemoryZeroArray(a)    MemoryZero((a),sizeof(a))
#define MemoryZeroTyped(m,c)  MemoryZero((m),sizeof(*(m))*(c))

#define MemoryMatch(a,b,z)     (MemoryCompare((a),(b),(z)) == 0)
#define MemoryMatchStruct(a,b)  MemoryMatch((a),(b),sizeof(*(a)))
#define MemoryMatchArray(a,b)   MemoryMatch((a),(b),sizeof(a))

////////////////////////////////
//~ gab : type -> alignment

#if COMPILER_MSVC
    #define AlignOf(T) __alignof(T)
#elif COMPILER_CLANG
    #define AlignOf(T) __alignof(T)
#elif COMPILER_GCC
    #define AlignOf(T) __alignof__(T)
#else
    #error AlignOf not defined for this compiler.
#endif

////////////////////////////////
//~ gab : member offsets

#define Member(T,m)                 (((T*)0)->m)
#define OffsetOf(T,m)               IntFromPtr(&Member(T,m))
#define MemberFromOffset(T,ptr,off) (T)((((u8 *)ptr)+(off)))
#define CastFromMember(T,m,ptr)     (T*)(((u8 *)ptr) - OffsetOf(T,m))

////////////////////////////////
//~ gab : asserts

#if COMPILER_MSVC
    #define Trap() __debugbreak()
#elif COMPILER_CLANG || COMPILER_GCC
    #define Trap() __builtin_trap()
#else
    #error unknown trap intrinsic for this compiler.
#endif

#define AssertAlways(x) do { if(!(x)) { Trap(); } } while(0)

#if BUILD_DEBUG
    #define Assert(x) AssertAlways(x)
#else
    #define Assert(x) (void)(x)
#endif

#define InvalidPath        Assert(!"Invalid Path!")
#define NotImplemented     Assert(!"Not Implemented!")
#define NoOp               ((void)0)
#define StaticAssert(C, ID) global u8 Glue(ID, __LINE__)[(C) ? 1 : -1]

////////////////////////////////
//~ gab : atomic operations

#if COMPILER_MSVC
    #include <intrin.h>
#if ARCH_X64
    #define ins_atomic_u64_eval(x)                 *((volatile u64 *)(x))
    #define ins_atomic_u64_inc_eval(x)             _InterlockedIncrement64((volatile __int64 *)(x))
    #define ins_atomic_u64_dec_eval(x)             _InterlockedDecrement64((volatile __int64 *)(x))
    #define ins_atomic_u64_eval_assign(x,c)        _InterlockedExchange64((volatile __int64 *)(x),(c))
    #define ins_atomic_u64_add_eval(x,c)           _InterlockedAdd64((volatile __int64 *)(x), c)
    #define ins_atomic_u64_eval_cond_assign(x,k,c) _InterlockedCompareExchange64((volatile __int64 *)(x),(k),(c))
    #define ins_atomic_u32_eval(x)                 *((volatile u32 *)(x))
    #define ins_atomic_u32_inc_eval(x)             _InterlockedIncrement((volatile LONG *)x)
    #define ins_atomic_u32_eval_assign(x,c)        _InterlockedExchange((volatile LONG *)(x),(c))
    #define ins_atomic_u32_eval_cond_assign(x,k,c) _InterlockedCompareExchange((volatile LONG *)(x),(k),(c))
    #define ins_atomic_u32_add_eval(x,c)           _InterlockedAdd((volatile LONG *)(x), c)
#else
    #error Atomic intrinsics not defined for this compiler / architecture combination.
#endif
#elif COMPILER_CLANG || COMPILER_GCC
    #define ins_atomic_u64_eval(x)                 __atomic_load_n(x, __ATOMIC_SEQ_CST)
    #define ins_atomic_u64_inc_eval(x)             (__atomic_fetch_add((volatile u64 *)(x), 1, __ATOMIC_SEQ_CST) + 1)
    #define ins_atomic_u64_dec_eval(x)             (__atomic_fetch_sub((volatile u64 *)(x), 1, __ATOMIC_SEQ_CST) - 1)
    #define ins_atomic_u64_eval_assign(x,c)        __atomic_exchange_n(x, c, __ATOMIC_SEQ_CST)
    #define ins_atomic_u64_add_eval(x,c)           (__atomic_fetch_add((volatile u64 *)(x), c, __ATOMIC_SEQ_CST) + (c))
    #define ins_atomic_u64_eval_cond_assign(x,k,c) ({ u64 _new = (c); __atomic_compare_exchange_n((volatile u64 *)(x),&_new,(k),0,__ATOMIC_SEQ_CST,__ATOMIC_SEQ_CST); _new; })
    #define ins_atomic_u32_eval(x)                 __atomic_load_n(x, __ATOMIC_SEQ_CST)
    #define ins_atomic_u32_inc_eval(x)             (__atomic_fetch_add((volatile u32 *)(x), 1, __ATOMIC_SEQ_CST) + 1)
    #define ins_atomic_u32_add_eval(x,c)           (__atomic_fetch_add((volatile u32 *)(x), c, __ATOMIC_SEQ_CST) + (c))
    #define ins_atomic_u32_eval_assign(x,c)        __atomic_exchange_n(x, c, __ATOMIC_SEQ_CST)
    #define ins_atomic_u32_eval_cond_assign(x,k,c) ({ u32 _new = (c); __atomic_compare_exchange_n((volatile u32 *)(x),&_new,(k),0,__ATOMIC_SEQ_CST,__ATOMIC_SEQ_CST); _new; })
#else
    #error Atomic intrinsics not defined for this compiler / architecture.
#endif

#if ARCH_64BIT
    #define ins_atomic_ptr_eval_cond_assign(x,k,c) (void*)ins_atomic_u64_eval_cond_assign((volatile u64 *)(x), (u64)(k), (u64)(c))
    #define ins_atomic_ptr_eval_assign(x,c)        (void*)ins_atomic_u64_eval_assign((volatile u64 *)(x), (u64)(c))
    #define ins_atomic_ptr_eval(x)                 (void*)ins_atomic_u64_eval((volatile u64 *)x)
#elif ARCH_32BIT
    #define ins_atomic_ptr_eval_cond_assign(x,k,c) (void*)ins_atomic_u32_eval_cond_assign((volatile u32 *)(x), (u32)(k), (u32)(c))
    #define ins_atomic_ptr_eval_assign(x,c)        (void*)ins_atomic_u32_eval_assign((volatile u32 *)(x), (u32)(c))
    #define ins_atomic_ptr_eval(x)                 (void*)ins_atomic_u32_eval((volatile u32 *)x)
#else
    #error Atomic intrinsics for pointers not defined for this architecture.
#endif

////////////////////////////////
//~ gab : clamps, mins, maxes

#define Min(A, B) (((A)<(B))?(A):(B))
#define Max(A, B) (((A)>(B))?(A):(B))
#define ClampTop(A, X) Min(A, X)
#define ClampBot(X, B) Max(X, B)
#define Clamp(A, X, B) (((X)<(A))?(A):((X)>(B))?(B):(X))

////////////////////////////////
//~ gab : safe casts

u16 safe_cast_u16(u32 x);
u32 safe_cast_u32(u64 x);
i32 safe_cast_i32(i64 x);

////////////////////////////////
//~ gab : linked-list building macros

//- gab : linked-list macro helpers
#define CheckNil(nil, p) ((p) == 0 || (p) == nil)
#define SetNil(nil, p) ((p) = nil)

//- gab : doubly-linked-lists
#define DLLInsert_NPZ(nil, f, l, p, n, next, prev) ( \
    CheckNil(nil,f) ? \
        ((f) = (l) = (n), SetNil(nil, (n)->next), SetNil(nil, (n)->prev)) : \
    CheckNil(nil, p) ? \
        ((n)->next = (f), (f)->prev = (n), (f) = (n), SetNil(nil,(n)->prev)) : \
    ((p)==(l)) ? \
        ((l)->next = (n), (n)->prev = (l), (l) = (n), SetNil(nil, (n)->next)) : \
    (((!CheckNil(nil,p) && CheckNil(nil,(p)->next)) ? (0) : ((p)->next->prev = (n))), ((n)->next = (p)->next), ((p)->next = (n)), ((n)->prev = (p))))

#define DLLPushBack_NPZ(nil, f, l, n, next, prev) DLLInsert_NPZ(nil, f, l, l, n, next, prev)
#define DLLPushFront_NPZ(nil, f, l, n, next, prev) DLLInsert_NPZ(nil, l, f, f, n, prev, next)

#define DLLRemove_NPZ(nil, f, l, n, next, prev) ( \
    ((n) == (f) ? (f) = (n)->next : (0)), \
    ((n) == (l) ? (l) = (l)->prev : (0)), \
    (CheckNil(nil,(n)->prev) ? (0) : \
        ((n)->prev->next = (n)->next)), \
    (CheckNil(nil,(n)->next) ? (0) : \
        ((n)->next->prev = (n)->prev)))

//- gab : singly-linked, doubly-headed lists (queues)
#define SLLQueuePush_NZ(nil, f, l, n, next) ( \
    CheckNil(nil,f) ? \
        ((f) = (l) = (n), SetNil(nil,(n)->next)) \
    : \
        ((l)->next = (n), (l) = (n), SetNil(nil,(n)->next)))

#define SLLQueuePushFront_NZ(nil, f, l, n, next) ( \
    CheckNil(nil,f) ? \
        ((f) = (l) = (n), SetNil(nil,(n)->next)) \
    : \
        ((n)->next = (f), (f) = (n)))

#define SLLQueuePop_NZ(nil, f, l, next) ( \
    (f) == (l) ? \
        (SetNil(nil,f), SetNil(nil,l)) \
    : \
        ((f) = (f)->next))

//- gab : singly-linked, singly-headed lists (stacks)
#define SLLStackPush_N(f, n, next) ((n)->next=(f), (f)=(n))
#define SLLStackPop_N(f, next) ((f)=(f)->next)

//- gab : doubly-linked-list helpers
#define DLLInsert_NP(f, l, p, n, next, prev)            DLLInsert_NPZ(0, f, l, p, n, next, prev)
#define DLLPushBack_NP(f, l, n, next, prev)             DLLPushBack_NPZ(0, f, l, n, next, prev)
#define DLLPushFront_NP(f, l, n, next, prev)            DLLPushFront_NPZ(0, f, l, n, next, prev)
#define DLLRemove_NP(f, l, n, next, prev)               DLLRemove_NPZ(0, f, l, n, next, prev)

#define DLLInsert(f, l, p, n)                           DLLInsert_NPZ(0, f, l, p, n, next, prev)
#define DLLPushBack(f, l, n)                            DLLPushBack_NPZ(0, f, l, n, next, prev)
#define DLLPushFront(f, l, n)                           DLLPushFront_NPZ(0, f, l, n, next, prev)
#define DLLRemove(f, l, n)                              DLLRemove_NPZ(0, f, l, n, next, prev)

//- gab : singly-linked, doubly-headed list helpers
#define SLLQueuePush_N(f, l, n, next)                   SLLQueuePush_NZ(0, f, l, n, next)
#define SLLQueuePushFront_N(f, l, n, next)              SLLQueuePushFront_NZ(0, f, l, n, next)
#define SLLQueuePop_N(f, l, next)                       SLLQueuePop_NZ(0, f, l, next)

#define SLLQueuePush(f, l, n)                           SLLQueuePush_NZ(0, f, l, n, next)
#define SLLQueuePushFront(f, l, n)                      SLLQueuePushFront_NZ(0, f, l, n, next)
#define SLLQueuePop(f, l)                               SLLQueuePop_NZ(0, f, l, next)

//- gab : singly-linked, singly-headed list helpers
#define SLLStackPush(f, n)                              SLLStackPush_N(f, n, next)
#define SLLStackPop(f)                                  SLLStackPop_N(f, next)

////////////////////////////////
//~ gab : address sanitizer markup

#if COMPILER_MSVC
    #if defined(__SANITIZE_ADDRESS__)
        #define ASAN_ENABLED 1
        #define ASAN_NO_ADDR __declspec(no_sanitize_address)
    #endif
#elif COMPILER_CLANG
    #if defined(__has_feature)
        #if __has_feature(address_sanitizer) || defined(__SANITIZE_ADDRESS__)
            #define ASAN_ENABLED 1
        #endif
    #endif
    #define ASAN_NO_ADDR   __attribute__((no_sanitize("address")))
    #define UBSAN_NO_ALIGN __attribute__((no_sanitize("alignment")))
#endif

#ifndef  ASAN_NO_ADDR
    #define ASAN_NO_ADDR
#endif

#ifndef  UBSAN_NO_ALIGN
    #define UBSAN_NO_ALIGN
#endif

#if ASAN_ENABLED
    C_LINKAGE void __asan_poison_memory_region(void const volatile *addr, size_t size);
    C_LINKAGE void __asan_unpoison_memory_region(void const volatile *addr, size_t size);
    # define AsanPoisonMemoryRegion(addr, size)   __asan_poison_memory_region((addr), (size))
    # define AsanUnpoisonMemoryRegion(addr, size) __asan_unpoison_memory_region((addr), (size))
#else
    #define AsanPoisonMemoryRegion(addr, size)   ((void)(addr), (void)(size))
    #define AsanUnpoisonMemoryRegion(addr, size) ((void)(addr), (void)(size))
#endif

////////////////////////////////
//~ gab : misc helper macros

#define Stringify_(S) #S
#define Stringify(S) Stringify_(S)

#define Glue_(A, B) A##B
#define Glue(A, B) Glue_(A,B)

#define ArrayCount(a) (sizeof(a) / sizeof((a)[0]))

#define CeilIntegerDiv(a, b) (((a) + (b) - 1) / (b))

#define Swap(T, a, b) do { T t__ = a; a = b; b = t__; } while(0)

#if ARCH_64BIT
    #define IntFromPtr(ptr) ((u64)(ptr))
#elif ARCH_32BIT
    #define IntFromPtr(ptr) ((u32)(ptr))
#else
    #error Missing pointer-to-integer cast for this architecture.
#endif

#define PtrFromInt(i) (void*)(i)

#define Compose64Bit(a, b)  ((((u64)a) << 32) | ((u64)b))
#define Compose32Bit(a, b)  ((((u32)a) << 16) | ((u32)b))
#define AlignPow2(x, b)     (((x) + (b) - 1) & (~((b) - 1)))
#define AlignDownPow2(x, b) ((x) & (~((b) - 1)))
#define AlignPadPow2(x, b)  ((0 - (x)) & ((b) - 1))
#define IsPow2(x)           (((x) != 0) && ((x) & ((x) - 1)) == 0)
#define IsPow2OrZero(x)     ((((x) - 1) & (x)) == 0)

#define ExtractBit(word, idx) (((word) >> (idx)) & 1)
#define Extract8(word, pos)   (((word) >> ((pos)*8))  & max_U8)
#define Extract16(word, pos)  (((word) >> ((pos)*16)) & max_U16)
#define Extract32(word, pos)  (((word) >> ((pos)*32)) & max_U32)

#if LANG_CPP
    #define zero_struct {}
#else
    # define zero_struct {0}
#endif

#if COMPILER_MSVC && COMPILER_MSVC_YEAR < 2015
    #define this_function_name "unknown"
#else
    #define this_function_name __func__
#endif

////////////////////////////////
//~ gab : text 2D coordinates & ranges

struct TxtPt
{
    i64 line;
    i64 column;
};

struct TxtRng
{
    TxtPt min;
    TxtPt max;
};

////////////////////////////////
//~ gab : globally unique ids

union Guid
{
    struct
    {
        u32 data1;
        u16 data2;
        u16 data3;
        u8  data4[8];
    };
    u8 v[16];
};
StaticAssert(sizeof(Guid) == 16, g_guid_size_check);

////////////////////////////////
//~ gab : Text 2D Coordinate/Range Functions

TxtPt txt_pt(i64 line, i64 column);
bool txt_pt_match(TxtPt a, TxtPt b);
bool txt_pt_less_than(TxtPt a, TxtPt b);
TxtPt txt_pt_min(TxtPt a, TxtPt b);
TxtPt txt_pt_max(TxtPt a, TxtPt b);
TxtRng txt_rng(TxtPt min, TxtPt max);
TxtRng txt_rng_intersect(TxtRng a, TxtRng b);
TxtRng txt_rng_union(TxtRng a, TxtRng b);
bool txt_rng_contains(TxtRng r, TxtPt pt);

////////////////////////////////
//~ gab : time functions

DenseTime dense_time_from_date_time(DateTime date_time);
DateTime  date_time_from_dense_time(DenseTime time);
DateTime  date_time_from_micro_seconds(u64 time);
DateTime  date_time_from_unix_time(u64 unix_time);

////////////////////////////////
//~ gab : @per_os_impl platform time functions

u64 now_time_us(void);
u32 now_time_unix(void);
DateTime now_time_universal(void);
DateTime universal_from_local_time(DateTime *dt);
DateTime local_from_universal_time(DateTime *dt);
void sleep_ms(u32 ms);

////////////////////////////////
//~ rjf: @per_os_impl Platform GUID Functions

Guid make_guid(void);

#endif // BASE_CORE_H