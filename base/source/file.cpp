#include "../include/arena.h"
#include "../include/file.h"
#include "../include/string.h"
#include "../include/thread_context.h"

////////////////////////////////
//~ gab : handle type functions

File file_zero(void)
{
    File f = {};
    return f;
}

bool file_match(File a, File b)
{
    bool result = MemoryMatchStruct(&a, &b);
    return result;
}

////////////////////////////////
//~ gab : filesystem helpers (implemented once, on top of the per-os layer)

String8 data_from_file_path(Arena *arena, String8 path)
{
    File file = file_open((AccessFlags)(AccessFlag_Read|AccessFlag_ShareRead), path);
    FileProperties props = properties_from_file(file);
    String8 data = string_from_file_range(arena, file, rng_1u64(0, props.size));
    file_close(file);
    return data;
}

bool write_data_to_file_path(String8 path, String8 data)
{
    bool good = 0;
    File file = file_open(AccessFlag_Write, path);
    if (!file_match(file, file_zero()))
    {
        u64 bytes_written = file_write(file, rng_1u64(0, data.length), data.data);
        good = (bytes_written == data.length);
        file_close(file);
    }
    return good;
}

bool write_data_list_to_file_path(String8 path, String8List list)
{
    // NOTE(gab): raddbg batches nodes through a 64KB ring buffer here (base_ring);
    // writing node-by-node gives the same result without that dependency.
    bool good = 0;
    File file = file_open(AccessFlag_Write, path);
    if (!file_match(file, file_zero()))
    {
        u64 file_off = 0;
        for (String8Node *n = list.first; n != 0; n = n->next)
        {
            u64 bytes_written = file_write(file, rng_1u64(file_off, file_off + n->string.length), n->string.data);
            file_off += bytes_written;
            if (bytes_written != n->string.length)
            {
                break;
            }
        }
        good = (file_off == list.total_length);
        file_close(file);
    }
    return good;
}

bool append_data_to_file_path(String8 path, String8 data)
{
    bool good = 0;
    if (data.length != 0)
    {
        File file = file_open((AccessFlags)(AccessFlag_Write|AccessFlag_Append), path);
        if (!file_match(file, file_zero()))
        {
            u64 pos = properties_from_file(file).size;
            u64 bytes_written = file_write(file, rng_1u64(pos, pos + data.length), data.data);
            good = (bytes_written == data.length);
            file_close(file);
        }
    }
    return good;
}

FileID id_from_file_path(String8 path)
{
    File file = file_open((AccessFlags)(AccessFlag_Read|AccessFlag_ShareRead), path);
    FileID id = id_from_file(file);
    file_close(file);
    return id;
}

i64 file_id_compare(FileID a, FileID b)
{
    i64 cmp = MemoryCompare((void*)&a.v[0], (void*)&b.v[0], sizeof(a.v));
    return cmp;
}

String8 string_from_file_range(Arena *arena, File file, Rng1u64 range)
{
    u64 pre_pos = arena_pos(arena);
    String8 result;
    u64 size = dim_1u64(range);
    result.data = push_array_no_zero(arena, u8, size);
    u64 actual_read_size = file_read(file, range, result.data);
    if (actual_read_size < size)
    {
        arena_pop_to(arena, pre_pos + actual_read_size);
    }
    result.length = (u32)actual_read_size;
    return result;
}

String8 file_read_cstring(Arena *arena, File file, u64 off)
{
    Temp scratch = scratch_begin(&arena, 1);
    String8List block_list = {};
    for (u64 cursor = off, stride = 256;; cursor += stride)
    {
        u8 *raw_block = push_array_no_zero(scratch.arena, u8, stride);
        u64 read_size = file_read(file, rng_1u64(cursor, cursor + stride), raw_block);
        String8 block = str8_cstring_capped((char *)raw_block, (char *)raw_block + read_size);
        str8_list_push(scratch.arena, &block_list, block);
        if (read_size != stride || (block.length + 1 <= read_size && block.data[block.length] == 0))
        {
            break;
        }
    }
    String8 result = str8_list_join(arena, &block_list, 0);
    scratch_end(scratch);
    return result;
}
