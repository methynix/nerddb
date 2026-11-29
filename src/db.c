#include<stdio.h>
#include<string.h>
#include "nerddb.h"


int ndb_open(NERDDB* db,const char* path){
if(!db || !path){
    printf("Either the struct or the path is missing");
    return -1;
}
db->fp=fopen(path,"a+b");
if(!db->fp){
    printf("The file couldnot be opened!");
    return -1;
}
db->path=path;
return 0;
}

void ndb_close(NERDDB* db){
    if(db && db->fp){
fclose(db->fp);
db->fp=NULL;
    }
}