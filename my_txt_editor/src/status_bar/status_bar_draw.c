#include <string.h>

#include "editor.h"
#include "editor_draw.h"
#include "status_bar/status_bar.h"

// ステータスバーの横線と区切りの接続部を描く。
void draw_status_bar_line(struct editor_state *state,struct box status_bar){
    struct pos end_pos = (struct pos){status_bar.pos.x + status_bar.w - 1,status_bar.pos.y};
    clear_status_bar_outline(state);
    draw_line(status_bar.pos,end_pos, all_draw_mode);
    mvaddch(status_bar.pos.y,state->write_area.x_start-1,ACS_TTEE);
}

// ステータスバー中央に開いているファイル名を描く。
void draw_status_bar_path(struct editor_state *state){
    if(!SETTINGS_DATA[SETTINGS_ID_SHOW_STATUS_BAR].ValueData.Value.bool_value){
        return;
    }

    const int status_y = status_bar_prompt_y(state);

    const int max_len = state->status_bar->w - 2;

    char *draw_path = NULL; 
    if(state->file_data.now_open_path_name[0] == NUL_){ 
        draw_path = "Unknown file";
    }
    else{
        
        draw_path = strrchr(state->file_data.now_open_path_name, '/');
        if(draw_path == NULL){
            draw_path = state->file_data.now_open_path_name;
        }
        draw_path ++;// ファイル名に'/'が入ってしまうためインクリメントする
        const int path_len = strlen(draw_path);
        int draw_len = path_len;
        if(max_len <= 0){
            return;
        }
        if(draw_len > max_len){
            draw_path += draw_len - max_len;
            draw_len = max_len;
        }
    }
    size_t draw_len = strlen(draw_path);
    int draw_x = state->status_bar->pos.x + (max_len - draw_len) / 2;
    if(settings_status_bar_side() == top){
        mvhline(status_y, state->status_bar->pos.x, ' ', state->status_bar->w);
    }
    else{
        draw_status_bar_line(state, *state->status_bar);
    }
    mvaddnstr(status_y, draw_x, draw_path, draw_len);
}

// ステータスバー右端に現在行と総行数を描く。winは現在未使用。非表示なら何もしない。
void draw_line_status(struct editor_state *state,WINDOW *win){
    if(!SETTINGS_DATA[SETTINGS_ID_SHOW_STATUS_BAR].ValueData.Value.bool_value){
        return;
    }

    (void)win;
    char line_status_str[32];
    snprintf(line_status_str, sizeof(line_status_str), "%d/%ld",
             state->cursor.file_pos.y+1, state->file_data.description_line_end);
    int total_line_len = strlen(line_status_str);
    struct pos write_start_pos;
    write_start_pos.y = status_bar_prompt_y(state);
    if(total_line_len > state->status_bar->w){
        total_line_len = state->status_bar->w;
    }
    write_start_pos.x = state->status_bar->pos.x + state->status_bar->w - total_line_len;

    int clear_len = (state->status_bar->w < (int)sizeof(line_status_str))
        ? state->status_bar->w : (int)sizeof(line_status_str);
    mvhline(write_start_pos.y,
            state->status_bar->pos.x + state->status_bar->w - clear_len,
            ' ', clear_len);
    mvaddnstr(write_start_pos.y, write_start_pos.x, line_status_str, total_line_len);
}

// ステータスバーの上辺と左右端を空白で消す(下辺は消さない)。返り値: 常に0。
int clear_status_bar_outline(struct editor_state *state){
    struct box tmp_status_bar_box = *state->status_bar;
    char outline_str[tmp_status_bar_box.w + 1];
    memset(outline_str,' ',tmp_status_bar_box.w);
    outline_str[tmp_status_bar_box.w] = NUL_;
    for(int i = 0;i < tmp_status_bar_box.h;i++){
        if(i == 0 || i == tmp_status_bar_box.h){
            mvaddnstr(tmp_status_bar_box.pos.y + i,
                tmp_status_bar_box.pos.x,
                outline_str,
                tmp_status_bar_box.w);
        }
        else{
            char wall_outline[2] = {' ',NUL_};
            mvaddnstr(tmp_status_bar_box.pos.y + i,
                tmp_status_bar_box.pos.x,
                wall_outline,sizeof(wall_outline));
             mvaddnstr(tmp_status_bar_box.pos.y + i,
                tmp_status_bar_box.pos.x + tmp_status_bar_box.w,
                wall_outline,sizeof(wall_outline));
        }
    }
    return 0;
}
