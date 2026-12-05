#include <stdlib.h>
#include <string.h>
#include "editor_screen.h"
#include "editor_types.h"

// 行ジャンプ入力の数字入力を処理する。確定・取消・削除は組み込みの割り当て表が持つ。
// 返り値: 続けるなら0。
int handle_line_jump_mode_input(syntax *syntax,struct editor_state *state, wint_t ch){

    (void)syntax;

    int key_result = key_input_event_handle(state->input_ctx, line_jump_mode, ch);
    if(key_result >= 0){
        return 0;
    }

    if(ch >= '0' && ch <= '9' &&
       state->jump_mode_data.jump_line_num_counter < (int)sizeof(state->jump_mode_data.jump_line_num) - 1){
        state->jump_mode_data.jump_line_num[state->jump_mode_data.jump_line_num_counter++] = (char)ch;
        state->jump_mode_data.jump_line_num[state->jump_mode_data.jump_line_num_counter] = NUL_;
        state->render_flags |= RENDER_LINE_JUMP;
    }

    return 0;
}

// 行ジャンプ番号と入力文字数を初期状態へ戻す。
void reset_jump_mode(struct editor_state *state){
    memset(state->jump_mode_data.jump_line_num, 0, sizeof(state->jump_mode_data.jump_line_num));
    state->jump_mode_data.jump_line_num_counter = 0;
}

