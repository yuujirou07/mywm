// コマンドモード(editor_command_mode)でキーが押されたときの処理を置く。
// キーと操作IDの対応は builtin_key_binding.h の表が持つ。

#include "editor_types.h"
#include "editor_screen.h"
#include "keyboard/builtin_key_binding.h"


// CMD_ACT_INPUT_CHAR: コマンド文字列の末尾へ英数字chを1文字追加する。満杯なら何もしない。
void cmd_key_action_input_char(struct editor_state *state, wint_t ch){
    command_str_data *tmp_cmd_str_data = &state->command_mode_data.command_str_data;

    size_t command_str_cap =
        sizeof(tmp_cmd_str_data->command_str) / sizeof(tmp_cmd_str_data->command_str[0]);
    if(tmp_cmd_str_data->command_str_len < command_str_cap - 1){
        tmp_cmd_str_data->command_str[tmp_cmd_str_data->command_str_len] = ch;
        tmp_cmd_str_data->command_str_len++;
        tmp_cmd_str_data->command_str[tmp_cmd_str_data->command_str_len] = WNUL_;
        state->render_flags |= RENDER_COMMAND_MODE;
    }
}

// CMD_ACT_BACKSPACE: コマンド文字列の末尾1文字を消す。空なら何もしない。
void cmd_key_action_backspace(struct editor_state *state){
    command_str_data *tmp_cmd_str_data = &state->command_mode_data.command_str_data;

    if(tmp_cmd_str_data->command_str_len < 1){
        return;
    }
    backspace_command_str(state);
}

// action_idに対応した処理を実行する。
// 返り値: 実行したら0、終了要求(CMN_ACT_QUIT)なら1、未対応のIDなら-1。
int cmd_key_action_dispatch(struct editor_input_context *ctx,key_action_id action,wint_t ch){
    struct editor_state *state = ctx->state;

    switch(action){
        case CMD_ACT_INPUT_CHAR: cmd_key_action_input_char(state,ch); return 0;
        case CMD_ACT_BACKSPACE:  cmd_key_action_backspace(state); return 0;
        // CMD_ACT_EXECUTE: 実行処理の関数がまだ無いため未対応のまま。
        case CMN_ACT_QUIT:       return 1;
        default:                 return -1;
    }
}
