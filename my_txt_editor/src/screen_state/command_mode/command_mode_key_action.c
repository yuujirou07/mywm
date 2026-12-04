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
