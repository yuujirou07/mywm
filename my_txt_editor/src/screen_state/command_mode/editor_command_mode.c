








#include "editor_color.h"
#include<stdlib.h>
#include "editor_types.h"
#include "keyboard/builtin_key_binding.h"


// コマンド文字列を空にし、コマンドリストを初期容量(32件)で確保する。成功なら0。
int init_command_mode(struct editor_state *state){
    state->command_mode_data.command_str_data.command_str[0] = WNUL_;
    state->command_mode_data.command_str_data.command_str_len = 0;

    state->command_mode_data.command_list_data.command_allocate_num = 32;
    state->command_mode_data.command_list_data.command_num = 0;

    state->command_mode_data.command_list_data.command_list 
        = malloc(
            sizeof(command_data) * 
                state->command_mode_data.
                    command_list_data.
                        command_allocate_num);
    
    
    return 0;
}

// init_command_mode()で確保したメモリを解放する。返り値: 成功0、NULLなら-1。
int destory_command_mode(struct editor_state *state){
    if(state == NULL){
        return -1;
    }

    editor_command_mode_data *cmd_data = &state->command_mode_data;
    free(cmd_data->command_list_data.command_list);



    return 0;
}

// コマンドモードの1文字入力を処理する。'q'で終了し、それ以外は入力文字列へ反映する。
// 返り値: 続けるなら0、終了するなら1。
int handle_command_mode(struct editor_state *state,wchar_t chr,int input_result){
    if(state == NULL){
        return 0;
    }

    if(input_result == ERR){
        return 0;
    }

    // qとBackspaceは組み込みの割り当て表が持つ。
    int key_result = key_input_event_handle(state->input_ctx, editor_command_mode, (wchar_t)chr);
    if(key_result >= 0){
        return key_result;
    }

    command_str_data *tmp_cmd_str_data = &state->command_mode_data.command_str_data;
    if(input_result == OK && iswalnum(chr)){
        size_t command_str_cap =
            sizeof(tmp_cmd_str_data->command_str) / sizeof(tmp_cmd_str_data->command_str[0]);
        if(tmp_cmd_str_data->command_str_len < command_str_cap - 1){
            tmp_cmd_str_data->command_str[tmp_cmd_str_data->command_str_len] = chr;
            tmp_cmd_str_data->command_str_len++;
            tmp_cmd_str_data->command_str[tmp_cmd_str_data->command_str_len] = WNUL_;
            state->render_flags |= RENDER_COMMAND_MODE;
        }
    }
    else if(input_result == KEY_CODE_YES){
        if(chr == KEY_BACKSPACE){
            if(tmp_cmd_str_data->command_str_len < 1){
                return 0;
            }
            
            backspace_command_str(state);
        }
        else if(chr == KEY_ENTER){
            
        }
    }




  
    return 0;
}


// 入力中のコマンド文字列の末尾1文字をカーソル位置へ描く。返り値: 成功0、空なら-1。
int draw_command_str(struct editor_state *state){
    if(state->command_mode_data.command_str_data.command_str_len < 1){
        return -1;
    }
    
    cchar_t tmp_cchar;
    wchar_t tmp_chr[2] = {0};

    tmp_chr[0] = state->command_mode_data.command_str_data
        .command_str[state->command_mode_data.command_str_data.command_str_len - 1];
    tmp_chr[1] = WNUL_;
    
    
    short color_id = PAIR_TEXT_;

    setcchar(&tmp_cchar,tmp_chr,A_NORMAL,color_id,NULL);
    struct pos ms_pos = state->cursor.screen_pos;
    mvadd_wch(ms_pos.y,ms_pos.x,&tmp_cchar);
    //ワイド文字なので文字のセルを取得しその分カーソルを移動する
    state->cursor.screen_pos.x += wcswidth(tmp_chr,1);
    cur_pos_push(state->cursor.screen_pos,state);
    return 0;
}



// 末尾1文字を削除し、表示とカーソル位置も1文字分戻す。返り値: 常に0。
int backspace_command_str(struct editor_state *state){

    command_str_data *command_str_data = 
        &state->command_mode_data.command_str_data;

    //配列外参照ガード
    if(command_str_data->command_str_len < 1){
        return 0;
    }


    struct pos ms_pos = state->cursor.screen_pos;

    size_t chr_len = wcswidth(
        &command_str_data->
            command_str[command_str_data->command_str_len - 1],
        1
        );

    mvhline(ms_pos.y,ms_pos.x - chr_len,L' ',chr_len);
    command_str_data->command_str_len--;
    command_str_data->command_str[command_str_data->command_str_len] = WNUL_;
    state->cursor.screen_pos.x -= chr_len;
    cur_pos_push(state->cursor.screen_pos,state);
    return 0;
}

// コマンド文字列と表示を全消去し、カーソルを開始位置へ戻す。返り値: 常に0。
int clear_command_str(struct editor_state *state){
    command_str_data *command_str_data = &state->command_mode_data.command_str_data;

    size_t command_str_len = 
        wcswidth(
            command_str_data->command_str,
            command_str_data->command_str_len
        );

    //カーソル座標を初期座標に戻す
    struct pos ms_pos = state->cursor.screen_pos;
    ms_pos.x -= command_str_len;
    mvhline(ms_pos.y,ms_pos.x,L' ',command_str_len);
    command_str_data->command_str[0] = WNUL_;
    command_str_data->command_str_len = 0;
    
    cur_pos_push(ms_pos,state);
    return 0;
}



// カーソルをステータスバー直上の入力位置へ移し、入力用カーソルにする。
// 返り値: 成功0、ステータスバー非表示なら-1。
int cursor_set_command_mode_position(struct editor_state *state){
    if(state->settings_data.show_status_bar == false){
        return -1;
    }
    struct pos status_bar_pos = state->status_bar->pos;
    struct pos cmd_mode_cur_pos = {status_bar_pos.x+1,status_bar_pos.y-1};

    SetCursorMode(state,CURSOR_INPUT_MODE);
    cur_pos_push(cmd_mode_cur_pos,state);

    return 0;
}
