#include <stdlib.h>
#include <string.h>
#include "nerddb.h"

// Helper: Write a 32-bit unsigned int in Little-Endian format
static void write_u32(uint8_t *buf, uint32_t v) {
    buf[0] = (uint8_t)(v & 0xFF);
    buf[1] = (uint8_t)((v >> 8) & 0xFF);
    buf[2] = (uint8_t)((v >> 16) & 0xFF);
    buf[3] = (uint8_t)((v >> 24) & 0xFF);
}

// Helper: Read a 32-bit unsigned int in Little-Endian format
static uint32_t read_u32(const uint8_t *buf) {
    return (uint32_t)buf[0] |
           ((uint32_t)buf[1] << 8) |
           ((uint32_t)buf[2] << 16) |
           ((uint32_t)buf[3] << 24);
}

// Standard CRC32 checksum (zero dependencies)
static uint32_t crc32_update(uint32_t crc, const uint8_t *data, size_t len) {
    crc = ~crc;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int b = 0; b < 8; b++) {
            crc = (crc >> 1) ^ (0xEDB88320u & (uint32_t)(-(int32_t)(crc & 1)));
        }
    }
    return ~crc;
}

int ndb_append(NERDDB *db, uint8_t flags, const char *key, const char *val, long *out_offset) {
    if (!db || !db->fp || !key) return -1;

    uint32_t key_size = (uint32_t)strlen(key);
    uint32_t val_size = val ? (uint32_t)strlen(val) : 0;

    // Jump to the end of the file to record the exact starting offset
    if (fseek(db->fp, 0, SEEK_END) != 0) return -1;
    long offset = ftell(db->fp);
    if (offset < 0) return -1;

    // Pack the header (leaving bytes 0..3 for CRC)
    uint8_t header[NDB_HEADER_SIZE];
    header[4] = flags;
    write_u32(header + 5, key_size);
    write_u32(header + 9, val_size);

    // Compute CRC32 over: flags + key_size + val_size + key + val
    uint32_t crc = 0;
    crc = crc32_update(crc, header + 4, 9);
    crc = crc32_update(crc, (const uint8_t *)key, key_size);
    if (val_size > 0) {
        crc = crc32_update(crc, (const uint8_t *)val, val_size);
    }
    write_u32(header, crc);

    // Write header, key, and value sequentially
    if (fwrite(header, 1, NDB_HEADER_SIZE, db->fp) != NDB_HEADER_SIZE) return -1;
    if (fwrite(key, 1, key_size, db->fp) != key_size) return -1;
    if (val_size > 0 && fwrite(val, 1, val_size, db->fp) != val_size) return -1;

    fflush(db->fp);

    if (out_offset) *out_offset = offset;
    return 0;
}

int ndb_read_at(NERDDB *db, long offset, uint8_t *out_flags, char **out_key, char **out_val) {
    if (!db || !db->fp || offset < 0) return -1;

    if (fseek(db->fp, offset, SEEK_SET) != 0) return -1;

    uint8_t header[NDB_HEADER_SIZE];
    if (fread(header, 1, NDB_HEADER_SIZE, db->fp) != NDB_HEADER_SIZE) return -1;

    uint32_t stored_crc = read_u32(header);
    uint8_t flags       = header[4];
    uint32_t key_size   = read_u32(header + 5);
    uint32_t val_size   = read_u32(header + 9);

    // Allocate +1 byte for C string null terminator '\0'
    char *key = malloc(key_size + 1);
    char *val = malloc(val_size + 1);
    if (!key || !val) {
        free(key);
        free(val);
        return -1;
    }

    if (fread(key, 1, key_size, db->fp) != key_size ||
        (val_size > 0 && fread(val, 1, val_size, db->fp) != val_size)) {
        free(key);
        free(val);
        return -1;
    }

    key[key_size] = '\0';
    val[val_size] = '\0';

    // Recompute CRC32 and verify integrity
    uint32_t calc_crc = 0;
    calc_crc = crc32_update(calc_crc, header + 4, 9);
    calc_crc = crc32_update(calc_crc, (const uint8_t *)key, key_size);
    if (val_size > 0) {
        calc_crc = crc32_update(calc_crc, (const uint8_t *)val, val_size);
    }

    if (calc_crc != stored_crc) {
        fprintf(stderr, "nerddb: CRC mismatch at offset %ld (corrupted record!)\n", offset);
        free(key);
        free(val);
        return -1;
    }

    if (out_flags) *out_flags = flags;
    if (out_key)   *out_key = key; else free(key);
    if (out_val)   *out_val = val; else free(val);
    return 0;
}