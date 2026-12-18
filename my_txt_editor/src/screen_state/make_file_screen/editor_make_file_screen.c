#include <string.h>
#include "editor_screen.h"
#include "editor_types.h"

// 未保存ファイルの作成確認と新規ファイル名入力を処理する。返り値: 続けるなら0。
int handle_ask_make_file_mode_input(struct editor_state *state, int input_result, wint_t ch){
    //入力画面時処理
    if(state->make_file_mode_status.is_input_scene){
        // Backspaceと確定キーは組み込みの割り当て表が持つ。表に無い文字だけここで追加する。
        int key_result = key_input_event_handle(state->input_ctx, ask_make_file_mode, ch);
        if(key_result >= 0){
            return 0;
        }

        int input_limit = state->write_file_name_area.w - 2;
        if(input_result == OK && iswprint((wint_t)ch) &&
           state->make_file_mode_status.new_file_name_counter < input_limit &&
           state->make_file_mode_status.new_file_name_counter <
               (int)sizeof(state->make_file_mode_status.new_file_name) - 1){

            int index = state->make_file_mode_status.new_file_name_counter++;
            state->make_file_mode_status.new_file_name[index] = (char)ch;
            state->make_file_mode_status.new_file_name[index + 1] = NUL_;
            state->render_flags |= RENDER_MAKE_FILE;
        }
    }
    else{
        if(ch == 'y'){
            state->make_file_mode_status.is_input_scene = true;
            state->cursor.is_cur_show = true;
            state->render_flags |= RENDER_MAKE_FILE;
            return 0;

        }
        else if(ch == 'n'){
            clear();
            state->make_file_mode_status.is_input_scene = false;
            state->render_flags |= RENDER_EDIT_SCREEN_BASE;
            state->render_flags |= RENDER_FILETREE;
            state->render_flags |= RENDER_FILE_DATA;
            editor_set_screen_state(state, edit_screen_mode);
            editor_push_cursor_screen_pos(state);
            my_cur_set(state,true);
        }

    }
    return 0;
}

// 確認枠と入力画面の描画は make_file_screen_draw.c が持つ。

//編集画面でファイルを保存するときのモーション
int file_save_motion(struct editor_input_context *ctx){

    struct editor_state *state = ctx->state;
    WINDOW *win = ctx->win;
      // 編集位置はstate->cursorが持ち続けるため、画面を離れる前の退避は不要。
    save_file(state);
    flushinp();
    if(editor_get_screen_state(state) == ask_make_file_mode){
        show_make_file_prompt(
            win,
            state,
            &state->ask_make_file_box,
            ctx->ask_make_file_mode.screen_center_y,
            ctx->ask_make_file_mode.screen_center_pos
        );
    }
    return 0;
}

