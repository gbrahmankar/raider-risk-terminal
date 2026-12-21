#include "../include/arena.h"
#include "../include/log.h"
#include "../include/thread_context.h"

////////////////////////////////
//~ gab : thread-locals

thread_static Log *log_active = 0;

////////////////////////////////
//~ gab : log creation/selection

Log *log_alloc(void)
{
    ArenaParams params = {};
    params.name = (char *)"log";
    Arena *arena = arena_alloc(&params);
    Log *log = push_array(arena, Log, 1);
    log->arena = arena;
    return log;
}

void log_release(Log *log)
{
    arena_release(log->arena);
}

void log_select(Log *log)
{
    log_active = log;
}

////////////////////////////////
//~ gab : log building

void log_msg(LogMsgKind kind, String8 string)
{
    if (log_active != 0 && log_active->top_scope != 0)
    {
        String8 string_copy = push_str8_copy(log_active->arena, string);
        str8_list_push(log_active->arena, &log_active->top_scope->strings[kind], string_copy);
    }
}

void log_msgf(LogMsgKind kind, char *fmt, ...)
{
    if (log_active != 0)
    {
        Temp scratch = scratch_begin(0, 0);
        va_list args;
        va_start(args, fmt);
        String8 string = push_str8fv(scratch.arena, fmt, args);
        log_msg(kind, string);
        va_end(args);
        scratch_end(scratch);
    }
}

////////////////////////////////
//~ gab : log scopes

void log_scope_begin(void)
{
    if (log_active != 0)
    {
        u64 pos = arena_pos(log_active->arena);
        LogScope *scope = push_array(log_active->arena, LogScope, 1);
        scope->pos = pos;
        SLLStackPush(log_active->top_scope, scope);
    }
}

LogScopeResult log_scope_end(Arena *arena)
{
    // NOTE(gab): raddbg re-indents the joined text by {}/[]/() depth
    // (indented_from_string); here the text is returned as logged.
    LogScopeResult result = {};
    if (log_active != 0)
    {
        LogScope *scope = log_active->top_scope;
        if (scope != 0)
        {
            SLLStackPop(log_active->top_scope);
            if (arena != 0)
            {
                for EachEnumVal(LogMsgKind, kind)
                {
                    result.strings[kind] = str8_list_join(arena, &scope->strings[kind], 0);
                }
            }
            arena_pop_to(log_active->arena, scope->pos);
        }
    }
    return result;
}
