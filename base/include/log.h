#ifndef BASE_LOG_H
#define BASE_LOG_H

#include "core.h"
#include "string.h"

struct Arena;

////////////////////////////////
//~ gab : log types

enum LogMsgKind
{
    LogMsgKind_Info,
    LogMsgKind_UserError,
    LogMsgKind_COUNT
};

struct LogScope
{
    LogScope *next;
    u64 pos;
    String8List strings[LogMsgKind_COUNT];
};

struct LogScopeResult
{
    String8 strings[LogMsgKind_COUNT];
};

struct Log
{
    Arena *arena;
    LogScope *top_scope;
};

////////////////////////////////
//~ gab : log creation/selection
//
// the selected log is per-thread; each thread that wants to log needs its own
// log_alloc + log_select.

Log *log_alloc(void);
void log_release(Log *log);
void log_select(Log *log);

////////////////////////////////
//~ gab : log building
//
// messages only get stored while a scope is open (log_scope_begin/end).

void log_msg(LogMsgKind kind, String8 string);
void log_msgf(LogMsgKind kind, char *fmt, ...);
#define log_info(s)          log_msg(LogMsgKind_Info, (s))
#define log_infof(...)       log_msgf(LogMsgKind_Info, __VA_ARGS__)
#define log_user_error(s)    log_msg(LogMsgKind_UserError, (s))
#define log_user_errorf(...) log_msgf(LogMsgKind_UserError, __VA_ARGS__)

#define LogInfoNamedBlock(s)    DeferLoop(log_infof("%.*s:\n{\n", (int)(s).length, (s).data), log_infof("}\n"))
#define LogInfoNamedBlockF(...) DeferLoop((log_infof(__VA_ARGS__), log_infof(":\n{\n")), log_infof("}\n"))

////////////////////////////////
//~ gab : log scopes

void log_scope_begin(void);
LogScopeResult log_scope_end(Arena *arena);

#endif // BASE_LOG_H
