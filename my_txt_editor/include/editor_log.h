#ifndef ERROR_LOG_H_
#define ERROR_LOG_H_

#include <stdio.h>

#define ERROR_MSG_SIZE_MAX_ 1024 // 1件の整形済みエラーメッセージへ確保するバイト数。
#define LOG_MSG_SIZE_MAX_ 1024


#define EDITOR_LOG_DIR_ "log_data"
#define EDITOR_ERROR_LOG_FILE_NAME_ "editor_error_log.txt"

int set_error_log_file(const char *relative_path);
int close_error_log_file();
void error_log_write(const char *error_comment);
void editor_log(const char msg[],const char *date,const char *time,const char *file,int line);
int set_log_file(const char *relative_path);
int close_editor_log();
int open_log_file(void);

// 式名、ソースファイル、行番号を整形して現在のエラーログへ書き込む。

#define wrp_stderr_puts_(msg)\
do{\
    fprintf(\
        stderr,\
        "MSG: %.*s FILE: %s  LINE: %d DATE: %s TIME: %s\n",\
        LOG_MSG_SIZE_MAX_,(msg),__FILE__,__LINE__,__DATE__,__TIME__);\
    fflush(stderr);\
}while(0)


// editor_logへmsgとビルド日時、呼び出し元のファイル名と行番号を渡す。set_log_file()で出力先を設定済みであること。
#define editor_log_msg_(msg) do{editor_log((msg),__DATE__,__TIME__,__FILE__,__LINE__);}while(0)\


#define error_log_(msg) do{char fin_msg[ERROR_MSG_SIZE_MAX_];\
    snprintf(fin_msg,sizeof(fin_msg),\
    "ERROR:# %s FILE: %s  LINE: %d DATE: %s TIME: %s\n",\
    #msg,__FILE__,__LINE__,__DATE__,__TIME__);\
    error_log_write(fin_msg);\
}while(0)








#endif
