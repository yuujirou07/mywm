#include <ncurses.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <math.h>
#include <wchar.h>
#include <wctype.h>

#include "editor.h"
#include "editor_mouse.h"
#include "path_util.h"
#include "editor_func.h"
#include "editor_log.h"
#include "editor_types.h"
#include "filetree.h"
#include "ftj.h"
#include "editor_screen.h"
#include"editor_color.h"


// ツリーをft_boxに表示し、編集領域・ステータスバー・カーソルを合わせる。
void show_filetree(struct editor_input_context *ctx,struct box ft_box){
    struct editor_state *state = ctx->state;
    my_cur_set(state,false);
    set_filetree_box(&state->file_tree_data,ft_box);
    state->file_tree_data.is_show = true;

    if(state->settings_data.show_status_bar){
        // ステータスバーが上下にあるとツリーと重なるため、重ならない大きさにする。
        if(state->settings_data.bar_side_state == top ||
            state->settings_data.bar_side_state == bottom){
            int x = getmaxx(stdscr);
            //ステータスバーの範囲変更
            struct box tmp_status_bar_box =
                {(struct pos){ft_box.pos.x + ft_box.w,state->status_bar->pos.y},
                x - (ft_box.pos.x + ft_box.w),
                state->status_bar->h};
            //変更前の枠を消す
            clear_status_bar_outline(state);

            set_status_bar_size(state,tmp_status_bar_box);
            state->render_flags |= RENDER_STATUS_BAR_LINE;
        }
    }
    // 編集領域と区切り線を新しい左端へ合わせ、新しい位置で描き直す。
    editor_apply_write_area(state);
    editor_sync_split_line(state);
    editor_sync_cursor(state);
    state->render_flags |= RENDER_EDIT_SCREEN_BASE;
    state->render_flags |= RENDER_FILETREE;
    state->render_flags |= RENDER_FILE_DATA;
}


// ファイルツリーを閉じ、編集領域を元の位置へ戻す。
void hide_filetree(struct editor_state *state){
    state->file_tree_data.is_show = false;
    state->file_tree_data.ft_box = (struct box){(struct pos){0,0},0,0};
    state->file_tree_data.ft_item_box = (struct box){(struct pos){0,0},0,0};
    editor_apply_write_area(state);
    editor_sync_split_line(state);

    // ツリーの枠が残らないよう画面全体を消してから編集画面へ戻す。
    restore_edit_screen(state);

    //ステータスバーのサイズを戻す
    if(state->settings_data.show_status_bar){
        if(state->settings_data.bar_side_state == top || 
            state->settings_data.bar_side_state == bottom){
            int status_bar_y = (state->settings_data.bar_side_state == top)?1:getmaxy(stdscr) - 1;
            state->status_bar->pos = (struct pos){0,status_bar_y};
            state->status_bar->w = getmaxx(stdscr);
            state->status_bar->h = 3;
        }
        state->render_flags |= RENDER_STATUS_BAR_LINE;
    }

    file_tree_data *tmp_file_tree = &state->file_tree_data;
    end_search_mode(tmp_file_tree);    
    
}


// 選択行の項目を開き、通常ファイルなら編集画面へ移る。
void ft_open_select_item(syntax *syntax,struct editor_state *state){
    int item_view_num = state->file_tree_data.item_view_count_num;
    // 選択行(項目領域内の0始まり)を画面のy座標へ変換する。
    const struct box item_box = state->file_tree_data.ft_item_box;
    int select_line = item_box.pos.y + state->file_tree_data.ft_item_select_line;
    ft_item_view_data *tmp_item_data_list = state->file_tree_data.item_view_data;

    ft_item_view_data *tmp_item = NULL;
    for(int i = 0;i < item_view_num;i++){
        if(tmp_item_data_list[i].screen_y == select_line){
            tmp_item = &tmp_item_data_list[i];
            break;
        }
    }
    
    if(tmp_item != NULL){
        enum path_type open_type = ft_item_open_event(syntax, state,tmp_item);
        //通常ファイルなら編集画面に移動する
        if(open_type == PATH_TYPE_FILE){
            editor_set_screen_state(state,edit_screen_mode);
            set_cell_color_pair(PAIR_TEXT_,item_box.pos.x,tmp_item->screen_y,item_box.w - 1);
            my_cur_set(state,true);
            state->render_flags |= RENDER_EDIT_SCREEN_BASE;
            state->render_flags |= RENDER_FILETREE;
        }
    }
}


// ツリー画面の入力(開閉・幅変更・マウス操作・行ジャンプ)を処理する。
// 返り値: qによる終了要求は1、それ以外は0。
int handle_filetree_screen_input(struct editor_input_context *ctx,wint_t ch,int input_result){
    struct editor_state *state = ctx->state;
    file_tree_data *tmp_file_tree = &state->file_tree_data;

    if(ch == KEY_MOUSE){
        handle_mouse(ctx,0);
    }
    else if(tmp_file_tree->ft_search_data.is_search_mode){
        ft_handle_search_mode(state,input_result,(wchar_t)ch);
    }
    else{
        ft_handle_normal_mode(ctx,ch);
    }

    return 0;
}


// ツリー幅をwidthへ更新し、編集領域と再描画要求を設定する。
// 返り値: 成功0、既存幅が0以下か画面幅以上なら-1。
int change_file_tree_width(struct editor_input_context *ctx,int width){
    const int x = getmaxx(stdscr);
    
    file_tree_data *tmp_ft_data = &ctx->state->file_tree_data;
    if(tmp_ft_data->ft_box.w <= 0 || x <= tmp_ft_data->ft_box.w){
        return -1;
    }
    tmp_ft_data->ft_box.w = width;
    show_filetree(ctx,tmp_ft_data->ft_box);
    return 0;
}

// 項目を開く。ディレクトリなら開閉を切り替え、ファイルなら読み込んで表示を更新する。
enum path_type ft_item_open_event(syntax *syntax,struct editor_state *state,ft_item_view_data *item_data){

    ft_item_view_data *item = item_data;

    enum path_type path_state =
        get_path_type(item->table_ptr->absolute_path);
        
    if(path_state == PATH_TYPE_DIR){
        item->is_open = !item->is_open;
        state->render_flags |= RENDER_FILETREE;
    }
    else if(path_state == PATH_TYPE_FILE){
        struct file_browse_select_state select_state;
        fb_load_file(state,NULL,0
            ,item->table_ptr->absolute_path,
            &select_state);
        
        if(select_state.select_state == PATH_TYPE_FILE){
            load_screen_size(state);
            editor_set_cursor(state,0,0);
            state->render_flags |= RENDER_FILE_DATA;
            state->render_flags |= RENDER_EDIT_SCREEN_BASE;
            state->render_flags |= RENDER_FILETREE;
            if(state->settings_data.built_in_syntax){
                set_syntax_data(syntax,state);
            }
        }
    }
    return path_state;
}


// '<'・左キーでツリー幅を1縮め、'>'・右キーで1広げる。返り値: 幅変更キーなら0、それ以外-1。
int ft_resize_by_key(struct editor_input_context *ctx,wchar_t wchr){

    if(wchr == '>' || wchr == '<' || wchr == KEY_LEFT || wchr == KEY_RIGHT){
        int size_fiff = (wchr == '<')?-1:(wchr == KEY_LEFT)?-1:1;
        //画面外にいくかの判定をつける
        int ft_w = ctx->state->file_tree_data.ft_box.w + size_fiff;
        change_file_tree_width(ctx,ft_w);
        return 0;
    }
    return -1;
}



// 検索モードに入り、カーソルを検索欄へ移す。返り値: 常に0。
int ft_enter_search_mode(struct editor_state *state){
    const struct pos serch_box_pos = state->file_tree_data.ft_search_data.ft_search_box.pos;
    struct pos cur_pos = 
        (struct pos){serch_box_pos.x,serch_box_pos.y};

    cur_pos_push(cur_pos,state);
    SetCursorMode(state,CURSOR_INPUT_MODE);
    my_cur_set(state,true);
    state->file_tree_data.ft_search_data.is_search_mode = true;
    return 0;     
}


// 選択行をdiffだけ動かす(範囲外へは動かさない)。返り値: 常に0。
int ft_move_select_line(file_tree_data *file_tree,int diff){
    if(file_tree->item_view_count_num > 
        file_tree->ft_item_select_line){

        int next_select_line = file_tree->ft_item_select_line + diff;
        
        ft_set_file_tree_item_select_line(
            file_tree,
            next_select_line
        );
    }
    return 0;
}

// 通常モードの1文字入力を処理する(j/kで選択移動、Enterで開く)。
// 返り値: qなら1、それ以外は0。
int ft_handle_normal_mode(struct editor_input_context *ctx,wchar_t wchr){

    struct editor_state *state = ctx->state;
    file_tree_data *tmp_file_tree = &state->file_tree_data;

    // 通常モードのキーは組み込みの割り当て表がすべて持つ。
    int key_result = key_input_event_handle(ctx, filetree_screen_mode, wchr);
    if(key_result >= 0){
        return (key_result == 1) ? 1 : 0;
    }
    else{
        exit(1);
    }

    if(wchr == (wchar_t)L'j' || wchr == (wchar_t)L'k'){
            ft_move_select_line(tmp_file_tree,(wchr == (wchar_t)L'k')?-1:1);
            state->render_flags |= RENDER_FILETREE;
    }

    if((wchr == KEY_ENTER || wchr == L'\n') && 
        !tmp_file_tree->ft_search_data.is_search_mode){
        ft_open_select_item(&ctx->syntax_data, state);
    }

    if(wchr == (wchar_t)L'i'){
        ft_enter_search_mode(state);
    }

    if(wchr == CTRL_('n')){
        // ツリーを出したキーと同じキーで閉じる。
        hide_filetree(state);
        return 0;
    }
    else if(wchr == CTRL_('h')){
        editor_set_screen_state(state,line_jump_mode);
        reset_jump_mode(state);
        state->render_flags |= RENDER_LINE_JUMP;
    }
    if(wchr == 'q')return 1;
    if(wchr == KEY_MOUSE){
        handle_mouse(ctx,0);
    }
    
    //ファイルツリーの横幅変更処理
    if(wchr == '>' || wchr == '<' || 
        wchr == KEY_LEFT || wchr == KEY_RIGHT){
        ft_resize_by_key(ctx,wchr);
    }
    return 0;    
}

// 検索モードの1文字入力を検索文字列へ反映する。返り値: 常に0。
int ft_handle_search_mode(struct editor_state *state,int input_result,wchar_t wchr){

    file_tree_data *tmp_file_tree = &state->file_tree_data;
    ft_search_data *tmp_search_data = &tmp_file_tree->ft_search_data;

    // 確定・取消・削除キーは組み込みの割り当て表が持つ。印刷可能文字は既定経路で追加する。
    int key_result = key_input_event_handle(state->input_ctx, filetree_screen_mode, wchr);
    if(key_result >= 0){
        return 0;
    }

    if(input_result == OK && (iswgraph((wint_t)wchr) || wchr == L' ')&& wchr != KEY_BACKSPACE){
        const size_t serch_str_len = wcslen(tmp_search_data->serch_str);
        //文字数がオーバーフローしていないかの判定
        if(serch_str_len >= 
            (sizeof(tmp_search_data->serch_str) /
            sizeof(tmp_search_data->serch_str[0]))){
            return 0;
        }

        else{
            tmp_search_data->serch_str[serch_str_len] = wchr;
            tmp_search_data->serch_str[serch_str_len + 1] = WNUL_;
            state->render_flags|=RENDER_FILETREE;
        }
    }
    else if(KEY_ESC(wchr)){
        end_search_mode(tmp_file_tree);
        my_cur_set(state,false);
        state->render_flags |= RENDER_FILETREE;
    }
    else if(wchr == KEY_BACKSPACE){
        size_t search_str_len = wcslen(tmp_search_data->serch_str);
        if(search_str_len > 0){
            tmp_search_data->serch_str[search_str_len - 1] = WNUL_;
            state->render_flags |= RENDER_FILETREE;
        }
    }
    else if(wchr == '\n' || wchr == KEY_ENTER || wchr == '\r'){
        size_t need = wcstombs(NULL,tmp_search_data->serch_str,0);
        if(need == (size_t)-1){
            return -1;
        }

        char chr_str[need + 1];
        size_t rt = wcstombs(chr_str,tmp_search_data->serch_str,need);
        if(rt == (size_t)-1){
            return-1;
        }
        chr_str[need] = NUL_;
        error_log_write(chr_str);

        if(ft_change_root_dir(tmp_file_tree,chr_str) == 0){ 
            state->render_flags |= RENDER_FILETREE; 
        }
    }
    else if(wchr == CTRL_('n')){
        hide_filetree(state);
    }

    return 0;
}