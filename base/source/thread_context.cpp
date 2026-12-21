#include "../include/arena.h"
#include "../include/core.h"
#include "../include/string.h"
#include "../include/thread_context.h"

////////////////////////////////
//~ gab : globals

thread_static TCTX *tctx_thread_local;

TCTX *tctx_alloc(void)
{
    ArenaParams arena_params;
    Arena *arena_0 = arena_alloc(&arena_params);
    Arena *arena_1 = arena_alloc(&arena_params);

    TCTX *tctx = push_array(arena_0, TCTX, 1);
    tctx->arenas[0] = arena_0;
    tctx->arenas[1] = arena_1;

    return tctx;
}

void tctx_release(TCTX *tctx)
{
    arena_release(tctx->arenas[1]);
    arena_release(tctx->arenas[0]);
}

void tctx_select(TCTX *tctx)
{
    tctx_thread_local = tctx;
}

TCTX *tctx_selected(void)
{
    return tctx_thread_local;
}

//- gab : scratch arenas

Arena* tctx_get_scratch(Arena **conflicts, u64 count)
{
    TCTX *tctx = tctx_selected();
    Arena *result = 0;
    Arena **arena_ptr = tctx->arenas;
    for (u64 i = 0; i < ArrayCount(tctx->arenas); i += 1, arena_ptr += 1)
    {
        Arena **conflict_ptr = conflicts;
        bool has_conflict = 0;
        for (u64 j = 0; j < count; j += 1, conflict_ptr += 1)
        {
            if (*arena_ptr == *conflict_ptr)
            {
                has_conflict = 1;
                break;
            }
        }

        if (!has_conflict)
        {
            result = *arena_ptr;
            break;
        }
    }

    return result;
}

//- gab : thread names

void tctx_set_thread_name(String8 string)
{
    TCTX *tctx = tctx_selected();
    u64 length = ClampTop(string.length, sizeof(tctx->thread_name));
    MemoryCopy(tctx->thread_name, string.data, length);
    tctx->thread_name_length = length;
}

String8 tctx_get_thread_name()
{
    TCTX *tctx = tctx_selected();
    String8 result = str8(tctx->thread_name, tctx->thread_name_length);

    return result;
}

//- gab : thread source-locations

void tctx_write_srcloc(char *file_name, u64 line_number)
{
    TCTX *tctx = tctx_selected();
    tctx->file_name = file_name;
    tctx->line_number = line_number;
}

void tctx_read_srcloc(char **file_name, u64 *line_number)
{
    TCTX *tctx = tctx_selected();
    *file_name = tctx->file_name;
    *line_number = tctx->line_number;
}