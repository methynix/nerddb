#ifndef NERDDB_H
#define NERDDB_H

#include<stdio.h>

typedef struct {
    FILE *fp;
    const char * path;
} NERDDB;

int open_db(NERDDB* db,const char path);
void close_db(NERDDB* db);