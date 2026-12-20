// ファイルブラウザ(file_browse_screen_mode)の描画。入力処理は editor_file_browse_screen.c が持つ。

#include <limits.h>
#include <string.h>

#include "editor.h"
#include "editor_draw.h"
#include "editor_screen.h"
#include "editor_color.h"
#include "editor_file.h"
#include "path_util.h"

// ブラウザ上部に現在ディレクトリのパスを表示する。
void fb_draw_now_path_name(struct box file_browse_box,char *path_name){
    int x = file_browse_box.pos.x;
    int y = file_browse_box.pos.y;
    int w = file_browse_box.w;
    if(w <= 1 || y < 2){
        return;
    }

    mvaddch(y - 2, x, ACS_ULCORNER);
    for (int i = 1; i < w - 1; i++)
        mvaddch(y - 2, x + i, ACS_HLINE);
    mvaddch(y - 2, x + w - 1, ACS_URCORNER);

    mvaddch(y - 1, x, ACS_VLINE);
    int inner_w = w - 2;
    int len = (int)strlen(path_name);
    if (len > inner_w && inner_w > 3) {
        // 長いパスは先頭を"..."にしてファイル名側を残す。なるべく'/'の位置で切り詰める。
        addstr("...");
        int diff = len - inner_w+strlen("...");
        char *path_start_ptr = strchr(&path_name[diff],'/');
        if(path_start_ptr == NULL){
            path_start_ptr = &path_name[diff];
        }
        mvaddnstr(y - 1, x +4,path_start_ptr, inner_w - 3);

    } else if(len > inner_w) {
        mvaddnstr(y - 1, x + 1, path_name, inner_w);
    } else {
        mvprintw(y - 1, x + 1, "%-*s", inner_w, path_name);
    }
    mvaddch(y - 1, x + w - 1, ACS_VLINE);
    mvaddch(y, x, ACS_LTEE);
    mvaddch(y, x + w - 1, ACS_RTEE);
}

// fb_load_dir_table()が作った一覧をブラウザの内側へ描く。
void fb_draw_box_inside_dir(struct editor_state *state,struct dir_entry *table){
    
    if(table == NULL || state->file_browse.area.w <= 0 || state->file_browse.area.h <= 0){return;}
    char clear[state->file_browse.area.w + 1];
    memset(clear,' ',state->file_browse.area.w * sizeof(char));
    clear[state->file_browse.area.w] = NUL_;

    // 名前は丸ごと保持しているので、はみ出す分はここで詰める(使える幅は内側幅-1)。
    int max_len = state->file_browse.area.w - 3;

    // パス入力中の一覧は入力パスの親から作るので、同じディレクトリを前に付ける。
    const char *base_path = state->file_browse.path_name;
    char input_dir[PATH_MAX];
    if(fb_get_path_input_mode(&state->file_browse) == 0){
        struct dir_table now_path = {0};
        fb_now_open_path_name(&now_path,get);
        char *last_slash = (now_path.path_name != NULL) ? strrchr(now_path.path_name,'/') : NULL;
        if(last_slash != NULL){
            size_t dir_len = (last_slash == now_path.path_name) ? 1 : (size_t)(last_slash - now_path.path_name);
            memcpy(input_dir,now_path.path_name,dir_len);
            input_dir[dir_len] = NUL_;
            base_path = input_dir;
        }
    }

    // now_logical_line以降の全件テーブルを、i番目の画面行へ対応付ける。
    for(int i = 0;i < state->file_browse.area.h;i++){
        mvaddstr(state->file_browse.area.pos.y + i, state->file_browse.area.pos.x,clear);
        if(max_len <= 0) continue;

        struct dir_entry *entry = &table[state->file_browse.select_line.now_logical_line + i];
        if(entry->name[0] == NUL_) continue;

        int draw_y = state->file_browse.area.pos.y + i;
        int draw_x = state->file_browse.area.pos.x + 3;
        int len = (int)strlen(entry->name);

        char entry_path[sizeof(state->file_browse.path_name) + sizeof(entry->name) + 1];
        snprintf(
            entry_path,
            sizeof(entry_path),
            "%s%s%s",base_path,
            strcmp(base_path,"/") == 0 ? "" : "/",
            entry->name
        );

        const char *icon_code =
            get_file_ext_code(entry_path,&state->settings_data.icon_data);
      
        mvaddstr(draw_y,draw_x - 2,icon_code);
        if(len <= max_len){
            mvaddstr(draw_y, draw_x, entry->name);
        }
        else if(max_len > 3){
            // 末尾を"..."にして省略したことが分かるようにする。
            mvaddnstr(draw_y, draw_x, entry->name, max_len - 3);
            mvaddstr(draw_y, draw_x + max_len - 3, "...");
        }
        else{
            mvaddnstr(draw_y, draw_x, entry->name, max_len);
        }
    }
}

// 選択行へ色ペアnumを適用し、前の選択行を通常色へ戻す。dir_numは表示項目数。
// 強調無効・範囲外などなら描かない。描画後は端末カーソルを復元する。
void fb_draw_select_scene_color(struct editor_state *state,int dir_num,int num){
    int cur_x;
    int cur_y;
    getyx(stdscr,cur_y,cur_x);
    if(SETTINGS_DATA[SETTINGS_ID_FILE_SELECT_SCENE_LIGHTING].ValueData.Value.bool_value == false)
        return;

    if(state->file_browse.area.w <= 0 || dir_num <= 0 ||
       state->file_browse.select_line.now_line < 0 || state->file_browse.select_line.now_line >= dir_num){
        return;
    }
    int lighting_line = state->file_browse.area.pos.y + state->file_browse.select_line.now_line;
    mvchgat(lighting_line,state->file_browse.area.pos.x,state->file_browse.area.w,A_NORMAL,num,NULL);

    if(state->file_browse.select_line.previous_line != state->file_browse.select_line.now_line){
        int previous_line = state->file_browse.area.pos.y + state->file_browse.select_line.previous_line;
        // 選択が移った前の行を通常の本文色へ戻す。
        mvchgat(previous_line,state->file_browse.area.pos.x,state->file_browse.area.w,A_NORMAL,PAIR_TEXT_,NULL);
    }
    move(cur_y,cur_x);
}

// ファイルブラウザ全体の再描画を要求する。
void fb_show(struct editor_state *state){
    state->render_flags |= RENDER_FILE_BROWSE;
}

// パス入力枠を描く。winがNULLなら何もしない。
static void fb_draw_search_box(struct box search_box,WINDOW *win){
    if(win == NULL)return;
    draw_box(search_box);
    mvaddch(search_box.pos.y,search_box.pos.x,ACS_LTEE);
    mvaddch(search_box.pos.y,search_box.pos.x + search_box.w -1,ACS_RTEE);
}

// ブラウザの枠・パス・一覧・選択行と、パス入力中はサーチボックスを描く。
void fb_draw(struct editor_input_context *ctx){
    struct editor_state *state = ctx->state;
    //ブラウザ画面を後ろのコードが見えないように消す
    set_clear_box(&state->clear_box_data,state->file_browse.box);
    clear_box(&state->clear_box_data);
    draw_box(state->file_browse.box);
    fb_draw_now_path_name(state->file_browse.box,
                       state->file_browse.path_name);
    fb_draw_box_inside_dir(state, state->file_browse.dir_name_table);
    fb_draw_select_scene_color(state,state->file_browse.dir_name_table_num,PAIR_SELECT_);

    //サーチボックスの描画とサーチボックス内のパス描画
    if(fb_get_path_input_mode(&state->file_browse) == 0){
        my_cur_set(state,true);

        struct box search_box = state->file_browse.search_box;
        fb_draw_search_box(search_box,ctx->win);

        int cur_line = search_box.pos.y + 1;
        int col = search_box.pos.x + 1;

        const wchar_t *path = fb_now_open_path_name(NULL,get);
        //マウスカーソル分を確保するため両サイド合わせて-3する
        int show_path_size = search_box.w - 3;
        // 長いパスは入力中の末尾が見えるよう後ろから残す。全角は幅2なのでwcwidthで数える。
        size_t path_start = wcslen(path);
        int path_width = 0;
        while(path_start > 0){
            int char_width = wcwidth(path[path_start - 1]);
            if(char_width < 0 || path_width + char_width > show_path_size)break;
            path_width += char_width;
            path_start--;
        }

        mvhline(cur_line,col,' ',show_path_size);
        mvaddwstr(cur_line,col,&path[path_start]);
        int x;
        int y;
        getyx(ctx->win,y,x);
        cur_pos_push((struct pos){x,y},state);
    }
}
