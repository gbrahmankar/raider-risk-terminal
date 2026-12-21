#include "../include/arena.h"
#include "../include/cmd_line.h"
#include "../include/core.h"
#include "../include/entry_point.h"
#include "../include/string.h"
#include "../include/thread.h"
#include "../include/thread_context.h"

////////////////////////////////
//~ gab : globals

global u64 global_update_tick_idx = 0;

////////////////////////////////
//~ gab : base entry points

void main_thread_base_entry_point(int argc, char **argv)
{
    set_thread_name(str8_lit("main_thread"));
    Temp scratch = scratch_begin(0, 0);

    //- gab : parse command line
    String8List command_line_argument_strings = {};
    for (int idx = 0; idx < argc; idx += 1)
    {
        str8_list_push(scratch.arena, &command_line_argument_strings, str8_cstring(argv[idx]));
    }
    CmdLine cmdline = cmd_line_from_string_list(scratch.arena, command_line_argument_strings);

    //- gab : call into program entry point
    entry_point(&cmdline);

    scratch_end(scratch);
}

void supplement_thread_base_entry_point(void (*entry_point)(void *params), void *params)
{
    TCTX *tctx = tctx_alloc();
    tctx_select(tctx);
    entry_point(params);
    tctx_release(tctx);
}

u64 update_tick_idx(void)
{
    u64 result = ins_atomic_u64_eval(&global_update_tick_idx);
    return result;
}

bool update(void)
{
    ins_atomic_u64_inc_eval(&global_update_tick_idx);
    // NOTE(gab): no graphical frame layer yet; return 1 from here to keep a frame loop going.
    bool result = 0;
    return result;
}
