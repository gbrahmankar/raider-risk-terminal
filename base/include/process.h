#ifndef BASE_PROCESS_H
#define BASE_PROCESS_H

#include "core.h"
#include "string.h"

struct ProcessInfo
{
    u32 pid;
    bool large_pages_allowed;
    String8 binary_file_path; // full path of the executable
    String8 binary_path;      // folder containing the executable
    String8 initial_path;
    String8 user_program_data_path;
    String8List module_load_paths;
    String8List environment;
};

////////////////////////////////
//~ gab : @per_os_impl process info

ProcessInfo *get_process_info(void);
String8 get_current_path(Arena *arena);

#endif // BASE_PROCESS_H