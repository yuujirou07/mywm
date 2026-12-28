#include <string.h>
#include <stdio.h>
#include<stdlib.h>



#include "editor.h"
#include "editor_launch_argument.h"
#include "editor_log.h"
#include "path_util.h"

// parse_argument()が解決した起動時間ログのパス。関数から借用されるため静的領域で保持する。
static char startuptime_log_file_path_name[PATH_MAX];

// 起動引数をctxへ反映する。返り値: 起動時間ログを記録するなら0、それ以外1。
int parse_argument(struct editor_input_context *ctx,int argc,char *argv[]){
    if(ctx == NULL || ctx->state == NULL || argv == NULL ||
       argc <= startuptime_log_file_argument_num_){
        return 1;
    }

    
    for(uint16_t i = 1;i < argc;i++){
        for(uint16_t j = 0;j < LAUNCH_ARGUMENT_DATA_ARRY_NUM;j++){
            if(LAUNCH_ARGUMENT_DATA_ARRY[j].arg_idx == i || 
                LAUNCH_ARGUMENT_DATA_ARRY[j].arg_idx <= 0){
                    
               if(strcmp(argv[i],LAUNCH_ARGUMENT_DATA_ARRY[j].arg_str) == 0){
                    LAUNCH_ARGUMENT_DATA_ARRY[j].handler(ctx,argv[i]);
               }
            }
        }
    }

    return 0;
}


int sttime(struct editor_input_context *ctx,const char *argv){
    (void)argv;
    // スタートメニューはこのパスを借用するだけなので、寿命のある静的領域へ格納する。
    if(editor_path_from_config_home(
        startuptime_log_file_path_name,
        sizeof(startuptime_log_file_path_name),
        STARTUPTIME_LOG_RELATIVE_PATH_) != 0){
            
        error_log_write("path to long");
        return -1;
    }
    ctx->start_menu_screen.startup_log_path = startuptime_log_file_path_name;
    
    return 0;
}

int version(struct editor_input_context *ctx,const char *argv){
    (void)ctx;
    (void)argv;
    printf("my_txt_editor %.1f\n",my_txt_editor_var_);
    exit(1);
    return 0;
}
