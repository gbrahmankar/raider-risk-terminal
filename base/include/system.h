#ifndef BASE_SYSTEM_H
#define BASE_SYSTEM_H

#include "core.h"
#include "string.h"

struct SystemInfo
{
    u32 logical_processor_count;
    u64 page_size;
    u64 large_page_size;
    u64 allocation_granularity;
    String8 machine_name;
};

////////////////////////////////
//~ gab : @per_os_impl system info

SystemInfo *get_system_info(void);

#endif // BASE_SYSTEM_H