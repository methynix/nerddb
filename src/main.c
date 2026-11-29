#include<stdio.h>
#include<string.h>
#include "nerddb.h"

#define DEFAULT_DB_PATH "data.ndb"


void print_usage(void){
fprintf(stderr,
"nerddb usage \n"
"nerddb set <key> <value>\n"
"nerddb get <key>\n"
"nerddb del <key>\n"
"nerddb compact\n"
);
}


int main (int argc,char * argv[]){
if(argc<2){
    print_usage();
    return -1;
}

char * cmd=argv[1];
int status=0;
NERDDB* db;
if(ndb_open(&db,DEFAULT_DB_PATH)){
    return 1;
}
//for setting 
if(strcmp("set",cmd)==0){
    if(argc!=4){
        perror("The set command should have a key and a value");
        status=1;
    }
    else{
    printf("Succesfully set %s key to %s value \n",argv[2],argv[3]);
    }
}

//for getting
else if(strcmp("get",cmd)==0){
    if(argc!=3){
        perror("The get command should have a key only");
        status=1;
    }
    else{
    printf("Successfully got %s",argv[2]);
    }
}

//for deleting
else if(strcmp("del",cmd)==0){
    if(argc!=3){
        perror("The del command should have a key only");
        status=1;
    }
    else{
    printf("Succesfully deleted %s",argv[2]);
    }
}

//for compacting
else if(strcmp("compact",cmd)==0){
    if(argc!=2){
        perror("The compact command needs no arguments");
        return -1;
    }
    else{
    printf("Compacted successfully!");
    }
}
ndb_close(&db);
    return status;
}