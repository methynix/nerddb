#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "nerddb.h"

#define DEFAULT_DB_PATH "data.ndb"

static void print_usage(void) {
    fprintf(stderr,
            "Usage:\n"
            "  nerddb set <key> <value>\n"
            "  nerddb get <key>\n"
            "  nerddb del <key>\n"
            "  nerddb compact\n");
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        print_usage();
        return 1;
    }

    NERDDB db;
    if (ndb_open(&db, DEFAULT_DB_PATH) != 0) {
        return 1;
    }

    const char *cmd = argv[1];
    int status = 0;

    if (strcmp(cmd, "set") == 0) {
        if (argc != 4) {
            fprintf(stderr, "Error: 'set' requires <key> and <value>\n");
            status = 1;
        } else if (ndb_set(&db, argv[2], argv[3]) != 0) {
            fprintf(stderr, "Error: failed to set key '%s'\n", argv[2]);
            status = 1;
        } else {
            printf("OK\n");
        }
    } else if (strcmp(cmd, "get") == 0) {
        if (argc != 3) {
            fprintf(stderr, "Error: 'get' requires <key>\n");
            status = 1;
        } else {
            char *val = NULL;
            if (!ndb_get(&db, argv[2], &val)) {
                fprintf(stderr, "Error: key '%s' not found\n", argv[2]);
                status = 1;
            } else {
                printf("%s\n", val);
                free(val);
            }
        }
    } else if (strcmp(cmd, "del") == 0) {
        if (argc != 3) {
            fprintf(stderr, "Error: 'del' requires <key>\n");
            status = 1;
        } else {
            int rc = ndb_del(&db, argv[2]);
            if (rc == 1) {
                fprintf(stderr, "Error: key '%s' not found\n", argv[2]);
                status = 1;
            } else if (rc != 0) {
                fprintf(stderr, "Error: failed to delete key '%s'\n", argv[2]);
                status = 1;
            } else {
                printf("DELETED\n");
            }
        }
    } else if (strcmp(cmd, "compact") == 0) {
        if (argc != 2) {
            fprintf(stderr, "Error: 'compact' takes no arguments\n");
            status = 1;
        } else if (ndb_compact(&db) != 0) {
            fprintf(stderr, "Error: compaction failed\n");
            status = 1;
        } else {
            printf("COMPACTED\n");
        }
    } else {
        fprintf(stderr, "Error: unknown command '%s'\n", cmd);
        print_usage();
        status = 1;
    }

    ndb_close(&db);
    return status;
}