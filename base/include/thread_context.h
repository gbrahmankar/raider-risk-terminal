#ifndef BASE_THREAD_CONTEXT_H
#define BASE_THREAD_CONTEXT_H

struct Arena;
struct String8;

////////////////////////////////
//~ gab : per-thread state bundle

struct TCTX
{
    Arena *arenas[2];

    u8 thread_name[32];
    u64 thread_name_length;

    char *file_name;
    u64 line_number;
};

////////////////////////////////
//~ gjf: thread context functions

//- gab : thread-context allocation & selection
TCTX *tctx_alloc(void);
void tctx_release(TCTX *tctx);
void tctx_select(TCTX *tctx);
TCTX *tctx_selected(void);

//- gab : scratch arenas
Arena* tctx_get_scratch(Arena **conflicts, u64 count);
#define scratch_begin(conflicts, count) temp_begin(tctx_get_scratch((conflicts), (count)))
#define scratch_end(scratch) temp_end(scratch)

//- gab : thread names
void tctx_set_thread_name(String8 name);
String8 tctx_get_thread_name(void);

//- gab : thread source-locations
void tctx_write_srcloc(char *file_name, u64 line_number);
void tctx_read_srcloc(char **file_name, u64 *line_number);
#define tctx_write_this_srcloc() tctx_write_srcloc(__FILE__, __LINE__)

#endif // BASE_THREAD_CONTEXT_H