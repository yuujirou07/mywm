// 行ジャンプ(line_jump_mode)の描画。入力処理は editor_line_jump_screen.c が持つ。

#include <string.h>

#include "editor.h"
#include "editor_draw.h"

// 行ジャンプの入力欄と入力済み行番号を描く。
void draw_line_jump(struct editor_state *state){
    struct pos prompt_pos = {state->write_area.x_start - 1,
                             state->write_area.y_start};

    if(SETTINGS_DATA[SETTINGS_ID_SHOW_STATUS_BAR].ValueData.Value.bool_value){
        prompt_pos.y = status_bar_prompt_y(state);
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
