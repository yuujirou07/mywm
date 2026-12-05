// エラー画面(error_screen_mode)の描画。入力処理は editor_error_screen.c が持つ。

#include <string.h>

#include "editor.h"
#include "editor_draw.h"
#include "editor_color.h"
#include "editor_log.h"

// エラー画面へ切り替え、中央にerror_commentを表示する。
void editor_error_screen(struct editor_state *state,char *error_comment){
    my_cur_set(state,false);
    clear();
    editor_set_screen_state(state, error_screen_mode);

    const int screen_center_x     = state->file_browse.area.pos.x + (state->file_browse.area.w/2);
    const int error_comment_size  = strlen(error_comment);
    const int error_size          = sizeof("error");
    const int press_enter_comment = sizeof("press enter to back");
    const int comment_start_pos_x = screen_center_x - (error_comment_size/2);
    const int error_start_pos_x   = screen_center_x - (error_size/2);
    const int press_enter_comment_start_pos_x = screen_center_x - (press_enter_comment/2);
    const int screen_center_y        =  state->file_browse.area.pos.y + (state->file_browse.area.h/2);

    attr_t error_attr = COLOR_PAIR(PAIR_ERROR_);
    attron(error_attr);
    mvaddstr(screen_center_y-10,error_start_pos_x,"error");
    attroff(error_attr);
    mvaddstr(screen_center_y-9,comment_start_pos_x,error_comment);
    mvaddstr(screen_center_y-8,press_enter_comment_start_pos_x,"press enter to back");
    error_log_write(error_comment);//ファイル出力
    refresh();
    flushinp();
}
