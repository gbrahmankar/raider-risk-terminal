#ifndef BASE_ARENA_H
#define BASE_ARENA_H

#include "core.h"

////////////////////////////////
//~ gab : arena types

#define ARENA_HEADER_SIZE 128

enum ArenaFlags
{
    ArenaFlag_NoChain    = (1<<0),
    ArenaFlag_LargePages = (1<<1),
};

global ArenaFlags arena_default_flags = (ArenaFlags)0;
global u64 arena_default_reserve_size = MB(64);
global u64 arena_default_commit_size  = KB(64);

struct ArenaParams
{
    const char *name;

    u64 reserve_size = arena_default_reserve_size;
    u64 commit_size = arena_default_commit_size;
    void *optional_backing_buffer = nullptr;

    ArenaFlags flags = arena_default_flags;

    const char *allocation_site_file = __FILE__;
    int allocation_site_line = __LINE__;
};

struct Arena
{
    const char *name;

    Arena *prev;    // previous arena in chain
    Arena *current; // current arena in chain

    ArenaFlags flags;

    u64 commit_size;
    u64 reserve_size;

    u64 base_pos;
    u64 pos;

    u64 commit;
    u64 reserve;

    const char *allocation_site_file;
    int allocation_site_line;

#if ARENA_FREE_LIST
    Arena *free_last;
#endif

#if ARENA_TABLE_DEBUG
    struct ArenaTableNode *table_node;
#endif
};
StaticAssert(sizeof(Arena) <= ARENA_HEADER_SIZE, arena_header_size_check);

struct Temp
{
    Arena *arena;
    u64 pos;
};

////////////////////////////////
//~ gab : arena functions

//- gab : arena creation/destruction
Arena* arena_alloc(const ArenaParams *params);
void arena_release(Arena *arena);

//- gab : arena push/pop/pos core functions
void *arena_push(Arena *arena, u64 size, u64 align, bool zero);
u64   arena_pos(Arena *arena);
void  arena_pop_to(Arena *arena, u64 pos);

//- gab : arena push/pop helpers
void arena_clear(Arena *arena);
void arena_pop(Arena *arena, u64 amt);

//- gab : temporary arena scopes
Temp temp_begin(Arena *arena);
void temp_end(Temp temp);

//- gab : push helper macros
#define push_array_no_zero_aligned(a, T, c, align) (T *)arena_push((a), sizeof(T)*(c), (align), (0))
#define push_array_aligned(a, T, c, align) (T *)arena_push((a), sizeof(T)*(c), (align), (1))
#define push_array_no_zero(a, T, c) push_array_no_zero_aligned(a, T, c, Max(8, AlignOf(T)))
#define push_array(a, T, c) push_array_aligned(a, T, c, Max(8, AlignOf(T)))

#endif // BASE_ARENA_H