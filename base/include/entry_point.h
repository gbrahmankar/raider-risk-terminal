#ifndef BASE_ENTRY_POINT_H
#define BASE_ENTRY_POINT_H

#include "core.h"

struct CmdLine;

////////////////////////////////
//~ gab : base entry points
//
// the os layer (wmain in core_win32.cpp) sets up os state and the main thread
// context, then calls main_thread_base_entry_point, which parses the command
// line and calls into entry_point.

void main_thread_base_entry_point(int argc, char **argv);
void supplement_thread_base_entry_point(void (*entry_point)(void *params), void *params);
u64 update_tick_idx(void);
bool update(void);

////////////////////////////////
//~ gab : program entry point
//
// NOTE(gab): defined by the target program (see source/main.cpp).

void entry_point(CmdLine *cmdline);

#endif // BASE_ENTRY_POINT_H
