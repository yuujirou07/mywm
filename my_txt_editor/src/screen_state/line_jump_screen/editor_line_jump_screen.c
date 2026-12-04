#include <stdlib.h>
#include <string.h>
#include "editor_screen.h"
#include "editor_types.h"

// 行ジャンプ入力の数字入力・確定・キャンセルを処理する。返り値: 続けるなら0。
int handle_line_jump_mode_input(syntax *syntax,struct editor_state *state, wint_t ch){

    // 確定・取消・削除キーは組み込みの割り当て表が持つ。数字は表に無いので下で処理する。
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
    else if(ch == CTRL_('h')){
        reset_jump_mode(state);
        restore_edit_screen(state);
    }
    else if(ch == KEY_BACKSPACE && state->jump_mode_data.jump_line_num_counter > 0){
        state->jump_mode_data.jump_line_num_counter--;
        state->jump_mode_data.jump_line_num[state->jump_mode_data.jump_line_num_counter] = NUL_;
        state->render_flags |= RENDER_LINE_JUMP;
    }
    else if(
        ch == KEY_ENTER || 
        ch == '\n' || 
        ch == '\r' || 
        ch == ' '){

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
        if(state->settings_data.built_in_syntax){
            set_syntax_data(syntax,state);
        }
    }
    return 0;
}

// 行ジャンプ番号と入力文字数を初期状態へ戻す。
void reset_jump_mode(struct editor_state *state){
    memset(state->jump_mode_data.jump_line_num, 0, sizeof(state->jump_mode_data.jump_line_num));
    state->jump_mode_data.jump_line_num_counter = 0;
}

// 行ジャンプの入力欄と入力済み行番号を描く。
void draw_line_jump(struct editor_state *state){
    struct pos prompt_pos = {state->write_area.x_start - 1,
                             state->write_area.y_start};

    if(state->settings_data.show_status_bar){
        prompt_pos.y = (state->settings_data.bar_side_state == top)
            ? state->status_bar->pos.y - 1 : state->status_bar->pos.y;
        prompt_pos.x = state->status_bar->pos.x;
    }
    mvhline(
        prompt_pos.y,
        prompt_pos.x + 1,
        ' ',
        strlen("JMP_LINE ") + JUMP_LINE_NUM_DIGITS_);
    
    mvaddstr(prompt_pos.y, prompt_pos.x + 1, "JMP_LINE ");
    mvaddnstr(prompt_pos.y, prompt_pos.x + 1 + (int)strlen("JMP_LINE "),
                state->jump_mode_data.jump_line_num,
                state->jump_mode_data.jump_line_num_counter);
    cur_pos_push((struct pos){prompt_pos.x + 1 + (int)strlen("JMP_LINE ") +
                 state->jump_mode_data.jump_line_num_counter,prompt_pos.y},state);



}
