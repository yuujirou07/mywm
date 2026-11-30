#include "keyboard/kbd_input_log.h"
#include "path_util.h"
#include <stdlib.h>
#include "editor_log.h"
#include "editor.h"

FILE *key_log_file = NULL;


// stateのキー履歴へ文字ch・get_wch結果result・入力時のscreen_stateを追加する。履歴は設定上限で打ち止めにする。
// 返り値: 追加0。上限(key_log_buffer_size)到達、または確保・再確保の失敗は-1。
int KL_add(struct editor_state *state,wchar_t ch,int result,screen_state screen_state){
    if(state->key_board_data.key_log_data.key_count >= 
            state->settings_data->key_log_settings.key_log_buffer_size){
        return -1; 
    }

    if(state->key_board_data.key_log_data.key_log == NULL){
        state->key_board_data.key_log_data.key_allocate_num = KEY_LOG_ALLOCATE_NUM_;
        state->key_board_data.key_log_data.key_count = 0;
        state->key_board_data.key_log_data.key_log = 
            malloc(sizeof(key_data) * 
                state->key_board_data.key_log_data.key_allocate_num);

        if(state->key_board_data.key_log_data.key_log == NULL){
            wrp_stderr_puts_("key log malloc error");
            return -1;
        }
    }
    else if(state->key_board_data.key_log_data.key_allocate_num <= 
        state->key_board_data.key_log_data.key_count){
        size_t tmp_realloc_num = 
            (state->key_board_data.key_log_data.key_count * 2 >= 
                state->settings_data->key_log_settings.key_log_buffer_size)?
                state->settings_data->key_log_settings.key_log_buffer_size:
                state->key_board_data.key_log_data.key_count * 2;
        

        key_data *tmp_key_data = 
            realloc(
                state->key_board_data.key_log_data.key_log,
                sizeof(key_data) * tmp_realloc_num
            );
        if(tmp_key_data == NULL){
            wrp_stderr_puts_("key log realloc error");
            return -1;
        }
        state->key_board_data.key_log_data.key_log = tmp_key_data;
        state->key_board_data.key_log_data.key_allocate_num = tmp_realloc_num;
    }

    key_data *tmp_key_log = 
        &state->key_board_data.key_log_data.key_log[state->key_board_data.key_log_data.key_count];
    tmp_key_log->screen_state = screen_state;
    tmp_key_log->input_result = result;
    tmp_key_log->key = ch;
    state->key_board_data.key_log_data.key_count++;
    return 0;
}


// 記録済みのキー履歴を全画面分まとめて返す。nへ件数を書き、空ならNULLで*nは0。
// 履歴配列はstateが所有する。KL_add()の再確保で無効になるため、取得後すぐに使う。
const key_data *KL_GetLog(struct editor_state *state,size_t *n){
    *n = state->key_board_data.key_log_data.key_count;
    if(*n == 0){
        return NULL;
    }
    return state->key_board_data.key_log_data.key_log;
}



// キー履歴の出力先ファイルを追記モードで開く。relative_pathはmy_txt_editor/直下からの相対パス。既に開いていれば何もしない。
// 返り値: 成功0、開けなかった場合-1(error_logへ記録する)。
int KL_open_key_log_file(const char *relative_path){
    if(key_log_file == NULL){
        char path[PATH_MAX];
        if(editor_path_from_config_home(path,sizeof(path),relative_path) != 0){
            error_log_("can not resolve key log file path");
            return -1;
        }
        key_log_file = fopen(path,"a+");
        if(key_log_file == NULL){
            error_log_("can not open key log file");
            return -1;
        }
    }
    return 0;
}

// stateが持つキー入力ログの先頭ポインタと件数を取得する。
// 返り値: 成功時0、引数がNULLなら-1。取得したログの所有権はstateにあり、解放しない。
int KL_get_key_data_log(struct editor_state *state,key_data **key,size_t *n){
    if(state == NULL || key == NULL || n == NULL){
        return -1;
    }

    *key = state->key_board_data.key_log_data.key_log;
    *n = state->key_board_data.key_log_data.key_count;
    return 0;
}
