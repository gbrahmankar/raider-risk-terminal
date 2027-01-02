#ifndef WIN32_BASE_H
#define WIN32_BASE_H

////////////////////////////////
//~ gab : os includes / libraries

#define Rectangle    Win32Rectangle
#define CloseWindow  Win32CloseWindow
#define ShowCursor   Win32ShowCursor
#define LoadImageA   Win32LoadImageA
#define LoadImageW   Win32LoadImageW
#define DrawTextA    Win32DrawTextA
#define DrawTextW    Win32DrawTextW
#define DrawTextExA  Win32DrawTextExA
#define DrawTextExW  Win32DrawTextExW
#define PlaySoundA   Win32PlaySoundA
#define PlaySoundW   Win32PlaySoundW

#include <winsock2.h>
#include <mswsock.h>
#include <windows.h>
#include <windowsx.h>
#include <timeapi.h>
#include <tlhelp32.h>
#include <Shlobj.h>
#include <processthreadsapi.h>

#pragma comment(lib, "user32")
#pragma comment(lib, "winmm")
#pragma comment(lib, "shell32")
#pragma comment(lib, "advapi32")
#pragma comment(lib, "rpcrt4")
#pragma comment(lib, "shlwapi")
#pragma comment(lib, "comctl32")
#pragma comment(lib, "ws2_32")
#pragma comment(linker,"\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"") // this is required for loading correct comctl32 dll file

#undef Rectangle
#undef CloseWindow
#undef ShowCursor
#undef LoadImage
#undef LoadImageA
#undef LoadImageW
#undef DrawText
#undef DrawTextA
#undef DrawTextW
#undef DrawTextEx
#undef DrawTextExA
#undef DrawTextExW
#undef PlaySound
#undef PlaySoundA
#undef PlaySoundW
#undef near
#undef far

////////////////////////////////
//~ gab : local includes

#include "..\..\core.h"
#include "..\..\entry_point.h"
#include "..\..\file.h"
#include "..\..\process.h"
#include "..\..\string.h"
#include "..\..\system.h"
#include "..\..\thread.h"

////////////////////////////////
//~ gab : file iterator types

struct W32_FileIter
{
    HANDLE handle;
    WIN32_FIND_DATAW find_data;
    bool is_volume_iter;
    String8Array drive_strings;
    u64 drive_strings_iter_idx;
};
StaticAssert(sizeof(Member(FileIter, memory)) >= sizeof(W32_FileIter), file_iter_memory_size);

////////////////////////////////
//~ gab : entity types

enum W32_EntityKind
{
    W32_EntityKind_Null,
    W32_EntityKind_Thread,
    W32_EntityKind_Mutex,
    W32_EntityKind_RWMutex,
    W32_EntityKind_ConditionVariable,
    W32_EntityKind_Barrier,
};

struct W32_SYNCHRONIZATION_BARRIER
{
    DWORD reserved_0;
    DWORD reserved_1;
    u64 reserved_2[2];
    DWORD reserved_3;
    DWORD reserved_4;
};

struct W32_Entity
{
    W32_Entity *next;
    W32_EntityKind kind;
    union
    {
        struct
        {
            ThreadEntryPointFunctionType *func;
            void *ptr;
            HANDLE handle;
            DWORD tid;
        } thread;
        CRITICAL_SECTION mutex;
        SRWLOCK rw_mutex;
        CONDITION_VARIABLE cv;
        W32_SYNCHRONIZATION_BARRIER sb;
    };
};

////////////////////////////////
//~ gab : state

struct W32_State
{
    Arena *arena;

    // gab : info
    SystemInfo system_info;
    ProcessInfo process_info;
    u64 microsecond_resolution;

    // gab : entity storage
    CRITICAL_SECTION entity_mutex;
    Arena *entity_arena;
    W32_Entity *entity_free;
};

////////////////////////////////
//~ rjf: Globals

global W32_State w32_state = { 0 };

////////////////////////////////
//~ rjf: File Info Conversion Helpers

FilePropertyFlags w32_file_property_flags_from_dwFileAttributes(DWORD dwFileAttributes);
void w32_file_properties_from_attribute_data(FileProperties *properties, WIN32_FILE_ATTRIBUTE_DATA *attributes);

////////////////////////////////
//~ rjf: Time Conversion Helpers

void w32_date_time_from_system_time(DateTime *out, SYSTEMTIME *in);
void w32_system_time_from_date_time(SYSTEMTIME *out, DateTime *in);
void w32_dense_time_from_file_time(DenseTime *out, FILETIME *in);
u32 w32_sleep_ms_from_endt_us(u64 endt_us);

////////////////////////////////
//~ rjf: Entity Functions

W32_Entity *w32_entity_alloc(W32_EntityKind kind);
void w32_entity_release(W32_Entity *entity);

////////////////////////////////
//~ rjf: Thread Entry Point

DWORD w32_thread_entry_point(void *ptr);

////////////////////////////////
//~ gab : os entry point
//
// sets up w32_state (timer, system/process info, entity storage, dynamically
// loaded functions) and the main thread context, then calls
// main_thread_base_entry_point. called from wmain.

void w32_entry_point_caller(int argc, WCHAR **wargv);

#endif // WIN32_BASE_H