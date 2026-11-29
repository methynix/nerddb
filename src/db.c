#include<stdio.h>
#include<string.h>
#include "nerddb.h"


int open_db(NERDDB* db,const char path){
if(!db && !path){
    printf("Either the struct or the path is missing");
    return -1;
}
db->fp=fopen(path,"a+b");
if(!db->fp){
    printf("The file couldnot be opened!");
    return 1;
}
db->path=path;
return 0;
}

void close_db(NERDDB* db){
fclose(path);
db->path=NULL;
}