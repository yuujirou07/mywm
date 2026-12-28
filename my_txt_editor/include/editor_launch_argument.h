#ifndef EDITOR_LAUNCH_ARGUMENT_H
#define EDITOR_LAUNCH_ARGUMENT_H




#include <stdint.h>

struct editor_input_context;



typedef struct{
    int16_t arg_idx;
    const char *arg_str;
    int (*handler)(struct editor_input_context *,const char *);
}ARGUMENT_DATA;


int sttime(struct editor_input_context *ctx,const char *);
int version(struct editor_input_context *ctx,const char *);


static const ARGUMENT_DATA LAUNCH_ARGUMENT_DATA_ARRY[] = 
    {
        {-1,"sttime",sttime},
        {-1,"--version",version}
    };


#define LAUNCH_ARGUMENT_DATA_ARRY_NUM (sizeof(LAUNCH_ARGUMENT_DATA_ARRY) / sizeof(LAUNCH_ARGUMENT_DATA_ARRY[0]))


int parse_argument(struct editor_input_context *ctx,int argc,char *argv[]);



#endif