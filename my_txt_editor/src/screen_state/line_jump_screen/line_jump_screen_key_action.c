// 行ジャンプ(line_jump_mode)でキーが押されたときの処理を置く。
// キーと操作IDの対応は builtin_key_binding.h の表が持つ。

#include "editor_types.h"
#include "editor_screen.h"
#include "keyboard/builtin_key_binding.h"


#include <stdlib.h>

// JUMP_ACT_DIGIT: 行番号の数字chを1桁追加する。桁数の上限に達していたら何もしない。
void jump_key_action_digit(struct editor_state *state, wint_t ch){
    if(state->jump_mode_data.jump_line_num_counter >= (int)sizeof(state->jump_mode_data.jump_line_num) - 1){
        return;
    }
    state->jump_mode_data.jump_line_num[state->jump_mode_data.jump_line_num_counter++] = (char)ch;
    state->jump_mode_data.jump_line_num[state->jump_mode_data.jump_line_num_counter] = NUL_;
    state->render_flags |= RENDER_LINE_JUMP;
}

// JUMP_ACT_CANCEL: 行ジャンプを取り消して編集画面へ戻る。
void jump_key_action_cancel(struct editor_state *state){
    reset_jump_mode(state);
    restore_edit_screen(state);
}

// JUMP_ACT_BACKSPACE: 入力済みの数字を1桁消す。未入力なら何もしない。
void jump_key_action_backspace(struct editor_state *state){
    if(state->jump_mode_data.jump_line_num_counter <= 0){
        return;
    }
    state->jump_mode_data.jump_line_num_counter--;
    state->jump_mode_data.jump_line_num[state->jump_mode_data.jump_line_num_counter] = NUL_;
    state->render_flags |= RENDER_LINE_JUMP;
}

// JUMP_ACT_CONFIRM: 入力した行番号へ移動して編集画面へ戻る。
void jump_key_action_confirm(syntax *syntax, struct editor_state *state){
    char *end;
    // nはユーザー入力の1始まり行番号。内部の論理行は0始まりなので確定時に1引く。
    long n = strtol(state->jump_mode_data.jump_line_num, &end, 10);

    if(n < 1){
        n = 1;
    }
    else if( n > DEFAULT_LOAD_LINE_SIZE_ ){
        n = DEFAULT_LOAD_LINE_SIZE_;
    }

    move_view_to_line(state, n - 1, 0);
    my_cur_set(state,true);
    reset_jump_mode(state);
    editor_set_screen_state(state, edit_screen_mode);
    if(SETTINGS_DATA[SETTINGS_ID_BUILT_IN_SYNTAX].ValueData.Value.bool_value){
        set_syntax_data(syntax,state);
    }
}

// action_idに対応した処理を実行する。
// 返り値: 実行したら0、終了要求(CMN_ACT_QUIT)なら1、未対応のIDなら-1。
int jump_key_action_dispatch(struct editor_input_context *ctx,key_action_id action,wint_t ch){
    struct editor_state *state = ctx->state;
    
    switch(action){
        case JUMP_ACT_DIGIT:     jump_key_action_digit(state,ch); return 0;
        case JUMP_ACT_BACKSPACE: jump_key_action_backspace(state); return 0;
        case JUMP_ACT_CANCEL:    jump_key_action_cancel(state); return 0;
        case JUMP_ACT_CONFIRM:   jump_key_action_confirm(&ctx->syntax_data,state); return 0;
        case CMN_ACT_QUIT:       return 1;
        default:                 return -1;
    }
}
