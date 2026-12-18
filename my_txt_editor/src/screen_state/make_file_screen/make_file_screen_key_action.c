// 新規ファイル作成(ask_make_file_mode)でキーが押されたときの処理を置く。
// キーと操作IDの対応は builtin_key_binding.h の表が持つ。

#include "editor_types.h"
#include "editor_screen.h"
#include "keyboard/builtin_key_binding.h"


#include <string.h>

// MKFILE_ACT_CHAR: ファイル名へ1文字chを追加する。入力欄の幅かバッファが満杯なら何もしない。
void mkfile_key_action_char(struct editor_state *state, wint_t ch){
    int input_limit = state->write_file_name_area.w - 2;
    if(state->make_file_mode_status.new_file_name_counter >= input_limit ||
       state->make_file_mode_status.new_file_name_counter >=
           (int)sizeof(state->make_file_mode_status.new_file_name) - 1){
        return;
    }

    int index = state->make_file_mode_status.new_file_name_counter++;
    state->make_file_mode_status.new_file_name[index] = (char)ch;
    state->make_file_mode_status.new_file_name[index + 1] = NUL_;
    state->render_flags |= RENDER_MAKE_FILE;
}

// MKFILE_ACT_BACKSPACE: ファイル名の末尾1文字を消す。カーソル非表示中か未入力なら何もしない。
void mkfile_key_action_backspace(struct editor_state *state){
    if(!state->cursor.is_cur_show ||
       state->make_file_mode_status.new_file_name_counter <= 0){
        return;
    }
    state->make_file_mode_status.new_file_name_counter--;
    state->make_file_mode_status.new_file_name[
        state->make_file_mode_status.new_file_name_counter] = NUL_;
    state->render_flags |= RENDER_MAKE_FILE;
}

// MKFILE_ACT_CONFIRM: 入力したパスでファイルを保存して編集画面へ戻る。未入力なら何もしない。
void mkfile_key_action_confirm(struct editor_state *state){
    //もし何も入力されていなかったら
    if(state->make_file_mode_status.new_file_name_counter <= 0){
        return;
    }
    state->make_file_mode_status.
        new_file_name[state->make_file_mode_status.new_file_name_counter] = NUL_;

    editor_set_screen_state(state, edit_screen_mode);
    memcpy(state->file_data.now_open_path_name,
        state->make_file_mode_status.new_file_name,
        sizeof(state->file_data.now_open_path_name));

    save_file(state);

    if(editor_get_screen_state(state) == error_screen_mode)return;

    state->make_file_mode_status.new_file_name_counter = 0;
    state->make_file_mode_status.is_input_scene = false;
    memset(state->make_file_mode_status.new_file_name,
        0,
        sizeof(state->make_file_mode_status.new_file_name));

    clear();
    editor_set_screen_state(state,edit_screen_mode);
    state->render_flags |= RENDER_EDIT_SCREEN_BASE;
    state->render_flags |= RENDER_FILETREE;
    state->render_flags |= RENDER_FILE_DATA;
    editor_push_cursor_screen_pos(state);
}

// 作成確認で'y'が押されたとき、ファイル名入力画面へ移る。
void mkfile_key_action_answer_yes(struct editor_state *state){
    state->make_file_mode_status.is_input_scene = true;
    state->cursor.is_cur_show = true;
    state->render_flags |= RENDER_MAKE_FILE;
}

// 作成確認で'n'が押されたとき、作成せずに編集画面へ戻る。
void mkfile_key_action_answer_no(struct editor_state *state){
    clear();
    state->make_file_mode_status.is_input_scene = false;
    state->render_flags |= RENDER_EDIT_SCREEN_BASE;
    state->render_flags |= RENDER_FILETREE;
    state->render_flags |= RENDER_FILE_DATA;
    editor_set_screen_state(state, edit_screen_mode);
    editor_push_cursor_screen_pos(state);
    my_cur_set(state,true);
}

// action_idに対応した処理を実行する。
// 返り値: 実行したら0、終了要求(CMN_ACT_QUIT)なら1、未対応のIDなら-1。
int mkfile_key_action_dispatch(struct editor_input_context *ctx,key_action_id action,wint_t ch){
    struct editor_state *state = ctx->state;

    switch(action){
        case MKFILE_ACT_CHAR:      mkfile_key_action_char(state,ch); return 0;
        case MKFILE_ACT_BACKSPACE: mkfile_key_action_backspace(state); return 0;
        case MKFILE_ACT_CONFIRM:   mkfile_key_action_confirm(state); return 0;
        case CMN_ACT_QUIT:         return 1;
        default:                   return -1;
    }
}
