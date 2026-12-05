// コマンドモード(editor_command_mode)の描画。入力処理は editor_command_mode.c が持つ。

#include "editor.h"
#include "editor_color.h"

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
