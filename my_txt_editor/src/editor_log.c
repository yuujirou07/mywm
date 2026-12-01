#include "editor_log.h"
#include "path_util.h"

#include <linux/limits.h>
#include <stddef.h>
#include <stdio.h>
#include<stdlib.h>
#include <string.h>
#include "editor_types.h"



static FILE *error_file = NULL;
static FILE *log_file = NULL;

int open_log_file(void)
{
    if(set_error_log_file(EDITOR_LOG_DIR_ "/" EDITOR_ERROR_LOG_FILE_NAME_) < 0){
        wrp_stderr_puts_("can not set error log file");
        return EXIT_SUCCESS;
    }
    if(set_log_file(EDITOR_LOG_DATA_) != 0){
        wrp_stderr_puts_("can not open log file");
        return EXIT_SUCCESS;
    }
    return 0;
}




// エラーログの出力先を初回だけ開く。relative_pathはmy_txt_editor/直下からの相対パス。
// 返り値: 成功0、失敗-1。開いたFILEはこのモジュールが保持し、close_error_log_file()が閉じる。
int set_error_log_file(const char *relative_path){
    if(relative_path == NULL){
        wrp_stderr_puts_("argument error");
        return -1;
    }

    char file_path[PATH_MAX];
    if(editor_path_from_config_home(file_path,sizeof(file_path),relative_path) != 0){
        wrp_stderr_puts_("can not resolve error_file path");
        return -1;
    }

    //error_fileがNULLじゃないとfcloseする
    if(error_file != NULL){
        int rt = fclose(error_file);
        error_file = NULL;  // 失敗してもFILEは無効なので必ずNULLへ戻す
        if(rt != 0){
            wrp_stderr_puts_("can not close error_file");
            return -1;
        }
    }

    error_file = fopen(file_path,"a");

    //開けなかったことを通知する
    if(error_file == NULL){
        wrp_stderr_puts_("can not open error_file");
        return -1;
    }
    return 0;
}

// ログファイルをexeのあるディレクトリからの相対パスで開く。すでに開いていれば開き直す。
// 返り値: 成功時0、引数不正・パス解決失敗・オープン失敗は-1。
int set_log_file(const char *relative_path){
    if(relative_path == NULL){
        error_log_("argument error pal: NULL");
        wrp_stderr_puts_("argument error pal: NULL");
        return -1;
    }

    char log_file_path[PATH_MAX];
    if(editor_path_from_config_home(log_file_path,sizeof(log_file_path),relative_path) != 0){
        error_log_("can not resolve log file path");
        wrp_stderr_puts_("can not resolve log file path");
        return -1;
    }

    if(log_file != NULL){
        int rt = fclose(log_file);
        log_file = NULL;  // 失敗してもFILEは無効なので必ずNULLへ戻す
        if(rt != 0){
            error_log_("can not close log_file");
            wrp_stderr_puts_("can not close log_file");
            return -1;
        }
    }  

    log_file = fopen(log_file_path,"a");


    if(log_file == NULL){
        error_log_("can not open log file");
        wrp_stderr_puts_("can not open log file");
        return -1;
    }
    return 0;
}

// モジュールが保持するログFILEを閉じる。未設定なら何もしない。
// 返り値: 成功0、未設定またはfclose()失敗は-1。
int close_error_log_file(){
    if(error_file == NULL){
        wrp_stderr_puts_("error_file is NULL so can not close error_file");
        return -1;
    }

    int rt = fclose(error_file);
    error_file = NULL;
    if(rt != 0){
        wrp_stderr_puts_("can not close error_file");
        return -1;
    }
    return 0;   
}

// 設定済みログへ最大ERROR_MSG_SIZE_MAXバイトを書き込む。
// 引数: error_comment=NUL終端された出力文字列。 返り値: なし。ログファイルが未設定なら何もしない。
void error_log_write(const char *error_comment){
    if(error_file == NULL){
        wrp_stderr_puts_("sorry can not open error_log_write ");
        exit(EXIT_FAILURE);
        return;
    }
    fputs(error_comment,error_file);
    size_t err_str_len = strlen(error_comment);
    if(error_comment[err_str_len - 2] != NUL_){
        fputc(NUL_,error_file);
    }
    fflush(error_file);

    return;
}



// メッセージと日時・出力元(ファイル名・行番号)を1行としてログファイルへ書き込む。
// NULLの引数は"unknown"として扱う。ログファイル未オープン時は何も書かずに戻る。
void editor_log(const char msg[],const char date[],const char time[],const char file[],int line){
    if(log_file == NULL){
        error_log_("can not open editor log file");
        return;
    }

    if(msg == NULL){
        msg = "unknown";
    }
    if(date == NULL){
        date = "unknown";
    }
    if(time == NULL){
        time = "unknown";
    }
    if(file == NULL){
        file = "unknown";
    }

    if(fprintf(log_file," LOG: %s DATE: %s TIME: %s FILE: %s LINE: %d\n",msg,date,time,file,line) < 0){
        error_log_("can not puts log data");
        wrp_stderr_puts_("can not puts log data");
    }
    else{
        fflush(log_file);
    }

    return;
}



// 開いているログファイルを閉じる。
// 返り値: 成功時0、未オープンまたはfclose失敗時は負の値。
int close_editor_log(){
    if(log_file == NULL){
        wrp_stderr_puts_("log_file is NULL so can not close log_file");
        return -1;
    }

    int rt = fclose(log_file);
    if(rt < 0){
        wrp_stderr_puts_("can not close log_file");
        return rt;
    }
    log_file = NULL;
    return 0;
}