#include "keyboard/kbd_input_log.h"
#include "path_util.h"
#include <stdlib.h>
#include "editor_log.h"
#include "editor.h"

FILE *key_log_file = NULL;


// キー履歴へch・get_wchの結果・画面状態を追加する。返り値: 成功0、上限到達か確保失敗なら-1。
int KL_add(struct editor_state *state,wchar_t ch,int result,screen_state screen_state){
    if(state->key_board_data.key_log_data.key_count >= 
            (size_t)SETTINGS_DATA[SETTINGS_ID_KEY_LOG_BUFFER_SIZE].ValueData.Value.int_value){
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
        const size_t key_log_buffer_size =
            (size_t)SETTINGS_DATA[SETTINGS_ID_KEY_LOG_BUFFER_SIZE].ValueData.Value.int_value;
        size_t tmp_realloc_num = 
            (state->key_board_data.key_log_data.key_count * 2 >= 
                key_log_buffer_size)?
                key_log_buffer_size:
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


// 記録済みのキー履歴を返し、*nへ件数を書く(空ならNULL)。
// 配列はstateが所有し、KL_add()の再確保で無効になる。
const key_data *KL_GetLog(struct editor_state *state,size_t *n){
    *n = state->key_board_data.key_log_data.key_count;
    if(*n == 0){
        return NULL;
    }
    return state->key_board_data.key_log_data.key_log;
}



// キー履歴の出力先ファイルを追記モードで開く(開いていれば何もしない)。返り値: 成功0、失敗-1。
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

// キー入力ログの先頭と件数を返す(stateが所有)。返り値: 成功0、NULLなら-1。
int KL_get_key_data_log(struct editor_state *state,key_data **key,size_t *n){
    if(state == NULL || key == NULL || n == NULL){
        return -1;
    }

    *key = state->key_board_data.key_log_data.key_log;
    *n = state->key_board_data.key_log_data.key_count;
    return 0;
}
