#ifndef NDB_INDEX_H
#define NDB_INDEX_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

typedef enum {
    SLOT_EMPTY = 0,
    SLOT_OCCUPIED,
    SLOT_TOMBSTONE
} NdbSlotState;

typedef struct {
    char *key;
    long offset;
    NdbSlotState state;
} NdbSlot;

typedef struct {
    NdbSlot *slots;
    size_t capacity;
    size_t count;     // active live keys
    size_t tombstones; // deleted slots still occupying probe chains
} NdbIndex;

int ndb_index_init(NdbIndex *idx, size_t initial_cap);
void ndb_index_free(NdbIndex *idx);
int ndb_index_put(NdbIndex *idx, const char *key, long offset);
bool ndb_index_get(const NdbIndex *idx, const char *key, long *out_offset);
bool ndb_index_remove(NdbIndex *idx, const char *key);

#endif