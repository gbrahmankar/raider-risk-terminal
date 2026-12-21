#ifndef BASE_COMMAND_LINE_H
#define BASE_COMMAND_LINE_H

#include "core.h"
#include "string.h"

////////////////////////////////
//~ gab : parsed command line types

struct CmdLineOpt
{
    CmdLineOpt *next;
    CmdLineOpt *hash_next;
    u64 hash;
    String8 string;
    String8List value_strings;
    String8 value_string;
};

struct CmdLineOptList
{
    u64 count;
    CmdLineOpt *first;
    CmdLineOpt *last;
};

struct CmdLine
{
    String8 exe_name;
    CmdLineOptList options;
    String8List inputs;
    u64 option_table_size;
    CmdLineOpt **option_table;
    u64 argc;
    char **argv;
};

////////////////////////////////
//~ gab : command line parsing functions

CmdLineOpt** cmd_line_slot_from_string(CmdLine *cmd_line, String8 string);
CmdLineOpt*  cmd_line_opt_from_slot(CmdLineOpt **slot, String8 string);
void         cmd_line_push_opt(CmdLineOptList *list, CmdLineOpt *var);
CmdLineOpt*  cmd_line_insert_opt(Arena *arena, CmdLine *cmd_line, String8 string, String8List values);
CmdLine      cmd_line_from_string_list(Arena *arena, String8List arguments);
CmdLineOpt*  cmd_line_opt_from_string(CmdLine *cmd_line, String8 name);
String8List  cmd_line_strings(CmdLine *cmd_line, String8 name);
String8      cmd_line_string(CmdLine *cmd_line, String8 name);
bool         cmd_line_has_flag(CmdLine *cmd_line, String8 name);
bool         cmd_line_has_argument(CmdLine *cmd_line, String8 name);

#endif // BASE_COMMAND_LINE_H
