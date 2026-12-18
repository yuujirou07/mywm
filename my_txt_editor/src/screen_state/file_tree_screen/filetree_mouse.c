#include <ncurses.h>
#include <stdlib.h>
#include <math.h>
#include <wctype.h>

#include "editor.h"
#include "editor_color.h"
#include "editor_log.h"
#include "filetree.h"
#include "ftj.h"
#include "editor_screen.h"

static int file_tree_is_on_outline(struct editor_state *state,MEVENT *ev);
static int is_within_double_click(struct timespec st);
static double get_time_elapsed_MS(struct timespec time);
static int file_tree_outline_first_click_process(struct editor_state *state);
static int editor_click_move_cursor(struct editor_state *state, const MEVENT *ev);
static void ft_mouse_click_event(syntax *syntax,struct editor_state *state,MEVENT mev);

// マウスイベントでツリーの開閉・ファイル読込・境界ドラッグ開始・編集画面への移行を処理する。
// 返り値: 常に0。
int ft_mouse_event(struct editor_input_context *ctx){
    MEVENT *ev = &ctx->mouse_event;
    struct editor_state *state = ctx->state;
    
    //ファイルツリーの枠線をダブルクリックした場合にリサイズ処理に移る
    if(state->file_tree_data.is_show == true){
        file_tree_data *tmp_ft_data = &state->file_tree_data;
        // 枠線のダブルクリック判定
        if((ev->bstate & (BUTTON1_PRESSED|BUTTON1_DOUBLE_CLICKED)) &&
                                            tmp_ft_data->is_grabed == false){

            ft_outline_click_data *tmp_outline_click_data =
                        &state->file_tree_data.outline_click_data;
            if(file_tree_is_on_outline(state,ev) == 0){
                tmp_outline_click_data->outline_click_count++;   
                //クリックが1っ回目かの判定
                if(tmp_outline_click_data->outline_click_count == 1){
                    file_tree_outline_first_click_process(state);
                }
                // 2回目のクリックが間隔内ならリサイズを開始する。
                else if(tmp_outline_click_data->outline_click_count == 2){
                    struct timespec st_time = tmp_outline_click_data->first_click_time;
                    tmp_ft_data->is_grabed = (is_within_double_click(st_time) == 0);
                    tmp_outline_click_data->outline_click_count = 0;                     
                }  
            }
            // 枠線外をクリックしたらクリック回数を0に戻す。
            else if(tmp_outline_click_data->outline_click_count > 0){
                tmp_outline_click_data->outline_click_count = 0;
            }
        }
        if((ev->bstate & BUTTON1_RELEASED) && tmp_ft_data->is_grabed == true){
            tmp_ft_data->is_grabed = false;
            tmp_ft_data->outline_click_data.outline_click_count = 0;
        }
    }

    //ファイルツリーリサイズ処理
    if(state->file_tree_data.is_grabed && 
        ev->bstate & REPORT_MOUSE_POSITION){

        // 溜まったマウスイベントを読み捨て、最新の座標をevへ取得する
        wint_t chr;
        int result;
        nodelay(stdscr,true);
        while((result = get_wch(&chr)) != ERR){
            if(result != KEY_CODE_YES || chr != KEY_MOUSE){
                unget_wch(chr);
                break;
            }
            if(getmouse(ev) != OK || 
                !(ev->bstate & REPORT_MOUSE_POSITION)){
                break;
            }
        }
        nodelay(stdscr,false);

        const int screen_width = getmaxx(ctx->win);
        int new_ft_width = ev->x;

        //ファイルツリー横幅制限
        if(ev->x < FILETREE_DEFAULT_SIZE_W_){
            new_ft_width = FILETREE_DEFAULT_SIZE_W_;
        }
        else if(screen_width < ev->x){
            new_ft_width = screen_width;
        }

        change_file_tree_width(ctx,new_ft_width);
    }

    //左クリック
    if(ev->bstate & (BUTTON1_PRESSED | BUTTON1_CLICKED)){
        struct box ft_box = ctx->state->file_tree_data.ft_box;
        // 枠線のクリックでファイルが開かないよう、枠線分の幅を除く。
        ft_box.w--;
        // ファイルツリー内クリック時の処理
        if(box_contains_point(ft_box,(struct pos){ev->x,ev->y}) == 0){
           ft_mouse_click_event(&ctx->syntax_data, state,*ev); 

        }
        else{
            editor_click_move_cursor(state,ev);
        }
    }
    //ファイルツリーの枠線をダブルクリックするとファイルツリーサイズを変更する
    if(ev->bstate & BUTTON1_DOUBLE_CLICKED ){
        //枠線クリック判定
        if(state->file_tree_data.ft_box.pos.x + 
                state->file_tree_data.ft_box.w == ev->x){
            state->file_tree_data.is_grabed = true;
        }
    }
    //スクロール判定
    else if(ev->bstate & 
        (BUTTON5_PRESSED | BUTTON5_CLICKED | 
            BUTTON4_CLICKED| BUTTON4_PRESSED)){

        struct box tmp_write_area_box = 
            comb_write_possible_area_to_box(state->write_area);

        //編集画面内でのスクロール
        if(box_contains_point(tmp_write_area_box,(struct pos){ev->x,ev->y}) == 0){
            editor_set_screen_state(state,edit_screen_mode);
            my_cur_set(state,true);
        }
        //ファイルツリー内でのスクロール
        else if(box_contains_point(
            state->file_tree_data.ft_box,
            (struct pos){ev->x,ev->y}) == 0){

        

            file_tree_data *tmp_file_tree = &state->file_tree_data;

            nodelay(stdscr,true);

            MEVENT msev = *ev;
            wint_t wint;

            do{
                //手前へのスクロールイベント
                if(msev.bstate & (BUTTON5_CLICKED | BUTTON5_PRESSED)){
                    
                    // 項目が枠に収まらず、末尾まで表示しきっていないときだけスクロールする。
                    if(tmp_file_tree->item_view_info.item_view_count_num > tmp_file_tree->ft_item_box.h && 
                        tmp_file_tree->item_view_info.item_view_count_num > 
                            tmp_file_tree->scroll_y + tmp_file_tree->ft_item_box.h){

                        tmp_file_tree->scroll_y++;
                    }
                }
                else if(msev.bstate & (BUTTON4_CLICKED | BUTTON4_PRESSED)){
                    //先頭まで戻っていない場合にのみスクロールする
                    if(tmp_file_tree->scroll_y > 0){
                                
                        tmp_file_tree->scroll_y--;
                    }
                }
                
                //マウスのスクロールキューの解消
                get_wch(&wint);
                if(wint == KEY_MOUSE){
                    if(getmouse(&msev) == OK){
                        if(msev.bstate &
                            (BUTTON5_PRESSED | 
                             BUTTON5_CLICKED | 
                             BUTTON4_CLICKED | 
                             BUTTON4_PRESSED)){
                            
                            continue;       
                        }
                        else{
                            ungetmouse(&msev);
                            break;
                        }
                    }
                }    
                else{
                    unget_wch(wint);
                    break;
                }           
            }
            while(1);

            nodelay(stdscr,false);
            state->render_flags |= RENDER_EDIT_SCREEN_BASE;
            state->render_flags |= RENDER_FILETREE;
        }
    }
    return 0;
}

// 1回目のクリック時刻stからダブルクリック判定間隔内なら0、間隔外なら1を返す。
static int is_within_double_click(struct timespec st){
    return (trunc(get_time_elapsed_MS(st)) < MOUSE_DOUBLE_CLICK_INTERVAL_) ? 0 : 1;
}

// 編集領域内のクリックならその位置へカーソルを移して編集画面にする。
// 返り値: 移動したら0、領域外なら1。
static int editor_click_move_cursor(struct editor_state *state, const MEVENT *ev){
    struct pos mouse_pos = {ev->x,ev->y};
    //editor_mouse_to_buffer_posは領域外でエラーログを出すため先に範囲判定する
    struct box write_area_box = comb_write_possible_area_to_box(state->write_area);
    if(box_contains_point(write_area_box,mouse_pos) != 0){
        return 1;
    }

    struct pos rel_pos = editor_mouse_to_buffer_pos(state,mouse_pos);

    //論理座標 (x=列、y=行の順で返る)
    struct pos logical_pos = editor_pos_to_buffer_pos(state,rel_pos);
    editor_set_cursor(state,logical_pos.y,logical_pos.x);
    editor_set_screen_state(state,edit_screen_mode);
    my_cur_set(state,true);
    return 0;
}

//マウス座標がファイルツリーの枠線の上にあるかの判定(上なら0、それ以外は1)
static int file_tree_is_on_outline(struct editor_state *state,MEVENT *ev){
    int out_line_pos_x = state->file_tree_data.ft_box.pos.x + state->file_tree_data.ft_box.w;
    return (out_line_pos_x == ev->x || out_line_pos_x - 1 == ev->x) ? 0 : 1;
}

// 枠線の1回目のクリックを処理する。ダブルクリックリサイズが無効なら即リサイズ開始、
// 有効なら2回目の判定用に時刻を記録する。
static int file_tree_outline_first_click_process(struct editor_state *state){
    if(FILETREE_ENABLE_OUTLINE_DOUBLE_CLICK_RESIZE_ == false){
        state->file_tree_data.is_grabed = true;
    }
    else{
        struct timespec *tmp_click_time = 
            &state->file_tree_data.outline_click_data.first_click_time;
        // 2回目のクリックとの時間差で判定するため、1回目の時刻を記録する。
        clock_gettime(CLOCK_MONOTONIC,tmp_click_time);
    } 
    return 0;
}

// timeから現在までの経過ミリ秒(CLOCK_MONOTONIC基準)を返す。
static double get_time_elapsed_MS(struct timespec time){
    struct timespec last_click_time;
    clock_gettime(CLOCK_MONOTONIC,&last_click_time);
    //ダブルクリックのミリ秒の差取得
    return comb_time_interval_ms(time,last_click_time);
}



// ツリー内のクリック行の項目を探して選択・操作する。
static void ft_mouse_click_event(syntax *syntax,struct editor_state *state,MEVENT mev){
 
    const int item_num = state->file_tree_data.item_view_info.item_view_count_num;
    ft_item_view_data *tmp_item_data = state->file_tree_data.item_view_info.item_view_data;
    //クリックした位置にアイテムがあるか調べる
    int j = -1;
    for(int i = 0;i < item_num;i++){
        if(tmp_item_data[i].screen_y == mev.y){
            j = i;
            break;
        }
    }

    if(j < 0){
        return;
    }

    ft_item_view_data *const item = &tmp_item_data[j];
    
    ft_item_open_event(syntax, state,item);
    // 選択行は項目領域内の0始まりの行で持つ(項目はft_item_boxの先頭行から並ぶ)。
    state->file_tree_data.item_view_info.ft_item_select_line =
        item->screen_y - state->file_tree_data.ft_item_box.pos.y;
    return;
}
