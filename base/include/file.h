#ifndef BASE_FILES_H
#define BASE_FILES_H

#include "math.h"
#include "string.h"

enum FileIterFlags
{
	FileIterFlag_SkipFolders     = (1 << 0),
    FileIterFlag_SkipFiles       = (1 << 1),
    FileIterFlag_SkipHiddenFiles = (1 << 2),
    FileIterFlag_Done            = (1 << 31),
};

struct FileIter
{
    FileIterFlags flags;
    u8 memory[800];
};

struct FileInfo
{
    String8 name;
    FileProperties props;
};

struct FileID
{
	u64 v[3];
};

struct File
{
	u64 u64[1];
};

struct FileMap
{
	u64 u64[1];
};

////////////////////////////////
//~ gab : handle type functions

File file_zero(void);
bool file_match(File a, File b);

////////////////////////////////
//~ gab : filesystem helpers 

String8 data_from_file_path(Arena *arena, String8 path);
bool write_data_to_file_path(String8 path, String8 data);
bool write_data_list_to_file_path(String8 path, String8List list);
bool append_data_to_file_path(String8 path, String8 data);
FileID  id_from_file_path(String8 path);
i64 file_id_compare(FileID a, FileID b);
String8 string_from_file_range(Arena *arena, File file, Rng1u64 range);
String8 file_read_cstring(Arena *arena, File file, u64 off);

////////////////////////////////
//~ gab : @per_os_impl file_system (implemented per-os)

//- gab : files
File file_open(AccessFlags flags, String8 path);
void file_close(File file);
u64 file_read(File file, Rng1u64 rng, void *out_data);
#define file_read_struct(f, off, ptr) file_read((f), rng_1u64((off), (off)+sizeof(*(ptr))), (ptr))
u64 file_write(File file, Rng1u64 rng, void *data);
bool file_set_times(File file, DateTime time);
FileProperties properties_from_file(File file);
FileID id_from_file(File file);
bool file_reserve_size(File file, u64 size);
bool delete_file_at_path(String8 path);
bool copy_file_path(String8 dst, String8 src);
bool move_file_path(String8 dst, String8 src);
String8 full_path_from_path(Arena *arena, String8 path);
bool file_path_exists(String8 path);
bool folder_path_exists(String8 path);
FileProperties properties_from_file_path(String8 path);

//- gab : file maps
FileMap file_map_open(AccessFlags flags, File file);
void file_map_close(FileMap map);
void* file_map_view_open(FileMap map, AccessFlags flags, Rng1u64 range);
void file_map_view_close(FileMap map, void *ptr, Rng1u64 range);

//- gab : directory iteration
FileIter *file_iter_begin(Arena *arena, String8 path, FileIterFlags flags);
bool file_iter_next(Arena *arena, FileIter *iter, FileInfo *info_out);
void file_iter_end(FileIter *iter);

//- gab : directory creation
bool make_directory(String8 path);

#endif // BASE_FILES_H