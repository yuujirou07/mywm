// 設定画面(setting_screen_mode)でキーが押されたときの処理を置く。
// キーと操作IDの対応は builtin_key_binding.h の表が持つ。

#include "editor_types.h"
#include "editor_screen.h"
#include "keyboard/builtin_key_binding.h"


// SET_ACT_BACK: 直前の画面へ戻る。記録が無ければエラー画面を出す。
void set_key_action_back(struct editor_state *state){
    enum screen_state old_state = editor_get_screen_state_log(state,1);
    if(old_state == screen_state_log_error_mode)editor_error_screen(state,"editor screen error");
    else editor_set_screen_state(state,old_state);
}

// SET_ACT_UP: 選択項目を1つ上へ移す。
void set_key_action_up(struct editor_state *state){
    move_settings_select_line(&state->settings_screen_data,-1);
    state->render_flags |= RENDER_SETTINGS;
}

// SET_ACT_DOWN: 選択項目を1つ下へ移す。
void set_key_action_down(struct editor_state *state){
    move_settings_select_line(&state->settings_screen_data,1);
    state->render_flags |= RENDER_SETTINGS;
}

// SET_ACT_EDIT_VALUE: 選択項目の値入力を始める(入力欄を空にしてカーソルを出す)。
void set_key_action_edit_value(struct editor_state *state){
    settings_screen_data *screen_data = &state->settings_screen_data;

    screen_data->value_input_mode = true;
    screen_data->input_value_len = 0;
    screen_data->input_value[0] = WNUL_;
    my_cur_set(state,true);
    state->render_flags |= RENDER_SETTINGS;
}

// 項目キー(key_code)がchの項目を選択し、その値入力を始める。表に置けない動的な割り当て。
void set_key_action_select_item_by_key(struct editor_state *state, wint_t ch){
    settings_screen_data *screen_data = &state->settings_screen_data;

    for(int i = 0;i < screen_data->settings_item_data_num;i++){
        if(screen_data->item_data[i].key_code == ch){
            screen_data->value_input_mode = true;
            screen_data->input_value_len = 0;
            screen_data->input_value[0] = WNUL_;
            my_cur_set(state,true);
            state->render_flags |= RENDER_SETTINGS;
            int select_item_delta = i - screen_data->select_line;
            move_settings_select_line(screen_data,select_item_delta);
        }
    }
}

// SET_ACT_VALUE_CHAR: 値入力欄へ1文字chを追加する。満杯なら追加しない。
void set_key_action_value_char(struct editor_state *state, wint_t ch){
    settings_screen_data *screen_data = &state->settings_screen_data;

    if(screen_data->input_value_len < SETTINGS_INPUT_MAX_ - 1){
        screen_data->input_value[screen_data->input_value_len++] = ch;
        screen_data->input_value[screen_data->input_value_len] = WNUL_;
    }
    state->render_flags |= RENDER_SETTINGS;
}

// SET_ACT_VALUE_BACKSPACE: 値入力欄の末尾1文字を消す。
void set_key_action_value_backspace(struct editor_state *state){
    settings_screen_data *screen_data = &state->settings_screen_data;

    if(screen_data->input_value_len > 0){
        screen_data->input_value[--screen_data->input_value_len] = WNUL_;
    }
    state->render_flags |= RENDER_SETTINGS;
}

// SET_ACT_VALUE_CONFIRM: 値入力を終了する。確定値は設定本体へ反映しない。
void set_key_action_value_confirm(struct editor_state *state){
    state->settings_screen_data.value_input_mode = false;
    my_cur_set(state,false);
    state->render_flags |= RENDER_SETTINGS;
}
