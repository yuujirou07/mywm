#include "editor_mouse.h"
#include <time.h>
#include "editor.h"
#include "editor_log.h"







// getmouseのイベントを現在の画面へ振り分ける。dir_numはブラウザの表示項目数。
void handle_mouse(struct editor_input_context *ctx,int dir_num) {
    WINDOW *win = ctx->win;
    MEVENT *event = &ctx->mouse_event;
    struct editor_state *state = ctx->state;

    

    if (getmouse(event) != OK){
        return;
    }
    screen_state scr_state = editor_get_screen_state(state);

    switch(scr_state){
        case edit_screen_mode:{
            int old_scr_start_num = state->scr.scr_start_num;
            editor_screen_mouse_event(ctx);
            if(old_scr_start_num != state->scr.scr_start_num){
                state->render_flags |= RENDER_EDIT_SCREEN_BASE;
                state->render_flags |= RENDER_FILETREE;
                state->render_flags |= RENDER_FILE_DATA;
            }
            break;
        }
        case file_browse_screen_mode:{
            fb_mouse_event(win,event,state,dir_num);
            break;
        }
        case filetree_screen_mode:{
            ft_mouse_event(ctx);
            break;
        }

        default:
            break;
    }
}


// pがbの範囲内(右下の境界を含む)なら0、範囲外なら1を返す。
int box_contains_point(struct box b,struct pos p){
    // 右端・下端も含める(<=)。枠線を含む箱でクリック判定をするための仕様。
    return(
        b.pos.x <= p.x && 
        b.pos.x + b.w >= p.x && 
        b.pos.y <= p.y && 
        b.pos.y + b.h >= p.y
    ) ? 0 : 1;
}

// マウスの画面座標を編集領域左上基準の座標へ変換する。範囲外なら(-1,-1)。
// スクロール開始行は加算しない。
struct pos editor_mouse_to_buffer_pos(struct editor_state *state,
                                    struct pos mouse_pos){

    struct write_possible_area write_area = state->write_area;
    struct box write_area_box = 
        create_box(
            write_area.x_start,
            write_area.y_start,
            write_area.w,
            write_area.h
        );                        

    struct pos tmp_pos = (struct pos){-1,-1};  
    if(screen_pos_to_box_pos(write_area_box,mouse_pos,&tmp_pos) != 0){
        return tmp_pos;
    }
    return tmp_pos;  
}


// p1をb1左上からの相対座標にして*rp1へ書く(右下境界を含む)。
// 返り値: 成功0、範囲外1(*rp1は変更しない)。
int screen_pos_to_box_pos(struct box b1,struct pos p1,struct pos *rp1){
    if(box_contains_point(b1,p1) != 0){return 1;}
    *rp1 = (struct pos){p1.x - b1.pos.x,p1.y - b1.pos.y};
    return 0;
}

// 編集領域の相対位置に表示開始行を加えて論理位置を返す。範囲検査はしない。
struct pos editor_pos_to_buffer_pos(
                struct editor_state *state,
                struct pos editor_pos){
    return(struct pos){editor_pos.x,state->scr.scr_start_num + editor_pos.y};
}

// 画面に合わせてカーソル形状と色を設定する(編集画面は入力用、それ以外は既定)。
int SetCursorModeScreen(struct editor_state *state,screen_state screen_state){
    switch(screen_state){
        case edit_screen_mode:
            SetCursorMode(state,CURSOR_INPUT_MODE);
            SetCursorColor(state,CURSOR_COLOR_WHITE);
            break;
        default:
            SetCursorMode(state,CURSOR_DEFAULT_MODE);
            SetCursorColor(state,CURSOR_COLOR_DEFAULT);
            break;
    }
    return 0;
}


// カーソル形状を端末へ出力してstateへ保存する。
// terminfoのSsがあればtparmを使い、無ければ直接エスケープを書く。
int SetCursorMode(struct editor_state *state,CURSOR_MODE CurMode){
    state->cursor.CurMode = CurMode;

    const char *ss = tigetstr(MOUSE_SET_CURSOR_STYLE_FLAG);
    if(ss != NULL && ss != (char *)-1){
        putp(tparm(ss,(int)CurMode));
    }
    else{
        fputs(CURSOR_SHAPE[state->cursor.CurMode],stdout);
    }
    fflush(stdout);
    return 0;
}

// カーソル色を端末へ出力してstateへ保存する。返り値: 成功0、範囲外なら-1。
int SetCursorColor(struct editor_state *state,CURSOR_COLOR color){

    if((sizeof(CURSOR_COLOR_ESC)/sizeof(CURSOR_COLOR_ESC[0])) <= color){
        error_log_("cursor color error");
        return -1;
    }

    state->cursor.Color = color;
    fputs(CURSOR_COLOR_ESC[color],stdout);
    fflush(stdout);
    return 0;
}

// 次回ncursesへ反映するカーソル座標をstateへ保存する。返り値: 常に0。
int cur_pos_push(struct pos pos, struct editor_state *state){
    // 描画中にカーソルを動かすと表示がちらつくため、座標は貯めておき最後にset_cur_posで反映する。
    state->cursor.show_cur_pos_queue = pos;
    return 0;
}

// 保存されたカーソル座標をncursesへ反映する。返り値: 常に0。
int set_cur_pos(struct editor_state *state){
    move(state->cursor.show_cur_pos_queue.y,state->cursor.show_cur_pos_queue.x);
    state->cursor.screen_pos = state->cursor.show_cur_pos_queue;
    return 0;
}

// stateとncursesのカーソル表示状態を同時に切り替える。NULLなら何もしない。
void my_cur_set(struct editor_state *state,bool set){
    if(state == NULL)return;
    state->cursor.is_cur_show = set;
    const int rt = curs_set(set);
    if(rt == ERR){
        wrp_stderr_puts_("curses_set error");
    }
    return;
}



// t2-t1をミリ秒で返す(t2が前なら負)。

void editor_sync_cursor(struct editor_state *state){
    state->cursor.file_pos.x =
        editor_cursor_col_boundary(
            state,
             state->cursor.file_pos.y,
            state->cursor.file_pos.x
        );
    struct pos pos = editor_cursor_screen_pos(state);
    cur_pos_push(pos,state);
}

double comb_time_interval_ms(struct timespec t1,struct timespec t2){
    return (double)((t2.tv_sec * 1000) - (t1.tv_sec * 1000)) + 
        (((double)t2.tv_nsec / 1000000) - ((double)t1.tv_nsec / 1000000));
}
