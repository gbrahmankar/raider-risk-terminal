#ifndef BASE_MEMORY_H
#define BASE_MEMORY_H

#include "core.h"

struct SharedMemory
{
    u64 u64[1];
};

////////////////////////////////
//~ gab : @per_os_impl platform memory allocation

//- gab : basic
void* reserve_memory(u64 size);
bool commit_memory(void *ptr, u64 size);
void decommit_memory(void *ptr, u64 size);
void release_memory(void *ptr, u64 size);

//- gab : large pages
void* reserve_memory_large(u64 size);
bool commit_memory_large(void *ptr, u64 size);

#endif // BASE_MEMORY_H