////////////////////////////////
//~ gab : modern windows sdk functions
//
// (we must dynamically link to them, since they can be missing in older sdks)

#include "..\..\..\include\os\win32\core_win32.h"
#include "..\..\..\include\arena.h"
#include "..\..\..\include\string.h"
#include "..\..\..\include\thread_context.h"

typedef HRESULT W32_SetThreadDescription_Type(HANDLE hThread, PCWSTR lpThreadDescription);
global W32_SetThreadDescription_Type *w32_SetThreadDescription_func = 0;
typedef bool W32_InitializeSynchronizationBarrier_Type(W32_SYNCHRONIZATION_BARRIER *lpBarrier, LONG lTotalThreads, LONG lSpinCount);
global W32_InitializeSynchronizationBarrier_Type *w32_InitializeSynchronizationBarrier_func = 0;
typedef bool W32_DeleteSynchronizationBarrier_Type(W32_SYNCHRONIZATION_BARRIER *lpBarrier);
global W32_DeleteSynchronizationBarrier_Type *w32_DeleteSynchronizationBarrier_func = 0;
typedef bool W32_EnterSynchronizationBarrier_Type(W32_SYNCHRONIZATION_BARRIER *lpBarrier, DWORD dwFlags);
global W32_EnterSynchronizationBarrier_Type *w32_EnterSynchronizationBarrier_func = 0;
global RIO_EXTENSION_FUNCTION_TABLE w32_rio_functions = {0};

////////////////////////////////
//~ gab : file info conversion helpers

FilePropertyFlags w32_file_property_flags_from_dwFileAttributes(DWORD dwFileAttributes)
{
    u32 flags = 0;
    if(dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
    {
        flags |= FilePropertyFlags::FilePropertyFlag_IsFolder;
    }
    return (FilePropertyFlags)flags;
}

void w32_file_properties_from_attribute_data(FileProperties *properties, WIN32_FILE_ATTRIBUTE_DATA *attributes)
{
    properties->size = Compose64Bit(attributes->nFileSizeHigh, attributes->nFileSizeLow);
    w32_dense_time_from_file_time(&properties->created, &attributes->ftCreationTime);
    w32_dense_time_from_file_time(&properties->modified, &attributes->ftLastWriteTime);
    properties->flags = w32_file_property_flags_from_dwFileAttributes(attributes->dwFileAttributes);
}

////////////////////////////////
//~ gab : time conversion helpers

void w32_date_time_from_system_time(DateTime *out, SYSTEMTIME *in)
{
    out->year    = in->wYear;
    out->mon     = in->wMonth - 1;
    out->wday    = in->wDayOfWeek;
    out->day     = in->wDay;
    out->hour    = in->wHour;
    out->min     = in->wMinute;
    out->sec     = in->wSecond;
    out->msec    = in->wMilliseconds;
}

void w32_system_time_from_date_time(SYSTEMTIME *out, DateTime *in)
{
    out->wYear         = (WORD)(in->year);
    out->wMonth        = in->mon + 1;
    out->wDay          = in->day;
    out->wHour         = in->hour;
    out->wMinute       = in->min;
    out->wSecond       = in->sec;
    out->wMilliseconds = in->msec;
}

void w32_dense_time_from_file_time(DenseTime *out, FILETIME *in)
{
    SYSTEMTIME systime = {0};
    FileTimeToSystemTime(in, &systime);
    DateTime date_time = {0};
    w32_date_time_from_system_time(&date_time, &systime);
    *out = dense_time_from_date_time(date_time);
}

u32 w32_sleep_ms_from_endt_us(u64 endt_us)
{
    u32 sleep_ms = 0;
    if (endt_us == max_u64)
    {
        sleep_ms = INFINITE;
    }
    else
    {
        u64 begint = now_time_us();
        if (begint < endt_us)
        {
            u64 sleep_us = endt_us - begint;
            sleep_ms = (u32)((sleep_us + 999)/1000);
        }
    }

    return sleep_ms;
}

internal u32 w32_unix_time_from_file_time(FILETIME file_time)
{
    u64 win32_time = ((u64)file_time.dwHighDateTime << 32) | file_time.dwLowDateTime;
    u64 unix_time64 = ((win32_time - 0x19DB1DED53E8000ULL) / 10000000);

    Assert(unix_time64 <= max_u32);
    u32 unix_time32 = (u32)unix_time64;

    return unix_time32;
}

////////////////////////////////
//~ gab : entity functions

W32_Entity* w32_entity_alloc(W32_EntityKind kind)
{
    W32_Entity *result = 0;

    EnterCriticalSection(&w32_state.entity_mutex);
    {
        result = w32_state.entity_free;
        if (result)
        {
            SLLStackPop(w32_state.entity_free);
        }
        else
        {
            result = push_array_no_zero(w32_state.entity_arena, W32_Entity, 1);
        }

        MemoryZeroStruct(result);
    }
    LeaveCriticalSection(&w32_state.entity_mutex);

    result->kind = kind;
    return result;
}

void w32_entity_release(W32_Entity *entity)
{
    entity->kind = W32_EntityKind_Null;
    EnterCriticalSection(&w32_state.entity_mutex);
    SLLStackPush(w32_state.entity_free, entity);
    LeaveCriticalSection(&w32_state.entity_mutex);
}

////////////////////////////////
//~ gab : thread entry point

DWORD w32_thread_entry_point(void *ptr)
{
    W32_Entity *entity = (W32_Entity *)ptr;
    ThreadEntryPointFunctionType *func = entity->thread.func;
    void *thread_ptr = entity->thread.ptr;
    supplement_thread_base_entry_point(func, thread_ptr);
    return 0;
}

////////////////////////////////
//~ gab : @per_os_impl platform time functions

u64 now_time_us(void)
{
    u64 result = 0;
    LARGE_INTEGER large_int_counter;
    if (QueryPerformanceCounter(&large_int_counter))
    {
        result = (large_int_counter.QuadPart*Million(1) )/ w32_state.microsecond_resolution;
    }
    return result;
}

u32 now_time_unix(void)
{
    FILETIME file_time;
    GetSystemTimeAsFileTime(&file_time);
    u32 unix_time = w32_unix_time_from_file_time(file_time);
    return unix_time;
}

DateTime now_time_universal(void)
{
    SYSTEMTIME systime = {0};
    GetSystemTime(&systime);
    DateTime result = {0};
    w32_date_time_from_system_time(&result, &systime);
    return result;
}

DateTime universal_from_local_time(DateTime *date_time)
{
    SYSTEMTIME systime = {0};
    w32_system_time_from_date_time(&systime, date_time);

    FILETIME ftime = {0};
    SystemTimeToFileTime(&systime, &ftime);

    FILETIME ftime_local = {0};
    LocalFileTimeToFileTime(&ftime, &ftime_local);
    FileTimeToSystemTime(&ftime_local, &systime);

    DateTime result = {0};
    w32_date_time_from_system_time(&result, &systime);

    return result;
}

DateTime local_from_universal_time(DateTime *date_time)
{
    SYSTEMTIME systime = {0};
    w32_system_time_from_date_time(&systime, date_time);
    FILETIME ftime = {0};
    SystemTimeToFileTime(&systime, &ftime);
    FILETIME ftime_local = {0};
    FileTimeToLocalFileTime(&ftime, &ftime_local);
    FileTimeToSystemTime(&ftime_local, &systime);
    DateTime result = {0};
    w32_date_time_from_system_time(&result, &systime);
    return result;
}

void sleep_ms(u32 msec)
{
    Sleep(msec);
}

////////////////////////////////
//~ gab : @per_os_impl platform GUID functions

Guid make_guid(void)
{
    Guid result;
    MemoryZeroStruct(&result);
    UUID uuid;
    RPC_STATUS rpc_status = UuidCreate(&uuid);
    if(rpc_status == RPC_S_OK)
    {
        result.data1 = uuid.Data1;
        result.data2 = uuid.Data2;
        result.data3 = uuid.Data3;
        MemoryCopyArray(result.data4, uuid.Data4);
    }
    return result;
}

////////////////////////////////
//~ gab : @per_os_impl system info

SystemInfo* get_system_info()
{
    return &w32_state.system_info;
}

////////////////////////////////
//~ gab : @per_os_impl platform memory allocation

//- gab : basic

void* reserve_memory(u64 size)
{
    void *result = VirtualAlloc(0, size, MEM_RESERVE, PAGE_READWRITE);
    return result;
}

bool commit_memory(void *ptr, u64 size)
{
    bool result = (VirtualAlloc(ptr, size, MEM_COMMIT, PAGE_READWRITE) != 0);
    if (w32_rio_functions.RIORegisterBuffer)
    {
        // wine does not implement these functions
        w32_rio_functions.RIODeregisterBuffer(w32_rio_functions.RIORegisterBuffer((char*)ptr, size));
    }

    return result;
}

void decommit_memory(void *ptr, u64 size)
{
    VirtualFree(ptr, size, MEM_DECOMMIT);
}

void release_memory(void *ptr, u64 size)
{
    // NOTE(gab): size not used - not necessary on windows, but necessary for other OSes.
    VirtualFree(ptr, 0, MEM_RELEASE);
}

//- gab : large pages

void* reserve_memory_large(u64 size)
{
    // we commit on reserve because windows
    void *result = VirtualAlloc(0, size, MEM_RESERVE | MEM_COMMIT | MEM_LARGE_PAGES, PAGE_READWRITE);
    return result;
}

bool commit_memory_large(void *ptr, u64 size)
{
    return 1;
}

////////////////////////////////
//~ gab : @per_os_impl current thread info

u32 tid()
{
    DWORD id = GetCurrentThreadId();
    return (u32)id;
}

void set_platform_thread_name(String8 name)
{
    Temp scratch = scratch_begin(0, 0);

    // gab : windows 10 style
    if(w32_SetThreadDescription_func)
    {
        String16 name16 = str16_from_8(scratch.arena, name);
        HRESULT hr = w32_SetThreadDescription_func(GetCurrentThread(), (WCHAR*)name16.data);
        (void)hr;
    }

    // gab : raise-exception style
    {
        String8 name_copy = push_str8_copy(scratch.arena, name);

#pragma pack(push,8)
        struct THREADNAME_INFO
        {
            u32 dwType;     // Must be 0x1000.
            char *szName;   // Pointer to name (in user addr space).
            u32 dwThreadID; // Thread ID (-1=caller thread).
            u32 dwFlags;    // Reserved for future use, must be zero.
        };
#pragma pack(pop)

        THREADNAME_INFO info;
        info.dwType = 0x1000;
        info.szName = (char *)name_copy.data;
        info.dwThreadID = tid();
        info.dwFlags = 0;

#pragma warning(push)
#pragma warning(disable: 6320 6322)
        __try
        {
            RaiseException(0x406D1388, 0, sizeof(info) / sizeof(void *), (const ULONG_PTR *)&info);
        }

        __except (EXCEPTION_EXECUTE_HANDLER)
        {
        }
#pragma warning(pop)
    }

    scratch_end(scratch);
}

////////////////////////////////
//~ gab : @per_os_impl thread functions

Thread thread_launch(ThreadEntryPointFunctionType *f, void *p)
{
    W32_Entity *entity = w32_entity_alloc(W32_EntityKind_Thread);
    entity->thread.func = f;
    entity->thread.ptr = p;
    entity->thread.handle = CreateThread(0, 0, (LPTHREAD_START_ROUTINE)w32_thread_entry_point, entity, 0, &entity->thread.tid);
    Thread result = {IntFromPtr(entity)};
    return result;
}

bool thread_join(Thread thread, u64 endt_us)
{
    DWORD sleep_ms = w32_sleep_ms_from_endt_us(endt_us);
    W32_Entity *entity = (W32_Entity *)PtrFromInt(thread.u64[0]);
    DWORD wait_result = WAIT_OBJECT_0;
    if (entity != 0)
    {
        wait_result = WaitForSingleObject(entity->thread.handle, sleep_ms);
        CloseHandle(entity->thread.handle);
        w32_entity_release(entity);
    }

    return (wait_result == WAIT_OBJECT_0);
}

void thread_detach(Thread thread)
{
    W32_Entity *entity = (W32_Entity*)PtrFromInt(thread.u64[0]);
    if (entity != 0)
    {
        CloseHandle(entity->thread.handle);
        w32_entity_release(entity);
    }
}

////////////////////////////////
//~ gab : @per_os_impl synchronization primitive functions

//- gab : recursive mutexes
Mutex mutex_alloc(void)
{
    W32_Entity *entity = w32_entity_alloc(W32_EntityKind_Mutex);
    InitializeCriticalSection(&entity->mutex);
    Mutex result = {IntFromPtr(entity)};
    return result;
}

void mutex_release(Mutex mutex)
{
    W32_Entity *entity = (W32_Entity*)PtrFromInt(mutex.u64[0]);
    DeleteCriticalSection(&entity->mutex);
    w32_entity_release(entity);
}

void  mutex_take(Mutex mutex)
{
    W32_Entity *entity = (W32_Entity*)PtrFromInt(mutex.u64[0]);
    EnterCriticalSection(&entity->mutex);
}

void  mutex_drop(Mutex mutex)
{
    W32_Entity *entity = (W32_Entity*)PtrFromInt(mutex.u64[0]);
    LeaveCriticalSection(&entity->mutex);
}

//- gab : reader/writer mutexes
RWMutex rw_mutex_alloc(void)
{
    W32_Entity *entity = w32_entity_alloc(W32_EntityKind_RWMutex);
    InitializeSRWLock(&entity->rw_mutex);
    RWMutex result = {IntFromPtr(entity)};
    return result;
}

void rw_mutex_release(RWMutex rw_mutex)
{
    W32_Entity *entity = (W32_Entity*)PtrFromInt(rw_mutex.u64[0]);
    w32_entity_release(entity);
}

void rw_mutex_take(RWMutex rw_mutex, bool write_mode)
{
    W32_Entity *entity = (W32_Entity*)PtrFromInt(rw_mutex.u64[0]);
    if(write_mode)
    {
        AcquireSRWLockExclusive(&entity->rw_mutex);
    }
    else
    {
        AcquireSRWLockShared(&entity->rw_mutex);
    }
}

void rw_mutex_drop(RWMutex rw_mutex, bool write_mode)
{
    W32_Entity *entity = (W32_Entity*)PtrFromInt(rw_mutex.u64[0]);
    if(write_mode)
    {
        ReleaseSRWLockExclusive(&entity->rw_mutex);
    }
    else
    {
        ReleaseSRWLockShared(&entity->rw_mutex);
    }
}

//- gab : condition variables
CondVar cond_var_alloc(void)
{
    W32_Entity *entity = w32_entity_alloc(W32_EntityKind_ConditionVariable);
    InitializeConditionVariable(&entity->cv);
    CondVar result = {IntFromPtr(entity)};
    return result;
}

void cond_var_release(CondVar cv)
{
    W32_Entity *entity = (W32_Entity*)PtrFromInt(cv.u64[0]);
    w32_entity_release(entity);
}

bool cond_var_wait(CondVar cv, Mutex mutex, u64 endt_us)
{
    u32 sleep_ms = w32_sleep_ms_from_endt_us(endt_us);
    bool result = 0;
    if (sleep_ms > 0)
    {
        W32_Entity *entity = (W32_Entity*)PtrFromInt(cv.u64[0]);
        W32_Entity *mutex_entity = (W32_Entity*)PtrFromInt(mutex.u64[0]);
        result = SleepConditionVariableCS(&entity->cv, &mutex_entity->mutex, sleep_ms);
    }

    return result;
}

bool cond_var_wait_rw(CondVar cv, RWMutex mutex_rw, bool write_mode, u64 endt_us)
{
    u32 sleep_ms = w32_sleep_ms_from_endt_us(endt_us);
    bool result = 0;
    if (sleep_ms > 0)
    {
        W32_Entity *entity = (W32_Entity*)PtrFromInt(cv.u64[0]);
        W32_Entity *mutex_entity = (W32_Entity*)PtrFromInt(mutex_rw.u64[0]);
        result = SleepConditionVariableSRW(&entity->cv, &mutex_entity->rw_mutex, sleep_ms,
                                        write_mode ? 0 : CONDITION_VARIABLE_LOCKMODE_SHARED);
    }

    return result;
}

void cond_var_signal(CondVar cv)
{
    W32_Entity *entity = (W32_Entity*)PtrFromInt(cv.u64[0]);
    WakeConditionVariable(&entity->cv);
}

void cond_var_broadcast(CondVar cv)
{
    W32_Entity *entity = (W32_Entity*)PtrFromInt(cv.u64[0]);
    WakeAllConditionVariable(&entity->cv);
}

//- gab : barriers
Barrier barrier_alloc(u64 count)
{
    Barrier result = { 0 };
    if (w32_InitializeSynchronizationBarrier_func != 0)
    {
        W32_Entity *entity = w32_entity_alloc(W32_EntityKind_Barrier);
        if (entity != 0)
        {
            bool init_good = w32_InitializeSynchronizationBarrier_func(&entity->sb, count, -1);
            (void)init_good;
        }
        result.u64[0] = IntFromPtr(entity);
    }
    else
    {
        result = slow_barrier_alloc(count);
    }
    return result;
}

void barrier_release(Barrier barrier)
{
    if (w32_InitializeSynchronizationBarrier_func != 0)
    {
        W32_Entity *entity = (W32_Entity*)PtrFromInt(barrier.u64[0]);
        if (entity != 0)
        {
            w32_DeleteSynchronizationBarrier_func(&entity->sb);
            w32_entity_release(entity);
        }
    }
    else
    {
        slow_barrier_release(barrier);
    }
}

void barrier_wait(Barrier barrier)
{
    if (w32_InitializeSynchronizationBarrier_func != 0)
    {
        W32_Entity *entity = (W32_Entity*)PtrFromInt(barrier.u64[0]);
        if (entity != 0)
        {
            w32_EnterSynchronizationBarrier_func(&entity->sb, 0);
        }
    }
    else
    {
        slow_barrier_wait(barrier);
    }
}

////////////////////////////////
//~ gab : @per_os_impl file system

//- gab : files

File file_open(AccessFlags flags, String8 path)
{
    File result = {};
    Temp scratch = scratch_begin(0, 0);
    String16 path16 = str16_from_8(scratch.arena, path);
    DWORD access_flags = 0;
    DWORD share_mode = 0;
    DWORD creation_disposition = OPEN_EXISTING;
    SECURITY_ATTRIBUTES security_attributes = {sizeof(security_attributes), 0, 0};
    if (flags & AccessFlag_Read)       { access_flags |= GENERIC_READ; }
    if (flags & AccessFlag_Write)      { access_flags |= GENERIC_WRITE; }
    if (flags & AccessFlag_Execute)    { access_flags |= GENERIC_EXECUTE; }
    if (flags & AccessFlag_ShareRead)  { share_mode |= FILE_SHARE_READ; }
    if (flags & AccessFlag_ShareWrite) { share_mode |= FILE_SHARE_WRITE|FILE_SHARE_DELETE; }
    if (flags & AccessFlag_Write)      { creation_disposition = CREATE_ALWAYS; }
    if (flags & AccessFlag_Append)     { creation_disposition = OPEN_ALWAYS; access_flags |= FILE_APPEND_DATA; }
    if (flags & AccessFlag_Inherited)
    {
        security_attributes.bInheritHandle = 1;
    }
    HANDLE file = CreateFileW((WCHAR *)path16.data, access_flags, share_mode, &security_attributes, creation_disposition, FILE_ATTRIBUTE_NORMAL, 0);
    if (file != INVALID_HANDLE_VALUE)
    {
        result.u64[0] = (u64)file;
    }
    scratch_end(scratch);
    return result;
}

void file_close(File file)
{
    if (file_match(file, file_zero())) { return; }
    HANDLE handle = (HANDLE)file.u64[0];
    CloseHandle(handle);
}

u64 file_read(File file, Rng1u64 rng, void *out_data)
{
    if (file_match(file, file_zero())) { return 0; }

    HANDLE handle = (HANDLE)file.u64[0];
    u8 *ptr = (u8 *)out_data;
    u64 off = rng.min;
    while (off != rng.max)
    {
        u64 amt64 = rng.max - off;
        u32 amt32 = (u32)Min(MB(32), amt64);
        DWORD read_size = 0;
        OVERLAPPED overlapped = {};
        overlapped.Offset     = (u32)off;
        overlapped.OffsetHigh = (u32)(off >> 32);
        if (!ReadFile(handle, ptr, amt32, &read_size, &overlapped) || read_size == 0)
        {
            break;
        }
        ptr += read_size;
        off += read_size;
    }

    u64 total_read_size = off - rng.min;
    return total_read_size;
}

u64 file_write(File file, Rng1u64 rng, void *data)
{
    if (file_match(file, file_zero())) { return 0; }
    HANDLE win_handle = (HANDLE)file.u64[0];
    u64 src_off = 0;
    u64 dst_off = rng.min;
    u64 total_write_size = dim_1u64(rng);
    for (;;)
    {
        void *bytes_src = (u8 *)data + src_off;
        u64 bytes_left = total_write_size - src_off;
        DWORD write_size = (DWORD)Min(MB(1), bytes_left);
        DWORD bytes_written = 0;
        OVERLAPPED overlapped = {};
        overlapped.Offset     = (dst_off&0x00000000ffffffffull);
        overlapped.OffsetHigh = (dst_off&0xffffffff00000000ull) >> 32;
        BOOL success = WriteFile(win_handle, bytes_src, write_size, &bytes_written, &overlapped);
        if (success == 0)
        {
            break;
        }
        src_off += bytes_written;
        dst_off += bytes_written;
        if (bytes_left == 0)
        {
            break;
        }
    }
    return src_off;
}

bool file_set_times(File file, DateTime time)
{
    if (file_match(file, file_zero())) { return 0; }
    HANDLE handle = (HANDLE)file.u64[0];
    SYSTEMTIME system_time = {};
    w32_system_time_from_date_time(&system_time, &time);
    FILETIME file_time = {};
    bool result = (SystemTimeToFileTime(&system_time, &file_time) &&
                   SetFileTime(handle, &file_time, &file_time, &file_time));
    return result;
}

FileProperties properties_from_file(File file)
{
    FileProperties props = {};
    if (file_match(file, file_zero())) { return props; }
    HANDLE handle = (HANDLE)file.u64[0];
    BY_HANDLE_FILE_INFORMATION info;
    BOOL info_good = GetFileInformationByHandle(handle, &info);
    if (info_good)
    {
        props.size = Compose64Bit(info.nFileSizeHigh, info.nFileSizeLow);
        w32_dense_time_from_file_time(&props.modified, &info.ftLastWriteTime);
        w32_dense_time_from_file_time(&props.created, &info.ftCreationTime);
        props.flags = w32_file_property_flags_from_dwFileAttributes(info.dwFileAttributes);
    }
    return props;
}

FileID id_from_file(File file)
{
    FileID result = {};
    if (file_match(file, file_zero())) { return result; }
    HANDLE handle = (HANDLE)file.u64[0];
    BY_HANDLE_FILE_INFORMATION info;
    BOOL is_ok = GetFileInformationByHandle(handle, &info);
    if (is_ok)
    {
        result.v[0] = info.dwVolumeSerialNumber;
        result.v[1] = info.nFileIndexLow;
        result.v[2] = info.nFileIndexHigh;
    }
    return result;
}

bool file_reserve_size(File file, u64 size)
{
    HANDLE handle = (HANDLE)file.u64[0];
    FILE_ALLOCATION_INFO alloc_info = {};
    alloc_info.AllocationSize.LowPart  = (DWORD)(size & max_u32);
    alloc_info.AllocationSize.HighPart = (LONG)((size >> 32) & max_u32);
    BOOL is_reserved = SetFileInformationByHandle(handle, FileAllocationInfo, &alloc_info, sizeof(alloc_info));
    return is_reserved;
}

bool delete_file_at_path(String8 path)
{
    Temp scratch = scratch_begin(0, 0);
    String16 path16 = str16_from_8(scratch.arena, path);
    bool result = DeleteFileW((WCHAR*)path16.data);
    scratch_end(scratch);
    return result;
}

bool copy_file_path(String8 dst, String8 src)
{
    Temp scratch = scratch_begin(0, 0);
    String16 dst16 = str16_from_8(scratch.arena, dst);
    String16 src16 = str16_from_8(scratch.arena, src);
    bool result = CopyFileW((WCHAR*)src16.data, (WCHAR*)dst16.data, 0);
    scratch_end(scratch);
    return result;
}

bool move_file_path(String8 dst, String8 src)
{
    Temp scratch = scratch_begin(0, 0);
    String16 dst16 = str16_from_8(scratch.arena, dst);
    String16 src16 = str16_from_8(scratch.arena, src);
    bool result = MoveFileW((WCHAR*)src16.data, (WCHAR*)dst16.data);
    scratch_end(scratch);
    return result;
}

String8 full_path_from_path(Arena *arena, String8 path)
{
    Temp scratch = scratch_begin(&arena, 1);
    DWORD buffer_size = (DWORD)Max(MAX_PATH, path.length * 2) + 1;
    String16 path16 = str16_from_8(scratch.arena, path);
    WCHAR *buffer = push_array_no_zero(scratch.arena, WCHAR, buffer_size);
    DWORD path16_size = GetFullPathNameW((WCHAR*)path16.data, buffer_size, buffer, NULL);
    if (path16_size > buffer_size)
    {
        buffer_size = path16_size + 1;
        buffer = push_array_no_zero(scratch.arena, WCHAR, buffer_size);
        path16_size = GetFullPathNameW((WCHAR*)path16.data, buffer_size, buffer, NULL);
    }
    String8 full_path = str8_from_16(arena, str16((u16*)buffer, path16_size));
    scratch_end(scratch);
    return full_path;
}

bool file_path_exists(String8 path)
{
    Temp scratch = scratch_begin(0, 0);
    String16 path16 = str16_from_8(scratch.arena, path);
    DWORD attributes = GetFileAttributesW((WCHAR *)path16.data);
    bool exists = (attributes != INVALID_FILE_ATTRIBUTES) && !!(~attributes & FILE_ATTRIBUTE_DIRECTORY);
    scratch_end(scratch);
    return exists;
}

bool folder_path_exists(String8 path)
{
    Temp scratch = scratch_begin(0, 0);
    String16 path16 = str16_from_8(scratch.arena, path);
    DWORD attributes = GetFileAttributesW((WCHAR *)path16.data);
    bool exists = (attributes != INVALID_FILE_ATTRIBUTES) && (attributes & FILE_ATTRIBUTE_DIRECTORY);
    scratch_end(scratch);
    return exists;
}

FileProperties properties_from_file_path(String8 path)
{
    WIN32_FIND_DATAW find_data = {};
    Temp scratch = scratch_begin(0, 0);
    String16 path16 = str16_from_8(scratch.arena, path);
    HANDLE handle = FindFirstFileW((WCHAR *)path16.data, &find_data);
    FileProperties props = {};
    if (handle != INVALID_HANDLE_VALUE)
    {
        props.size = Compose64Bit(find_data.nFileSizeHigh, find_data.nFileSizeLow);
        w32_dense_time_from_file_time(&props.created, &find_data.ftCreationTime);
        w32_dense_time_from_file_time(&props.modified, &find_data.ftLastWriteTime);
        props.flags = w32_file_property_flags_from_dwFileAttributes(find_data.dwFileAttributes);
        FindClose(handle);
    }
    else
    {
        // gab : FindFirstFile fails on drive roots ("C:"), so check against the drive list
        WCHAR buffer[512] = {};
        DWORD length = GetLogicalDriveStringsW(ArrayCount(buffer), buffer);
        String8 path_trimmed = str8_chop_last_slash(path);
        if (path_trimmed.length == 0) { path_trimmed = path; }
        for (u64 off = 0; off < (u64)length;)
        {
            String16 next_drive_string_16 = str16_cstring((u16 *)buffer + off);
            off += next_drive_string_16.length + 1;
            String8 next_drive_string = str8_from_16(scratch.arena, next_drive_string_16);
            next_drive_string = str8_chop_last_slash(next_drive_string);
            if (str8_match(path_trimmed, next_drive_string, StringMatchFlag_CaseInsensitive))
            {
                props.flags = (FilePropertyFlags)(props.flags | FilePropertyFlag_IsFolder);
                break;
            }
        }
    }
    scratch_end(scratch);
    return props;
}

//- gab : file maps

FileMap file_map_open(AccessFlags flags, File file)
{
    FileMap map = {};
    HANDLE file_handle = (HANDLE)file.u64[0];
    DWORD protect_flags = 0;
    switch ((u32)flags)
    {
        default: {} break;
        case AccessFlag_Read:
        { protect_flags = PAGE_READONLY; } break;
        case AccessFlag_Write:
        case AccessFlag_Read|AccessFlag_Write:
        { protect_flags = PAGE_READWRITE; } break;
        case AccessFlag_Execute:
        case AccessFlag_Read|AccessFlag_Execute:
        { protect_flags = PAGE_EXECUTE_READ; } break;
        case AccessFlag_Execute|AccessFlag_Write|AccessFlag_Read:
        case AccessFlag_Execute|AccessFlag_Write:
        { protect_flags = PAGE_EXECUTE_READWRITE; } break;
    }
    HANDLE map_handle = CreateFileMappingA(file_handle, 0, protect_flags, 0, 0, 0);
    map.u64[0] = (u64)map_handle;
    return map;
}

void file_map_close(FileMap map)
{
    HANDLE handle = (HANDLE)map.u64[0];
    CloseHandle(handle);
}

void* file_map_view_open(FileMap map, AccessFlags flags, Rng1u64 range)
{
    HANDLE handle = (HANDLE)map.u64[0];
    u32 off_lo = (u32)((range.min&0x00000000ffffffffull)>>0);
    u32 off_hi = (u32)((range.min&0xffffffff00000000ull)>>32);
    u64 size = dim_1u64(range);
    DWORD access_flags = 0;
    switch ((u32)flags)
    {
        default: {} break;
        case AccessFlag_Read:
        { access_flags = FILE_MAP_READ; } break;
        case AccessFlag_Write:
        { access_flags = FILE_MAP_WRITE; } break;
        case AccessFlag_Read|AccessFlag_Write:
        { access_flags = FILE_MAP_ALL_ACCESS; } break;
        case AccessFlag_Execute:
        case AccessFlag_Read|AccessFlag_Execute:
        case AccessFlag_Write|AccessFlag_Execute:
        case AccessFlag_Read|AccessFlag_Write|AccessFlag_Execute:
        { access_flags = FILE_MAP_ALL_ACCESS|FILE_MAP_EXECUTE; } break;
    }
    void *result = MapViewOfFile(handle, access_flags, off_hi, off_lo, size);
    return result;
}

void file_map_view_close(FileMap map, void *ptr, Rng1u64 range)
{
    UnmapViewOfFile(ptr);
}

//- gab : directory iteration

FileIter *file_iter_begin(Arena *arena, String8 path, FileIterFlags flags)
{
    Temp scratch = scratch_begin(&arena, 1);
    String8 path_with_wildcard = push_str8_cat(scratch.arena, path, str8_lit("\\*"));
    String16 path16 = str16_from_8(scratch.arena, path_with_wildcard);
    FileIter *iter = push_array(arena, FileIter, 1);
    iter->flags = flags;
    W32_FileIter *w32_iter = (W32_FileIter*)iter->memory;
    if (path.length == 0)
    {
        w32_iter->is_volume_iter = 1;
        WCHAR buffer[512] = {};
        DWORD length = GetLogicalDriveStringsW(ArrayCount(buffer), buffer);
        String8List drive_strings = {};
        for (u64 off = 0; off < (u64)length;)
        {
            String16 next_drive_string_16 = str16_cstring((u16 *)buffer + off);
            off += next_drive_string_16.length + 1;
            String8 next_drive_string = str8_from_16(arena, next_drive_string_16);
            next_drive_string = str8_chop_last_slash(next_drive_string);
            str8_list_push(scratch.arena, &drive_strings, next_drive_string);
        }
        w32_iter->drive_strings = str8_array_from_list(arena, &drive_strings);
        w32_iter->drive_strings_iter_idx = 0;
    }
    else
    {
        w32_iter->handle = FindFirstFileExW((WCHAR*)path16.data, FindExInfoBasic, &w32_iter->find_data, FindExSearchNameMatch, 0, FIND_FIRST_EX_LARGE_FETCH);
    }
    scratch_end(scratch);
    return iter;
}

bool file_iter_next(Arena *arena, FileIter *iter, FileInfo *info_out)
{
    bool result = 0;
    FileIterFlags flags = iter->flags;
    W32_FileIter *w32_iter = (W32_FileIter*)iter->memory;
    if (!w32_iter->is_volume_iter)
    {
        //- gab : file iteration
        if (!(flags & FileIterFlag_Done) && w32_iter->handle != INVALID_HANDLE_VALUE)
        {
            do
            {
                // gab : check is usable
                bool usable_file = 1;
                WCHAR *file_name = w32_iter->find_data.cFileName;
                DWORD attributes = w32_iter->find_data.dwFileAttributes;
                if (file_name[0] == '.')
                {
                    if (flags & FileIterFlag_SkipHiddenFiles)          { usable_file = 0; }
                    else if (file_name[1] == 0)                         { usable_file = 0; }
                    else if (file_name[1] == '.' && file_name[2] == 0)  { usable_file = 0; }
                }
                if (attributes & FILE_ATTRIBUTE_DIRECTORY)
                {
                    if (flags & FileIterFlag_SkipFolders) { usable_file = 0; }
                }
                else
                {
                    if (flags & FileIterFlag_SkipFiles) { usable_file = 0; }
                }

                // gab : emit if usable
                if (usable_file)
                {
                    info_out->name = str8_from_16(arena, str16_cstring((u16*)file_name));
                    info_out->props.size = Compose64Bit(w32_iter->find_data.nFileSizeHigh, w32_iter->find_data.nFileSizeLow);
                    w32_dense_time_from_file_time(&info_out->props.created,  &w32_iter->find_data.ftCreationTime);
                    w32_dense_time_from_file_time(&info_out->props.modified, &w32_iter->find_data.ftLastWriteTime);
                    info_out->props.flags = w32_file_property_flags_from_dwFileAttributes(attributes);
                    result = 1;
                    if (!FindNextFileW(w32_iter->handle, &w32_iter->find_data))
                    {
                        iter->flags = (FileIterFlags)(iter->flags | FileIterFlag_Done);
                    }
                    break;
                }
            } while (FindNextFileW(w32_iter->handle, &w32_iter->find_data));
        }
    }
    else
    {
        //- gab : volume iteration
        result = w32_iter->drive_strings_iter_idx < w32_iter->drive_strings.count;
        if (result != 0)
        {
            MemoryZeroStruct(info_out);
            info_out->name = w32_iter->drive_strings.v[w32_iter->drive_strings_iter_idx];
            info_out->props.flags = (FilePropertyFlags)(info_out->props.flags | FilePropertyFlag_IsFolder);
            w32_iter->drive_strings_iter_idx += 1;
        }
    }
    if (!result)
    {
        iter->flags = (FileIterFlags)(iter->flags | FileIterFlag_Done);
    }
    return result;
}

void file_iter_end(FileIter *iter)
{
    W32_FileIter *w32_iter = (W32_FileIter*)iter->memory;
    if (w32_iter->handle != 0 && w32_iter->handle != INVALID_HANDLE_VALUE)
    {
        FindClose(w32_iter->handle);
    }
}

//- gab : directory creation

bool make_directory(String8 path)
{
    bool result = 0;
    Temp scratch = scratch_begin(0, 0);
    String16 name16 = str16_from_8(scratch.arena, path);
    WIN32_FILE_ATTRIBUTE_DATA attributes = {};
    if (GetFileAttributesExW((WCHAR*)name16.data, GetFileExInfoStandard, &attributes) &&
        (attributes.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
    {
        result = 1;
    }
    else if (CreateDirectoryW((WCHAR*)name16.data, 0))
    {
        result = 1;
    }
    scratch_end(scratch);
    return result;
}

////////////////////////////////
//~ gab : @per_os_impl process info

ProcessInfo *get_process_info(void)
{
    return &w32_state.process_info;
}

String8 get_current_path(Arena *arena)
{
    Temp scratch = scratch_begin(&arena, 1);
    DWORD length = GetCurrentDirectoryW(0, 0);
    u16 *memory = push_array_no_zero(scratch.arena, u16, length + 1);
    length = GetCurrentDirectoryW(length + 1, (WCHAR*)memory);
    String8 name = str8_from_16(arena, str16(memory, length));
    scratch_end(scratch);
    return name;
}

////////////////////////////////
//~ gab : os entry point

void w32_entry_point_caller(int argc, WCHAR **wargv)
{
    //- gab : dynamically load windows functions which are not guaranteed in all sdks
    {
        HMODULE module = LoadLibraryA("kernel32.dll");
        w32_SetThreadDescription_func              = (W32_SetThreadDescription_Type *)GetProcAddress(module, "SetThreadDescription");
        w32_InitializeSynchronizationBarrier_func  = (W32_InitializeSynchronizationBarrier_Type *)GetProcAddress(module, "InitializeSynchronizationBarrier");
        w32_DeleteSynchronizationBarrier_func      = (W32_DeleteSynchronizationBarrier_Type *)GetProcAddress(module, "DeleteSynchronizationBarrier");
        w32_EnterSynchronizationBarrier_func       = (W32_EnterSynchronizationBarrier_Type *)GetProcAddress(module, "EnterSynchronizationBarrier");
        if (w32_InitializeSynchronizationBarrier_func == 0)
        {
            w32_DeleteSynchronizationBarrier_func = 0;
            w32_EnterSynchronizationBarrier_func = 0;
        }
        FreeLibrary(module);
    }

    //- gab : try to allow large pages if we can
    bool large_pages_allowed = 0;
    {
        HANDLE token;
        if (OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token))
        {
            LUID luid;
            if (LookupPrivilegeValue(0, SE_LOCK_MEMORY_NAME, &luid))
            {
                TOKEN_PRIVILEGES priv;
                priv.PrivilegeCount           = 1;
                priv.Privileges[0].Luid       = luid;
                priv.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
                // NOTE(gab): AdjustTokenPrivileges "succeeds" even when the privilege isn't held
                large_pages_allowed = AdjustTokenPrivileges(token, 0, &priv, sizeof(priv), 0, 0) && GetLastError() == ERROR_SUCCESS;
            }
            CloseHandle(token);
        }
    }

    //- gab : set up non-dynamically-alloc'd state
    //
    // (this must happen before any arena is created: arena_alloc needs page
    // sizes, now_time_us needs the timer frequency)
    {
        w32_state.microsecond_resolution = 1;
        LARGE_INTEGER large_int_resolution;
        if (QueryPerformanceFrequency(&large_int_resolution))
        {
            w32_state.microsecond_resolution = large_int_resolution.QuadPart;
        }
    }
    {
        SYSTEM_INFO sysinfo = {};
        GetSystemInfo(&sysinfo);
        SystemInfo *info = &w32_state.system_info;
        info->logical_processor_count = (u32)sysinfo.dwNumberOfProcessors;
        info->page_size               = sysinfo.dwPageSize;
        info->large_page_size         = GetLargePageMinimum();
        info->allocation_granularity  = sysinfo.dwAllocationGranularity;
    }
    {
        ProcessInfo *info = &w32_state.process_info;
        info->large_pages_allowed = large_pages_allowed;
        info->pid = GetCurrentProcessId();
    }

    //- gab : set up entity storage (threads / mutexes / cvs / barriers)
    InitializeCriticalSection(&w32_state.entity_mutex);
    {
        ArenaParams params = {};
        params.name = (char *)"w32_entities";
        w32_state.entity_arena = arena_alloc(&params);
    }

    //- gab : set up main thread context
    TCTX *tctx = tctx_alloc();
    tctx_select(tctx);

    //- gab : set up dynamically-alloc'd state
    ArenaParams state_arena_params = {};
    state_arena_params.name = (char *)"w32_state";
    Arena *arena = arena_alloc(&state_arena_params);
    w32_state.arena = arena;

    //- gab : convert arguments to utf-8
    char **argv = push_array(arena, char *, argc);
    for (int i = 0; i < argc; i += 1)
    {
        String16 arg16 = str16_cstring((u16 *)wargv[i]);
        String8 arg8 = str8_from_16(arena, arg16);
        argv[i] = (char *)arg8.data;
    }

    //- gab : machine name
    {
        u8 buffer[MAX_COMPUTERNAME_LENGTH + 1] = {};
        DWORD size = MAX_COMPUTERNAME_LENGTH + 1;
        if (GetComputerNameA((char*)buffer, &size))
        {
            w32_state.system_info.machine_name = push_str8_copy(arena, str8(buffer, size));
        }
    }

    //- gab : process info
    {
        ProcessInfo *info = &w32_state.process_info;
        {
            Temp scratch = scratch_begin(0, 0);
            DWORD size = KB(32);
            u16 *buffer = push_array_no_zero(scratch.arena, u16, size);
            DWORD length = GetModuleFileNameW(0, (WCHAR*)buffer, size);
            String8 name8 = str8_from_16(scratch.arena, str16(buffer, length));
            info->binary_file_path = push_str8_copy(arena, name8);
            info->binary_path = str8_chop_last_slash(info->binary_file_path);
            scratch_end(scratch);
        }
        info->initial_path = get_current_path(arena);
        {
            WCHAR buffer[MAX_PATH] = {};
            if (SUCCEEDED(SHGetFolderPathW(0, CSIDL_APPDATA, 0, 0, buffer)))
            {
                info->user_program_data_path = str8_from_16(arena, str16_cstring((u16 *)buffer));
            }
        }
        {
            WCHAR *this_proc_env = GetEnvironmentStringsW();
            u64 start_idx = 0;
            for (u64 idx = 0;; idx += 1)
            {
                if (this_proc_env[idx] == 0)
                {
                    if (start_idx == idx)
                    {
                        break;
                    }
                    String16 string16 = str16((u16 *)this_proc_env + start_idx, idx - start_idx);
                    String8 string = str8_from_16(arena, string16);
                    str8_list_push(arena, &info->environment, string);
                    start_idx = idx + 1;
                }
            }
            FreeEnvironmentStringsW(this_proc_env);
        }
    }

    //- gab : call into "real" entry point
    main_thread_base_entry_point(argc, argv);
}

int wmain(int argc, WCHAR **argv)
{
    w32_entry_point_caller(argc, argv);
    return 0;
}
