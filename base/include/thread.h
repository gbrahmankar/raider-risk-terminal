#ifndef BASE_THREADS_H
#define BASE_THREADS_H

#include "core.h"

////////////////////////////////
//~ gab : thread types

struct Thread
{
    u64 u64[1];
};

typedef void ThreadEntryPointFunctionType(void *p);

////////////////////////////////
//~ gab : synchronization primitive types

struct Mutex
{
    u64 u64[1];
};

struct RWMutex
{
    u64 u64[1];
};

struct CondVar
{
    u64 u64[1];
};

struct Semaphore
{
    u64 u64[1];
};

struct Barrier
{
    u64 u64[1];
};

////////////////////////////////
//~ gab : thread_info helpers

void set_thread_name(String8 string);
void set_thread_namef(char *fmt, ...);

////////////////////////////////
//~ gab : @per_os_impl current thread info

u32 tid(void);
void set_platform_thread_name(String8 name);

////////////////////////////////
//~ gab : @per_os_impl thread functions

Thread thread_launch(ThreadEntryPointFunctionType *f, void *p);
bool thread_join(Thread thread, u64 endt_us);
void thread_detach(Thread thread);

////////////////////////////////
//~ gab : @per_os_impl synchronization primitive functions

//- gab : recursive mutexes
Mutex mutex_alloc(void);
void  mutex_release(Mutex mutex);
void  mutex_take(Mutex mutex);
void  mutex_drop(Mutex mutex);

//- gab : reader/writer mutexes
RWMutex rw_mutex_alloc(void);
void    rw_mutex_release(RWMutex mutex);
void    rw_mutex_take(RWMutex mutex, bool write_mode);
void    rw_mutex_drop(RWMutex mutex, bool write_mode);
#define rw_mutex_take_r(m) rw_mutex_take((m), (0))
#define rw_mutex_take_w(m) rw_mutex_take((m), (1))
#define rw_mutex_drop_r(m) rw_mutex_drop((m), (0))
#define rw_mutex_drop_w(m) rw_mutex_drop((m), (1))

//- gab : condition variables
CondVar cond_var_alloc(void);
void cond_var_release(CondVar cv);
// returns false on timeout, true on signal, (max_wait_ms = max_U64) -> no timeout
bool cond_var_wait(CondVar cv, Mutex mutex, u64 endt_us);
bool cond_var_wait_rw(CondVar cv, RWMutex mutex_rw, bool write_mode, u64 endt_us);
#define cond_var_wait_rw_r(cv, m, endt) cond_var_wait_rw((cv), (m), (0), (endt))
#define cond_var_wait_rw_w(cv, m, endt) cond_var_wait_rw((cv), (m), (1), (endt))
void cond_var_signal(CondVar cv);
void cond_var_broadcast(CondVar cv);

//- gab : barriers
Barrier barrier_alloc(u64 count);
void barrier_release(Barrier barrier);
void barrier_wait(Barrier barrier);

//- gab : scope macros
#define MutexScope(mutex) DeferLoop(mutex_take(mutex), mutex_drop(mutex))
#define RWMutexScope(mutex, write_mode) DeferLoop(rw_mutex_take((mutex), (write_mode)), rw_mutex_drop((mutex), (write_mode)))
#define MutexScopeR(mutex) DeferLoop(rw_mutex_take_r(mutex), rw_mutex_drop_r(mutex))
#define MutexScopeW(mutex) DeferLoop(rw_mutex_take_w(mutex), rw_mutex_drop_w(mutex))
#define MutexScopeRWPromote(mutex) DeferLoop((rw_mutex_drop_r(mutex), rw_mutex_take_w(mutex)), (rw_mutex_drop_w(mutex), rw_mutex_take_r(mutex)))

////////////////////////////////
//~ gab : platform-abstracted synchronization primitive functions

//- gab : slow barriers
Barrier slow_barrier_alloc(u64 count);
void slow_barrier_release(Barrier barrier);
void slow_barrier_wait(Barrier barrier);

#endif // BASE_THREADS_H