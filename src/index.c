#include <stdlib.h>
#include <string.h>
#include "index.h"

static size_t hash_key(const char *key) {
    // FNV-1a
    size_t h = 1469598103934665603ULL;
    for (const unsigned char *p = (const unsigned char *)key; *p; p++) {
        h ^= *p;
        h *= 1099511628211ULL;
    }
    return h;
}

static char *dup_str(const char *s) {
    size_t n = strlen(s) + 1;
    char *d = malloc(n);
    if (d) memcpy(d, s, n);
    return d;
}

int ndb_index_init(NdbIndex *idx, size_t initial_cap) {
    if (!idx) return -1;
    if (initial_cap < 8) initial_cap = 8;
    idx->slots = calloc(initial_cap, sizeof(NdbSlot));
    if (!idx->slots) return -1;
    idx->capacity = initial_cap;
    idx->count = 0;
    idx->tombstones = 0;
    return 0;
}

void ndb_index_free(NdbIndex *idx) {
    if (!idx || !idx->slots) return;
    for (size_t i = 0; i < idx->capacity; i++) {
        if (idx->slots[i].state == SLOT_OCCUPIED) {
            free(idx->slots[i].key);
        }
    }
    free(idx->slots);
    idx->slots = NULL;
    idx->capacity = 0;
    idx->count = 0;
    idx->tombstones = 0;
}

// Returns slot index of key, or (size_t)-1 if absent.
static size_t find_slot(const NdbIndex *idx, const char *key) {
    size_t i = hash_key(key) % idx->capacity;
    for (size_t n = 0; n < idx->capacity; n++) {
        const NdbSlot *s = &idx->slots[i];
        if (s->state == SLOT_EMPTY) return (size_t)-1;
        if (s->state == SLOT_OCCUPIED && strcmp(s->key, key) == 0) return i;
        i = (i + 1) % idx->capacity;
    }
    return (size_t)-1;
}

static int resize(NdbIndex *idx, size_t new_cap) {
    NdbIndex fresh;
    if (ndb_index_init(&fresh, new_cap) != 0) return -1;

    for (size_t i = 0; i < idx->capacity; i++) {
        if (idx->slots[i].state != SLOT_OCCUPIED) continue;
        size_t j = hash_key(idx->slots[i].key) % fresh.capacity;
        while (fresh.slots[j].state != SLOT_EMPTY) {
            j = (j + 1) % fresh.capacity;
        }
        fresh.slots[j] = idx->slots[i]; // take ownership of key
        fresh.count++;
    }

    free(idx->slots);
    *idx = fresh;
    return 0;
}

int ndb_index_put(NdbIndex *idx, const char *key, long offset) {
    if (!idx || !idx->slots || !key) return -1;

    size_t found = find_slot(idx, key);
    if (found != (size_t)-1) {
        idx->slots[found].offset = offset;
        return 0;
    }

    // Keep load (live + tombstones) under 70%
    if ((idx->count + idx->tombstones + 1) * 10 > idx->capacity * 7) {
        size_t new_cap = (idx->count + 1) * 2 > idx->capacity ? idx->capacity * 2 : idx->capacity;
        if (resize(idx, new_cap) != 0) return -1;
    }

    char *copy = dup_str(key);
    if (!copy) return -1;

    size_t i = hash_key(key) % idx->capacity;
    while (idx->slots[i].state == SLOT_OCCUPIED) {
        i = (i + 1) % idx->capacity;
    }
    if (idx->slots[i].state == SLOT_TOMBSTONE) idx->tombstones--;

    idx->slots[i].key = copy;
    idx->slots[i].offset = offset;
    idx->slots[i].state = SLOT_OCCUPIED;
    idx->count++;
    return 0;
}

bool ndb_index_get(const NdbIndex *idx, const char *key, long *out_offset) {
    if (!idx || !idx->slots || !key) return false;
    size_t i = find_slot(idx, key);
    if (i == (size_t)-1) return false;
    if (out_offset) *out_offset = idx->slots[i].offset;
    return true;
}

bool ndb_index_remove(NdbIndex *idx, const char *key) {
    if (!idx || !idx->slots || !key) return false;
    size_t i = find_slot(idx, key);
    if (i == (size_t)-1) return false;
    free(idx->slots[i].key);
    idx->slots[i].key = NULL;
    idx->slots[i].state = SLOT_TOMBSTONE;
    idx->count--;
    idx->tombstones++;
    return true;
}
