// 編集画面(edit_screen_mode)の描画。入力処理は editor_edit_screen.c が持つ。

#include "editor.h"
#include "editor_draw.h"

// 行番号と、有効な区切り線・ステータスバーを描く。start_pos/end_posは区切り線の端点。
void draw_edit_screen_base(struct editor_state *state,WINDOW *win,struct pos start_pos,struct pos end_pos){
    draw_line_numbers(state);
    if(SETTINGS_DATA[SETTINGS_ID_DRAW_SPLIT_LINE].ValueData.Value.bool_value){
        draw_line(start_pos,end_pos, all_draw_mode);
    }
    if(SETTINGS_DATA[SETTINGS_ID_SHOW_STATUS_BAR].ValueData.Value.bool_value){
        // draw_status_bar_path()は行を丸ごと塗り直すため、行ステータスより先に描く。
        draw_status_bar_line(state,*state->status_bar);
        draw_status_bar_path(state);
        draw_line_status(state,win);
    }
}

// 読み込んだファイル内容のうち、画面に見える範囲を描く。
void draw_file_data(struct editor_state *state){
    for(int i = 0; i < state->write_area.h; i++){
        int line = state->scr.scr_start_num + i;
        draw_editor_buffer_line(state, line, i);
    }
}
