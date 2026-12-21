#pragma once

#include "core.h"
#include "string.h"

typedef struct KeyValuePair
{
	union {
		String8 key_string;
		void   *key_raw;
		u32     key_u32;
		u64     key_u64;
	};

	union {
		String8  value_string;
		void    *value_raw;
		u32      value_u32;
		u64      value_u64;
	};
} KeyValuePair;

typedef struct BucketNode
{
	KeyValuePair       v;

	struct BucketNode *next;
	struct BucketNode *prev;
} BucketNode;

typedef struct BucketList
{
	BucketNode *first;
	BucketNode *last;
} BucketList;

typedef struct HashTable
{
	u64         count;
	u64         cap;
	BucketList *buckets;
	BucketList  free_buckets;
} HashTable;

////////////////////////////////
//~ gab : already implemented 

HashTable* hash_table_init(Arena *arena, u64 cap);

BucketNode* hash_table_push(Arena *arena, HashTable *ht, u64 hash, KeyValuePair kv);
BucketNode* hash_table_push_u64_u64(Arena *arena, HashTable *ht, u64 key, u64 value);

BucketNode* hash_table_search_u64(HashTable *ht, u64 key);
BucketNode* hash_table_bucket_from_hash(HashTable *ht, u64 hash);

u64 hash_table_hasher(String8 string);

BucketNode* bucket_list_pop(BucketList *list);
void bucket_list_concat_in_place(BucketList *list, BucketList *to_concat);

void hash_table_purge(HashTable *ht);

BucketNode* hash_table_push_string_raw(Arena *arena, HashTable *ht, String8 key, void *value);
BucketNode* hash_table_push_string_u64(Arena *arena, HashTable *ht, String8 key, u64 value);
BucketNode* hash_table_push_u64_raw(Arena *arena, HashTable *ht, u64 key, void *value);
BucketNode* hash_table_push_raw_raw(Arena *arena, HashTable *ht, void *key, void *value);

BucketNode* hash_table_search_string(HashTable *ht, String8 key);
BucketNode* hash_table_search_raw(HashTable *ht, void *key);

bool hash_table_search_string_u64(HashTable *ht, String8 key, u64 *value_out);

void* hash_table_search_u64_raw(HashTable *ht, u64 key);

void hash_table_purge_item(HashTable *ht, u64 hash, BucketNode *node);
bool hash_table_purge_u64(HashTable *ht, u64 key);
bool hash_table_purge_string(HashTable *ht, String8 key);

KeyValuePair* key_value_pairs_from_hash_table(Arena *arena, HashTable *ht);

////////////////////////////////
//~ gab : thread types

/*
// --- Bucket List -------------------------------------------------------------


// --- Hash Table --------------------------------------------------------------



internal BucketNode * hash_table_push_u32_string   (Arena *arena, HashTable *ht, u32     key,  String8       value);
internal BucketNode * hash_table_push_u64_string   (Arena *arena, HashTable *ht, u64     key,  String8       value);
internal BucketNode * hash_table_push_string_string(Arena *arena, HashTable *ht, String8 key,  String8       value);
internal BucketNode * hash_table_push_path_string  (Arena *arena, HashTable *ht, String8 key,  String8       value);
internal BucketNode * hash_table_push_u32_raw      (Arena *arena, HashTable *ht, u32     key,  void         *value);
internal BucketNode * hash_table_push_path_raw     (Arena *arena, HashTable *ht, String8 path, void         *value);
internal BucketNode * hash_table_push_path_u64     (Arena *arena, HashTable *ht, String8 path, u64           value);
internal BucketNode * hash_table_push_u32_u32      (Arena *arena, HashTable *ht, u32     key,  u32           value);

internal BucketNode * hash_table_search_u32     (HashTable *ht, u32     key);
internal BucketNode * hash_table_search_path    (HashTable *ht, String8 key);

internal B32 hash_table_search_path_u64     (HashTable *ht, String8 key, u64     *value_out);
internal B32 hash_table_search_string_string(HashTable *ht, String8 key, String8 *value_out);
internal B32 hash_table_search_u32_u32      (HashTable *ht, u32 key,     u32     *value_out);

internal void * hash_table_search_string_raw(HashTable *ht, String8 key);
internal void * hash_table_search_path_raw  (HashTable *ht, String8 key);
internal void * hash_table_search_raw_raw   (HashTable *ht, void   *key);


// --- Key Value Helpers -------------------------------------------------------

internal u32 *          keys_from_hash_table_u32       (Arena *arena, HashTable *ht);
internal u64 *          keys_from_hash_table_u64       (Arena *arena, HashTable *ht);
internal void *         keys_from_hash_table_raw       (Arena *arena, HashTable *ht);

internal String8        keys_from_hash_table_str8      (Arena *arena, HashTable *ht);

internal void sort_key_value_pairs_as_u32             (KeyValuePair *pairs, u64 count);
internal void sort_key_value_pairs_as_u64             (KeyValuePair *pairs, u64 count);
internal void sort_key_value_pairs_as_string_sensitive(KeyValuePair *pairs, u64 count);

internal String8 ** str8_from_key_value_pairs(Arena *arena, KeyValuePair *v, u64 count);

// --- Misc --------------------------------------------------------------------

internal u64Array    remove_duplicates_u64_array(Arena *arena, u64Array arr);
internal String8List remove_duplicates_str8_list(Arena *arena, String8List list);

///////////////////////////////////////////////////////////////////////////////////////////

typedef union
{
	String8 key_string;
	void   *key_raw;
	u32     key_u32;
	u64     key_u64;
} HashMapKey;

typedef union
{
	String8  value_string;
	void    *value_raw;
	u32      value_u32;
	u64      value_u64;
} HashMapValue;

typedef struct
{
	HashMapKey   key;
	HashMapValue value;
} HashMapKeyValue;

typedef union HashMapNode HashMapNode;
union HashMapNode
{
	struct {
		HashMapNode     *children[4];
		HashMapKeyValue  v;
		B32              is_live;
	};
	HashMapNode *next;
};

typedef struct HashMap
{
	HashMapNode *root;
	u64          count;
	u64          tombstone_count;
	HashMapNode *free_list;
} HashMap;

#define HASH_MAP_KEY_MATCH(name) B32 name(HashMapKey *a, HashMapKey *b)
typedef HASH_MAP_KEY_MATCH(HashMapKeyMatchFunc);

internal u64 hash_map_hasher(String8 string);

internal HashMapNode * hash_map_search(HashMap *hm, u64 hash, HashMapKey key, HashMapKeyMatchFunc *match_func);
internal HashMapNode * hash_map_push(Arena *arena, HashMap *hm, u64 hash, HashMapKeyValue key_value, HashMapKeyMatchFunc *match_func);
internal B32  hash_map_purge_item(HashMap *hm, u64 hash, HashMapKey key, HashMapKeyMatchFunc *match_func);
internal void hash_map_purge(HashMap *hm);

internal HashMapNode * hash_map_push_string_string(Arena *arena, HashMap *hm, String8 key,  String8  value);
internal HashMapNode * hash_map_push_string_raw   (Arena *arena, HashMap *hm, String8 key,  void    *value);
internal HashMapNode * hash_map_push_string_u64   (Arena *arena, HashMap *hm, String8 key,  u64      value);
internal HashMapNode * hash_map_push_u32_raw      (Arena *arena, HashMap *hm, u32 key,      void    *value);
internal HashMapNode * hash_map_push_u32_string   (Arena *arena, HashMap *hm, u32 key,      String8  value);
internal HashMapNode * hash_map_push_u64_raw      (Arena *arena, HashMap *hm, u64 key,      void    *value);
internal HashMapNode * hash_map_push_u64_string   (Arena *arena, HashMap *hm, u64 key,      String8  value);
internal HashMapNode * hash_map_push_u64_u64      (Arena *arena, HashMap *hm, u64 key,      u64      value);
internal HashMapNode * hash_map_push_raw_raw      (Arena *arena, HashMap *hm, void *key,    void    *value);
internal HashMapNode * hash_map_push_raw_u64      (Arena *arena, HashMap *hm, void *key,    u64      value);
internal HashMapNode * hash_map_push_path_u64     (Arena *arena, HashMap *hm, String8 path, u64      value);
internal HashMapNode * hash_map_push_path_string  (Arena *arena, HashMap *hm, String8 path, String8  value);
internal HashMapNode * hash_map_push_path_raw     (Arena *arena, HashMap *hm, String8 path, void    *value);

internal void *    hash_map_search_stringf_raw  (HashMap *hm, char *fmt, ...);
internal void *    hash_map_search_string_raw   (HashMap *hm, String8 key);
internal String8 * hash_map_search_string_string(HashMap *hm, String8 key);
internal u32 *     hash_map_search_string_u32   (HashMap *hm, String8 key);
internal u64 *     hash_map_search_string_u64   (HashMap *hm, String8 key);
internal u64 *     hash_map_search_path_u64     (HashMap *hm, String8 key);
internal String8 * hash_map_search_path_string  (HashMap *hm, String8 key);
internal void *    hash_map_search_path_raw     (HashMap *hm, String8 key);
internal void *    hash_map_search_u64_raw      (HashMap *hm, u64     key);
internal u64 *     hash_map_search_u64_u64      (HashMap *hm, u64     key);
internal String8 * hash_map_search_u64_string   (HashMap *hm, u64     key);
internal void *    hash_map_search_raw_raw      (HashMap *hm, void   *key);
internal u64 *     hash_map_search_raw_u64      (HashMap *hm, void   *key);

internal HashMapKeyValue * key_value_from_hash_map  (Arena *arena, HashMap *hm);
internal u32 *             keys_from_hash_map_u32   (Arena *arena, HashMap *hm);
internal u64 *             keys_from_hash_map_u64   (Arena *arena, HashMap *hm);
internal String8 *         keys_from_hash_map_string(Arena *arena, HashMap *hm);
internal void *            keys_from_hash_map_raw   (Arena *arena, HashMap *hm);
internal u64 *             values_from_hash_map_u64 (Arena *arena, HashMap *hm);

internal void sort_hash_map_key_value_u32   (HashMapKeyValue *pairs, u64 count);
internal void sort_hash_map_key_value_u64   (HashMapKeyValue *pairs, u64 count);
internal void sort_hash_map_key_value_string(HashMapKeyValue *pairs, u64 count);
*/
