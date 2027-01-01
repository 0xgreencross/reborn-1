#pragma once
#include <stddef.h>
typedef struct ce_file FILE; extern FILE ce_out,ce_err;
#define stdout (&ce_out)
#define stderr (&ce_err)
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
FILE*fopen(const char*,const char*);int fclose(FILE*);int fputc(int,FILE*);int fgetc(FILE*);int fseek(FILE*,long,int);long ftell(FILE*);int fflush(FILE*);
unsigned fread(void*,unsigned,unsigned,FILE*);unsigned fwrite(const void*,unsigned,unsigned,FILE*);char*fgets(char*,int,FILE*);
int snprintf(char*,unsigned,const char*,...);int printf(const char*,...);int fprintf(FILE*,const char*,...);int sscanf(const char*,const char*,...);void perror(const char*);
