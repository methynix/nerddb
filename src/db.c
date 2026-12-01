#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "nerddb.h"

static int ndb_sync_file(FILE *fp) {
    if (!fp) return -1;
    if (fflush(fp) != 0) return -1;
    int fd = fileno(fp);
    if (fd < 0) return -1;
    return fsync(fd);
}

static int ndb_recover(NERDDB *db) {
    if (!db || !db->fp) return -1;

    if (fseek(db->fp, 0, SEEK_SET) != 0) return -1;

    for (;;) {
        long rec_offset = ftell(db->fp);
        if (rec_offset < 0) return -1;

        uint8_t header[NDB_HEADER_SIZE];
        size_t hdr_read = fread(header, 1, NDB_HEADER_SIZE, db->fp);

        // Clean end of log
        if (hdr_read == 0) {
            break;
        }

        // Partial/torn header from a crash: truncate back to last good record
        if (hdr_read < NDB_HEADER_SIZE) {
            fprintf(stderr, "nerddb: truncated header at offset %ld, truncating tail\n", rec_offset);
            if (ftruncate(fileno(db->fp), rec_offset) != 0) return -1;
            break;
        }

        uint8_t flags = header[4];
        uint32_t key_size = (uint32_t)header[5] |
                            ((uint32_t)header[6] << 8) |
                            ((uint32_t)header[7] << 16) |
                            ((uint32_t)header[8] << 24);
        uint32_t val_size = (uint32_t)header[9] |
                            ((uint32_t)header[10] << 8) |
                            ((uint32_t)header[11] << 16) |
                            ((uint32_t)header[12] << 24);

        if (key_size > NDB_MAX_KEY_SIZE || val_size > NDB_MAX_VAL_SIZE) {
            fprintf(stderr, "nerddb: invalid record sizes at offset %ld, truncating tail\n", rec_offset);
            if (ftruncate(fileno(db->fp), rec_offset) != 0) return -1;
            break;
        }

        // Seek back to start of record so ndb_read_at verifies full payload + CRC32
        char *key = NULL;
        char *val = NULL;
        if (ndb_read_at(db, rec_offset, &flags, &key, &val) != 0) {
            fprintf(stderr, "nerddb: corrupt record at offset %ld, truncating tail\n", rec_offset);
            if (ftruncate(fileno(db->fp), rec_offset) != 0) return -1;
            break;
        }

        // Advance file cursor past key + value for the next iteration
        long next_offset = rec_offset + (long)NDB_HEADER_SIZE + (long)key_size + (long)val_size;
        if (fseek(db->fp, next_offset, SEEK_SET) != 0) {
            free(key);
            free(val);
            return -1;
        }

        if (flags == NDB_FLAG_LIVE) {
            if (ndb_index_put(&db->index, key, rec_offset) != 0) {
                free(key);
                free(val);
                return -1;
            }
        } else if (flags == NDB_FLAG_TOMBSTONE) {
            ndb_index_remove(&db->index, key);
        }

        free(key);
        free(val);
    }

    return 0;
}

int ndb_open(NERDDB *db, const char *path) {
    if (!db || !path) {
        return -1;
    }

    db->fp = NULL;
    db->path = path;

    if (ndb_index_init(&db->index, 64) != 0) {
        return -1;
    }

    db->fp = fopen(path, "a+b");
    if (!db->fp) {
        perror("nerddb: failed to open database file");
        ndb_index_free(&db->index);
        return -1;
    }

    if (ndb_recover(db) != 0) {
        fclose(db->fp);
        db->fp = NULL;
        ndb_index_free(&db->index);
        return -1;
    }

    return 0;
}

void ndb_close(NERDDB *db) {
    if (!db) return;
    if (db->fp) {
        ndb_sync_file(db->fp);
        fclose(db->fp);
        db->fp = NULL;
    }
    ndb_index_free(&db->index);
}

int ndb_set(NERDDB *db, const char *key, const char *val) {
    if (!db || !db->fp || !key || !val) return -1;
    if (strlen(key) == 0 || strlen(key) > NDB_MAX_KEY_SIZE) {
        fprintf(stderr, "nerddb: key must be between 1 and %d bytes\n", NDB_MAX_KEY_SIZE);
        return -1;
    }
    if (strlen(val) > NDB_MAX_VAL_SIZE) {
        fprintf(stderr, "nerddb: value exceeds max size of %d bytes\n", NDB_MAX_VAL_SIZE);
        return -1;
    }

    long offset = 0;
    if (ndb_append(db, NDB_FLAG_LIVE, key, val, &offset) != 0) {
        return -1;
    }
    if (ndb_sync_file(db->fp) != 0) {
        return -1;
    }
    return ndb_index_put(&db->index, key, offset);
}

bool ndb_get(NERDDB *db, const char *key, char **out_val) {
    if (!db || !db->fp || !key || !out_val) return false;

    long offset = 0;
    if (!ndb_index_get(&db->index, key, &offset)) {
        return false;
    }

    uint8_t flags = 0;
    char *disk_key = NULL;
    char *disk_val = NULL;
    if (ndb_read_at(db, offset, &flags, &disk_key, &disk_val) != 0) {
        return false;
    }

    free(disk_key);
    if (flags != NDB_FLAG_LIVE) {
        free(disk_val);
        return false;
    }

    *out_val = disk_val;
    return true;
}

int ndb_del(NERDDB *db, const char *key) {
    if (!db || !db->fp || !key) return -1;

    long offset = 0;
    if (!ndb_index_get(&db->index, key, &offset)) {
        return 1; // key not found
    }

    if (ndb_append(db, NDB_FLAG_TOMBSTONE, key, "", NULL) != 0) {
        return -1;
    }
    if (ndb_sync_file(db->fp) != 0) {
        return -1;
    }

    ndb_index_remove(&db->index, key);
    return 0;
}

int ndb_compact(NERDDB *db) {
    if (!db || !db->fp || !db->path) return -1;

    char tmp_path[1024];
    int written = snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", db->path);
    if (written < 0 || (size_t)written >= sizeof(tmp_path)) return -1;

    FILE *tmp_fp = fopen(tmp_path, "wb");
    if (!tmp_fp) {
        perror("nerddb: failed to open temp file for compaction");
        return -1;
    }

    NdbIndex new_index;
    if (ndb_index_init(&new_index, db->index.capacity > 16 ? db->index.capacity : 16) != 0) {
        fclose(tmp_fp);
        remove(tmp_path);
        return -1;
    }

    // Swap file pointers temporarily to append only live entries into tmp_fp
    FILE *orig_fp = db->fp;
    db->fp = tmp_fp;

    for (size_t i = 0; i < db->index.capacity; i++) {
        if (db->index.slots[i].state == SLOT_OCCUPIED) {
            long old_off = db->index.slots[i].offset;

            db->fp = orig_fp;
            uint8_t flags = 0;
            char *disk_key = NULL;
            char *disk_val = NULL;
            int rc = ndb_read_at(db, old_off, &flags, &disk_key, &disk_val);
            db->fp = tmp_fp;

            if (rc != 0 || flags != NDB_FLAG_LIVE) {
                free(disk_key);
                free(disk_val);
                continue;
            }

            long new_off = 0;
            if (ndb_append(db, NDB_FLAG_LIVE, disk_key, disk_val, &new_off) != 0 ||
                ndb_index_put(&new_index, disk_key, new_off) != 0) {
                free(disk_key);
                free(disk_val);
                db->fp = orig_fp;
                fclose(tmp_fp);
                remove(tmp_path);
                ndb_index_free(&new_index);
                return -1;
            }

            free(disk_key);
            free(disk_val);
        }
    }

    db->fp = orig_fp;

    if (ndb_sync_file(tmp_fp) != 0) {
        fclose(tmp_fp);
        remove(tmp_path);
        ndb_index_free(&new_index);
        return -1;
    }

    fclose(tmp_fp);
    fclose(db->fp);
    db->fp = NULL;

    if (rename(tmp_path, db->path) != 0) {
        perror("nerddb: failed to replace log file after compaction");
        ndb_index_free(&new_index);
        return -1;
    }

    db->fp = fopen(db->path, "a+b");
    if (!db->fp) {
        perror("nerddb: failed to reopen compacted database");
        ndb_index_free(&new_index);
        return -1;
    }

    ndb_index_free(&db->index);
    db->index = new_index;
    return 0;
}