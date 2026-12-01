#ifndef NERDDB_H
#define NERDDB_H

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include "index.h"

#define NDB_FLAG_LIVE      0x00
#define NDB_FLAG_TOMBSTONE 0x01
#define NDB_HEADER_SIZE    13
#define NDB_MAX_KEY_SIZE   4096
#define NDB_MAX_VAL_SIZE   (1024 * 1024)

typedef struct {
    FILE *fp;
    const char *path;
    NdbIndex index;
} NERDDB;

int ndb_open(NERDDB *db, const char *path);
void ndb_close(NERDDB *db);

int ndb_append(NERDDB *db, uint8_t flags, const char *key, const char *val, long *out_offset);
int ndb_read_at(NERDDB *db, long offset, uint8_t *out_flags, char **out_key, char **out_val);

int ndb_set(NERDDB *db, const char *key, const char *val);
bool ndb_get(NERDDB *db, const char *key, char **out_val);
int ndb_del(NERDDB *db, const char *key);
int ndb_compact(NERDDB *db);

#endif