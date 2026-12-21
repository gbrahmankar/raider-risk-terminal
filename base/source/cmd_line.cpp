#include "../include/arena.h"
#include "../include/cmd_line.h"

////////////////////////////////
//~ gab : command line parsing functions

CmdLineOpt** cmd_line_slot_from_string(CmdLine *cmd_line, String8 string)
{
    CmdLineOpt **slot = 0;
    if (cmd_line->option_table_size != 0)
    {
        u64 hash = u64_hash_from_str8(string);
        u64 bucket = hash % cmd_line->option_table_size;
        slot = &cmd_line->option_table[bucket];
    }
    return slot;
}

CmdLineOpt* cmd_line_opt_from_slot(CmdLineOpt **slot, String8 string)
{
    CmdLineOpt *result = 0;
    if (slot != 0)
    {
        for (CmdLineOpt *var = *slot; var; var = var->hash_next)
        {
            if (str8_match(string, var->string, (StringMatchFlags)0))
            {
                result = var;
                break;
            }
        }
    }
    return result;
}

void cmd_line_push_opt(CmdLineOptList *list, CmdLineOpt *var)
{
    SLLQueuePush(list->first, list->last, var);
    list->count += 1;
}

CmdLineOpt* cmd_line_insert_opt(Arena *arena, CmdLine *cmd_line, String8 string, String8List values)
{
    CmdLineOpt *var = 0;
    CmdLineOpt **slot = cmd_line_slot_from_string(cmd_line, string);
    CmdLineOpt *existing_var = cmd_line_opt_from_slot(slot, string);
    if (existing_var != 0)
    {
        var = existing_var;
    }
    else
    {
        var = push_array(arena, CmdLineOpt, 1);
        var->hash_next = *slot;
        var->hash = u64_hash_from_str8(string);
        var->string = push_str8_copy(arena, string);
        var->value_strings = values;
        StringJoin join = {};
        join.pre = str8_lit("");
        join.sep = str8_lit(",");
        join.post = str8_lit("");
        var->value_string = str8_list_join(arena, &var->value_strings, &join);
        *slot = var;
        cmd_line_push_opt(&cmd_line->options, var);
    }
    return var;
}

CmdLine cmd_line_from_string_list(Arena *arena, String8List command_line)
{
    CmdLine parsed = {};
    parsed.option_table_size = 64;
    parsed.option_table = push_array(arena, CmdLineOpt *, parsed.option_table_size);
    if (command_line.first == 0)
    {
        return parsed;
    }
    parsed.exe_name = command_line.first->string;

    //- gab : parse options / inputs
    bool after_passthrough_option = 0;
    bool first_passthrough = 1;
    for (String8Node *node = command_line.first->next, *next = 0; node != 0; node = next)
    {
        next = node->next;

        // gab : look at --, -, or / (only on windows) at the start of an
        // argument to determine if it's a flag option. all arguments after a
        // single "--" (with no trailing string on the command line) will be
        // considered as passthrough input strings.
        bool is_option = 0;
        String8 option_name = node->string;
        if (!after_passthrough_option)
        {
            is_option = 1;
            if (str8_match(node->string, str8_lit("--"), (StringMatchFlags)0))
            {
                after_passthrough_option = 1;
                is_option = 0;
            }
            else if (str8_match(str8_prefix(node->string, 2), str8_lit("--"), (StringMatchFlags)0))
            {
                option_name = str8_skip(option_name, 2);
            }
            else if (str8_match(str8_prefix(node->string, 1), str8_lit("-"), (StringMatchFlags)0))
            {
                option_name = str8_skip(option_name, 1);
            }
#if OS_WINDOWS
            else if (str8_match(str8_prefix(node->string, 1), str8_lit("/"), (StringMatchFlags)0))
            {
                option_name = str8_skip(option_name, 1);
            }
#endif
            else
            {
                is_option = 0;
            }
        }

        //- gab : string is an option
        if (is_option)
        {
            // gab : unpack option prefix
            bool has_values = 0;
            u64 value_signifier_position1 = str8_find_needle(option_name, 0, str8_lit(":"), (StringMatchFlags)0);
            u64 value_signifier_position2 = str8_find_needle(option_name, 0, str8_lit("="), (StringMatchFlags)0);
            u64 value_signifier_position = Min(value_signifier_position1, value_signifier_position2);
            String8 value_portion_this_string = str8_skip(option_name, value_signifier_position + 1);
            if (value_signifier_position < option_name.length)
            {
                has_values = 1;
            }
            option_name = str8_prefix(option_name, value_signifier_position);

            // gab : parse option's values
            String8List values = {};
            if (has_values)
            {
                for (String8Node *n = node; n; n = n->next)
                {
                    next = n->next;
                    String8 string = n->string;
                    if (n == node)
                    {
                        string = value_portion_this_string;
                    }
                    u8 splits[] = { ',' };
                    String8List values_in_this_string = str8_split(arena, string, splits, ArrayCount(splits), (StringSplitFlags)0);
                    for (String8Node *sub_val = values_in_this_string.first; sub_val; sub_val = sub_val->next)
                    {
                        str8_list_push(arena, &values, sub_val->string);
                    }
                    if (!str8_match(str8_postfix(n->string, 1), str8_lit(","), (StringMatchFlags)0) &&
                        (n != node || value_portion_this_string.length != 0))
                    {
                        break;
                    }
                }
            }

            // gab : store
            cmd_line_insert_opt(arena, &parsed, option_name, values);
        }

        //- gab : default path - treat as a passthrough input
        else if (!str8_match(node->string, str8_lit("--"), (StringMatchFlags)0) || !first_passthrough)
        {
            str8_list_push(arena, &parsed.inputs, node->string);
            first_passthrough = 0;
        }
    }

    //- gab : fill argc/argv
    parsed.argc = command_line.node_count;
    parsed.argv = push_array(arena, char *, parsed.argc);
    {
        u64 idx = 0;
        for (String8Node *n = command_line.first; n != 0; n = n->next)
        {
            parsed.argv[idx] = (char *)push_str8_copy(arena, n->string).data;
            idx += 1;
        }
    }

    return parsed;
}

CmdLineOpt* cmd_line_opt_from_string(CmdLine *cmd_line, String8 name)
{
    return cmd_line_opt_from_slot(cmd_line_slot_from_string(cmd_line, name), name);
}

String8List cmd_line_strings(CmdLine *cmd_line, String8 name)
{
    String8List result = {};
    CmdLineOpt *var = cmd_line_opt_from_string(cmd_line, name);
    if (var != 0)
    {
        result = var->value_strings;
    }
    return result;
}

String8 cmd_line_string(CmdLine *cmd_line, String8 name)
{
    String8 result = {};
    CmdLineOpt *var = cmd_line_opt_from_string(cmd_line, name);
    if (var != 0)
    {
        result = var->value_string;
    }
    return result;
}

bool cmd_line_has_flag(CmdLine *cmd_line, String8 name)
{
    CmdLineOpt *var = cmd_line_opt_from_string(cmd_line, name);
    return (var != 0);
}

bool cmd_line_has_argument(CmdLine *cmd_line, String8 name)
{
    CmdLineOpt *var = cmd_line_opt_from_string(cmd_line, name);
    return (var != 0 && var->value_strings.node_count > 0);
}
