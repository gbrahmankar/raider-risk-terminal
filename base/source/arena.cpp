#include "../include/arena.h"
#include "../include/memory.h"
#include "../include/system.h"

////////////////////////////////
//~ gab : global arena table

#if ARENA_TABLE_DEBUG
struct ArenaTableNode
{
	ArenaTableNode *next;
	Arena *arena;
};
global u64 arena_table_take_init = 0;
global u64 arena_table_inited = 0;
global u64 arena_table_lock = 0;
global ArenaTableNode *arena_table = 0;
global u64 arena_table_count = 0;
global u64 arena_table_cap = 0;
global ArenaTableNode *free_arena_table_node = 0;
#endif

////////////////////////////////
//~ gab : arena functions

//- gab : arena creation/destruction

Arena* arena_alloc(const ArenaParams *params)
{
	u64 reserve_size = params->reserve_size;
	u64 commit_size  = params->commit_size;

	// gab : reserve/commit initial block
	void *base = params->optional_backing_buffer;
	if(base == 0)
	{
		// gab : round up reserve/commit sizes
		if(params->flags & ArenaFlag_LargePages)
		{
			reserve_size = AlignPow2(reserve_size, get_system_info()->large_page_size);
			commit_size  = AlignPow2(commit_size,  get_system_info()->large_page_size);
		}
		else
		{
			reserve_size = AlignPow2(reserve_size, get_system_info()->page_size);
			commit_size  = AlignPow2(commit_size,  get_system_info()->page_size);
		}

		if(params->flags & ArenaFlag_LargePages)
		{
			base = reserve_memory_large(reserve_size);
			commit_memory_large(base, commit_size);
		}
		else
		{
			base = reserve_memory(reserve_size);
			commit_memory(base, commit_size);
		}

		AsanPoisonMemoryRegion(base, commit_size);
	}
	else
	{
		AsanPoisonMemoryRegion(base, params->reserve_size);
	}

	// gab : panic on arena creation failure
#if OS_FEATURE_GRAPHICAL
	if (Unlikely(base == 0))
	{
		wm_graphical_message(1, str8_lit("fatal allocation failure"), str8_lit("unexpected memory allocation failure."));
		abort_self(1);
	}
#endif

	// gab : extract arena header & fill
	AsanUnpoisonMemoryRegion(base, ARENA_HEADER_SIZE);

	Arena *arena = (Arena*)base;
	arena->current = arena;
	arena->flags = params->flags;
	arena->commit_size = params->commit_size;
	arena->reserve_size = params->reserve_size;
	arena->base_pos = 0;
	arena->pos = ARENA_HEADER_SIZE;
	arena->commit = commit_size;
	arena->reserve = reserve_size;
	arena->allocation_site_file = params->allocation_site_file;
	arena->allocation_site_line = params->allocation_site_line;
	arena->name                 = params->name;
#if ARENA_FREE_LIST
	arena->free_last = 0;
#endif

	// gab : store in global arena table
#if ARENA_TABLE_DEBUG
	if (ins_atomic_u64_eval_cond_assign(&arena_table_take_init, 1, 0) == 0)
	{
		arena_table = reserve_memory(GB(256));
		arena_table_cap = 4096;
		commit_memory(arena_table, arena_table_cap * sizeof(arena_table[0]));
		ins_atomic_u64_inc_eval(&arena_table_inited);
	}

	for (;!ins_atomic_u64_eval(&arena_table_inited);) {}

	for(;;)
	{
		bool got_lock = (ins_atomic_u64_eval_cond_assign(&arena_table_lock, 1, 0) == 0);
		if(got_lock)
		{
			ArenaTableNode *node = free_arena_table_node;
			if(node != 0)
			{
				SLLStackPop(free_arena_table_node);
			}
			else
			{
				node = &arena_table[arena_table_count];
				if(arena_table_count >= arena_table_cap)
				{
					u64 arena_table_cap__pre_grow = arena_table_cap;
					arena_table_cap *= 2;
					u64 arena_table_cap__post_grow = arena_table_cap;
					commit_memory(arena_table + arena_table_cap__pre_grow, 
						sizeof(arena_table[0]) * (arena_table_cap__post_grow - arena_table_cap__pre_grow));
				}

				arena_table_count += 1;
			}

			node->arena = arena;
			arena->table_node = node;
			ins_atomic_u64_eval_assign(&arena_table_lock, 0);

			break;
		}
	}
#endif

	return arena;
}

void arena_release(Arena *arena)
{
#if ARENA_TABLE_DEBUG
	for (Arena *n = arena->current; n != 0; n = n->prev)
	{
		for (;;)
		{
			bool got_lock = (ins_atomic_u64_eval_cond_assign(&arena_table_lock, 1, 0) == 0);
			if (got_lock)
			{
				ArenaTableNode *table_node = n->table_node;
				MemoryZeroStruct(table_node);
				SLLStackPush(free_arena_table_node, table_node);
				ins_atomic_u64_eval_assign(&arena_table_lock, 0);

				break;
			}
		}
	}
#endif

	for (Arena *n = arena->current, *prev = 0; n != 0; n = prev)
	{
		prev = n->prev;
		AsanUnpoisonMemoryRegion(n, n->commit);
		release_memory(n, n->reserve);
	}
}

//- gab : arena push/pop core functions
void* arena_push(Arena *arena, u64 size, u64 align, bool zero)
{
	Arena *current = arena->current;
	u64 pos_pre = AlignPow2(current->pos, align);
	u64 pos_pst = pos_pre + size;

	// gab : compute the size we need to zero
	u64 size_to_zero = 0;
	if (zero)
	{
		size_to_zero = Min(current->commit, pos_pst) - pos_pre;
	}

	// gab : chain, if needed
	if (current->reserve < pos_pst && !(arena->flags & ArenaFlag_NoChain))
	{
		Arena *new_block = 0;

#if ARENA_FREE_LIST
		{
			Arena *prev_block;
			for (new_block = arena->free_last, prev_block = 0; new_block != 0; prev_block = new_block, new_block = new_block->prev)
			{
				if (new_block->reserve >= AlignPow2(new_block->pos, align) + size)
				{
					if(prev_block)
					{
						prev_block->prev = new_block->prev;
					}
					else
					{
						arena->free_last = new_block->prev;
					}

					break;
				}
			}
		}
#endif

		if (new_block == 0)
		{
			u64 reserve_size = current->reserve_size;
			u64 commit_size = current->commit_size;
			if (size + ARENA_HEADER_SIZE > reserve_size)
			{
				reserve_size = AlignPow2(size + ARENA_HEADER_SIZE, align);
				commit_size = AlignPow2(size + ARENA_HEADER_SIZE, align);
			}

			ArenaParams arena_params;
			arena_params.reserve_size = reserve_size,
			arena_params.commit_size  = commit_size,
			arena_params.flags = current->flags,
			arena_params.allocation_site_file = current->allocation_site_file,
			arena_params.allocation_site_line = current->allocation_site_line,

			new_block = arena_alloc(&arena_params);

			size_to_zero = 0;
		}
		else
		{
			size_to_zero = size;
		}

		new_block->base_pos = current->base_pos + current->reserve;
		SLLStackPush_N(arena->current, new_block, prev);

		current = new_block;
		pos_pre = AlignPow2(current->pos, align);
		pos_pst = pos_pre + size;
	}

	// gab : commit new pages, if needed
	if (current->commit < pos_pst)
	{
		u64 cmt_pst_aligned = pos_pst + current->commit_size - 1;
		cmt_pst_aligned -= cmt_pst_aligned % current->commit_size;
		u64 cmt_pst_clamped = ClampTop(cmt_pst_aligned, current->reserve);
		u64 commit_size = cmt_pst_clamped - current->commit;
		u8 *cmt_ptr = (u8 *)current + current->commit;
		if (current->flags & ArenaFlag_LargePages)
		{
			commit_memory_large(cmt_ptr, commit_size);
		}
		else
		{
			commit_memory(cmt_ptr, commit_size);
		}

		AsanPoisonMemoryRegion(cmt_ptr, commit_size);
		current->commit = cmt_pst_clamped;
	}

	// gab : push onto current block
	void *result = 0;
	if (current->commit >= pos_pst)
	{
		result = (u8 *)current + pos_pre;
		current->pos = pos_pst;
		AsanUnpoisonMemoryRegion(result, size);
		MemoryZero(result, size_to_zero);
	}

	// gab : panic on failure
	#if OS_FEATURE_GRAPHICAL
	if (Unlikely(result == 0))
	{
		wm_graphical_message(1, str8_lit("fatal allocation failure"), str8_lit("unexpected memory allocation failure."));
		abort_self(1);
	}
	#endif

	return result;
}

u64 arena_pos(Arena *arena)
{
	Arena *current = arena->current;
	u64 pos = current->base_pos + current->pos;

	return pos;
}

void arena_pop_to(Arena *arena, u64 pos)
{
	u64 big_pos = ClampBot(ARENA_HEADER_SIZE, pos);
	Arena *current = arena->current;

#if ARENA_FREE_LIST
	for (Arena *prev = 0; current->base_pos >= big_pos; current = prev)
	{
		prev = current->prev;
		current->pos = ARENA_HEADER_SIZE;
		SLLStackPush_N(arena->free_last, current, prev);
		AsanPoisonMemoryRegion((u8*)current + ARENA_HEADER_SIZE, current->reserve - ARENA_HEADER_SIZE);
	}
#else
	for (Arena *prev = 0; current->base_pos >= big_pos; current = prev)
	{
		prev = current->prev;
		AsanUnpoisonMemoryRegion(current, current->commit);
		release_memory(current, current->reserve);
	}
#endif

	arena->current = current;
	u64 new_pos = big_pos - current->base_pos;
	AssertAlways(new_pos <= current->pos);
	AsanPoisonMemoryRegion((u8*)current + new_pos, (current->pos - new_pos));
	current->pos = new_pos;
}

//- gab : arena push/pop helpers

void arena_clear(Arena *arena)
{
	arena_pop_to(arena, 0);
}

void arena_pop(Arena *arena, u64 amt)
{
	u64 pos_old = arena_pos(arena);
	u64 pos_new = pos_old;
	if (amt < pos_old)
	{
		pos_new = pos_old - amt;
	}

	arena_pop_to(arena, pos_new);
}

//- rjf: temporary arena scopes

Temp temp_begin(Arena *arena)
{
	u64 pos = arena_pos(arena);
	Temp temp = {arena, pos};
	return temp;
}

void temp_end(Temp temp)
{
	arena_pop_to(temp.arena, temp.pos);
}