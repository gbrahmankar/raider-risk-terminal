#include "../include/arena.h"
#include "../include/core.h"
#include "../include/string.h"
#include "../include/thread.h"
#include "../include/thread_context.h"

////////////////////////////////
//~ gab : thread_info helpers

void set_thread_name(String8 string)
{
    tctx_set_thread_name(string);
    set_platform_thread_name(string);
}

void set_thread_namef(char *fmt, ...)
{
    Temp scratch = scratch_begin(0, 0);
    va_list args;
    va_start(args, fmt);
    String8 string = push_str8fv(scratch.arena, fmt, args);
    set_thread_name(string);
    va_end(args);
    scratch_end(scratch);
}

////////////////////////////////
//~ gab : platform-abstracted synchronization primitive functions

//- gab : slow barriers

struct BarrierNode
{
    BarrierNode *next;
    u64 count;
    u64 threads_left_to_enter;
    u64 threads_left_to_leave;
    RWMutex rw_mutex;
    CondVar cv;
};

struct BarrierTCTX
{
    Arena *arena;
    BarrierNode *free_barrier_node;
};

thread_static BarrierTCTX *barrier_tctx = 0;

Barrier slow_barrier_alloc(u64 count)
{
    if (barrier_tctx == 0)
    {
        ArenaParams params;
        Arena *arena = arena_alloc(&params);
        barrier_tctx = push_array(arena, BarrierTCTX, 1);
        barrier_tctx->arena = arena;
    }

    BarrierNode *n = barrier_tctx->free_barrier_node;
    if (n != 0)
    {
        SLLStackPop(barrier_tctx->free_barrier_node);
    }
    else
    {
        n = push_array_no_zero(barrier_tctx->arena, BarrierNode, 1);
    }

    MemoryZeroStruct(n);
    n->count = count;
    n->threads_left_to_enter = count;
    n->rw_mutex = rw_mutex_alloc();
    n->cv = cond_var_alloc();
    Barrier result = { (u64)n };
    return result;
}

void slow_barrier_release(Barrier barrier)
{
    if (barrier_tctx == 0)
    {
        ArenaParams params;
        Arena *arena = arena_alloc(&params);
        barrier_tctx = push_array(arena, BarrierTCTX, 1);
        barrier_tctx->arena = arena;
    }

    BarrierNode *n = (BarrierNode *)barrier.u64[0];
    rw_mutex_release(n->rw_mutex);
    cond_var_release(n->cv);
    SLLStackPush(barrier_tctx->free_barrier_node, n);
}

void slow_barrier_wait(Barrier barrier)
{
    BarrierNode *n = (BarrierNode *)barrier.u64[0];
    u64 threads_left_to_enter = ins_atomic_u64_dec_eval(&n->threads_left_to_enter);

    //- gab : threads left to enter > 0 => wait
    if (threads_left_to_enter > 0)
    {
        // gab : first try a spin loop
        bool done_waiting = 0;
        if (ins_atomic_u64_eval(&n->threads_left_to_leave) != 0)
        {
            done_waiting = 1;
        }

        // rjf: not done waiting -> need to do slow wait on condition variable
        if (!done_waiting)
        {
            RWMutexScope(n->rw_mutex, 0) for(;;)
            {
                if (ins_atomic_u64_eval(&n->threads_left_to_leave) != 0)
                {
                    break;
                }
                cond_var_wait_rw(n->cv, n->rw_mutex, 0, max_u64);
            }
        }

        // gab : decrement leave counter
        if (ins_atomic_u64_dec_eval(&n->threads_left_to_leave) > 0)
        {
            cond_var_signal(n->cv);
        }
    }
    //- gab : threads left to enter == 0 -> last thread, wakeup
    else
    {
        ins_atomic_u64_eval_assign(&n->threads_left_to_enter, n->count);
        RWMutexScope(n->rw_mutex, 1)
        {
            ins_atomic_u64_eval_assign(&n->threads_left_to_leave, n->count-1);
        }
        cond_var_signal(n->cv);
    }

    //- gab : wait for threads left to leave == 0
    for (u64 spin_count = 0;; spin_count += 1)
    {
        if (ins_atomic_u64_eval(&n->threads_left_to_leave) == 0)
        {
            break;
        }
    }
}