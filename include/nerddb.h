#ifndef NERDDB_H
#define NERDDB_H

#include<stdio.h>

typedef struct {
    FILE *fp;
    const char * path;
} NERDDB;

int ndb_open(NERDDB* db,const char* path);
void ndb_close(NERDDB* db);

#endif