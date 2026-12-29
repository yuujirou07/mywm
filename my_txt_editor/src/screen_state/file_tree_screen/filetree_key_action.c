// ファイルツリー(filetree_screen_mode)でキーが押されたときの処理を置く。
// キーと操作IDの対応は builtin_key_binding.h の表が持つ。

#include "editor.h"
#include "editor_draw.h"
#include "editor_types.h"
#include "editor_screen.h"
#include "filetree.h"
#include "keyboard/builtin_key_binding.h"


#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <wchar.h>
#include <wctype.h>
#include "editor_log.h"

// FT_ACT_SELECT_UP: 選択行を1つ上へ移す。
void ft_key_action_select_up(struct editor_state *state){
    ft_move_select_line(&state->file_tree_data,-1);
    state->render_flags |= RENDER_FILETREE;
}

// FT_ACT_SELECT_DOWN: 選択行を1つ下へ移す。
void ft_key_action_select_down(struct editor_state *state){
    ft_move_select_line(&state->file_tree_data,1);
    state->render_flags |= RENDER_FILETREE;
}

// FT_ACT_OPEN_ITEM: 選択項目を開く(ディレクトリは開閉、ファイルは読込して編集画面へ)。
void ft_key_action_open_item(struct editor_input_context *ctx){
    ft_open_select_item(&ctx->syntax_data, ctx->state);
}

// FT_ACT_ENTER_SEARCH: 検索モードへ入る。
void ft_key_action_enter_search(struct editor_state *state){
    ft_enter_search_mode(state);
}

// FT_ACT_CLOSE: ファイルツリーを閉じる。
void ft_key_action_close(struct editor_state *state){
    hide_filetree(state);
}

// EDIT_ACT_ENTER_LINE_JUMP(ツリー側): 行ジャンプ入力へ移る。
void ft_key_action_enter_line_jump(struct editor_state *state){
    editor_set_screen_state(state,line_jump_mode);
    reset_jump_mode(state);
    state->render_flags |= RENDER_LINE_JUMP;
}

// FT_ACT_WIDTH_SHRINK: ツリー幅を1桁縮める。
void ft_key_action_width_shrink(struct editor_input_context *ctx){
    change_file_tree_width(ctx,ctx->state->file_tree_data.ft_box.w - 1);
}

// FT_ACT_WIDTH_GROW: ツリー幅を1桁広げる。
void ft_key_action_width_grow(struct editor_input_context *ctx){
    change_file_tree_width(ctx,ctx->state->file_tree_data.ft_box.w + 1);
}

// CMN_ACT_MOUSE: マウスイベントをツリー画面で処理する。
void ft_key_action_mouse(struct editor_input_context *ctx){
    handle_mouse(ctx,0);
}

// FT_ACT_LEAVE_SEARCH: 検索モードを抜けてカーソルを隠す。
void ft_key_action_leave_search(struct editor_state *state){
    end_search_mode(&state->file_tree_data);
    my_cur_set(state,false);
    state->render_flags |= RENDER_FILETREE;
}

// FT_ACT_SEARCH_INPUT_CHAR: 検索文字列へ1文字wchrを追加する。満杯なら何もしない。
void ft_key_action_search_input_char(struct editor_state *state, wchar_t wchr){
    ft_search_data *tmp_search_data = &state->file_tree_data.ft_search_data;

    const size_t serch_str_len = wcslen(tmp_search_data->serch_str);
    //文字数がオーバーフローしていないかの判定
    if(serch_str_len >= 
        (sizeof(tmp_search_data->serch_str) /
        sizeof(tmp_search_data->serch_str[0]))){
        return;
    }
    tmp_search_data->serch_str[serch_str_len] = wchr;
    tmp_search_data->serch_str[serch_str_len + 1] = WNUL_;
    state->render_flags|=RENDER_FILETREE;
}

// FT_ACT_SEARCH_BACKSPACE: 検索文字列の末尾1文字を消す。
void ft_key_action_search_backspace(struct editor_state *state){
    ft_search_data *tmp_search_data = &state->file_tree_data.ft_search_data;

    size_t search_str_len = wcslen(tmp_search_data->serch_str);

    if(search_str_len > 0 && tmp_search_data->search_str_cur_idx > 0){
        wmemmove(
            &tmp_search_data->serch_str[tmp_search_data->search_str_cur_idx -1 ],
            &tmp_search_data->serch_str[tmp_search_data->search_str_cur_idx],
            search_str_len - tmp_search_data->search_str_cur_idx + 1);
            
        ft_screen_search_input_cur_move(state,-1);
        
        state->render_flags |= RENDER_FILETREE;
    }
}

// FT_ACT_SEARCH_CONFIRM: 検索文字列をパスとしてツリーのルートを変更する。
// 返り値: 成功0、文字列の変換に失敗したら-1。
int ft_key_action_search_confirm(struct editor_state *state){
    file_tree_data *tmp_file_tree = &state->file_tree_data;
    ft_search_data *tmp_search_data = &tmp_file_tree->ft_search_data;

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
    return 0;
}



int ft_key_action_move_dir_name_pos(struct editor_state *state,wint_t wch)
{
    if(wch == (wint_t)L'h'){
        state->file_tree_data.item_view_info.item_data_draw_start_num++;
    }
    else if(wch == (wint_t)L'l'){
        if(state->file_tree_data.item_view_info.item_data_draw_start_num > 0){
            state->file_tree_data.item_view_info.item_data_draw_start_num--;
        }
    }
    
    state->render_flags |= RENDER_FILETREE;

    return 0;
}

//ファイルツリーディレクトリデータ入力欄のカーソル移動処理
int ft_key_action_input_cur_move(struct editor_state *state,wchar_t wchr)
{
    if(state->file_tree_data.ft_search_data.is_search_mode == false){
        return -1;
    }
    //左移動
    if(wchr == BIND_KEY_LEFT){
        if(state->file_tree_data.ft_search_data.search_str_cur_idx > 0){
            ft_screen_search_input_cur_move(state,-1);
        }
    }
    //右移動
    else if(wchr == BIND_KEY_RIGTH){
        if(state->file_tree_data.ft_search_data.search_str_cur_idx < SIZE_MAX){
            //入力セルより右に行かないようガードする
            size_t str_len = wcslen(state->file_tree_data.ft_search_data.serch_str);
            size_t str_width = wcswidth(state->file_tree_data.ft_search_data.serch_str,str_len);

            if(state->file_tree_data.ft_search_data.search_str_cur_idx < str_width){
                ft_screen_search_input_cur_move(state,1);
            }
        }
    }


    state->render_flags |= RENDER_FILETREE;


    return 0;
}


// action_idに対応した処理を実行する。
// 返り値: 実行したら0、終了要求(CMN_ACT_QUIT)なら1、未対応のIDなら-1。
int ft_key_action_dispatch(struct editor_input_context *ctx,key_action_id action,wint_t ch){
    struct editor_state *state = ctx->state;

    switch(action)
    {
        case FT_ACT_SELECT_UP:          ft_key_action_select_up(state); return 0;
        case FT_ACT_SELECT_DOWN:        ft_key_action_select_down(state); return 0;
        case FT_ACT_OPEN_ITEM:          ft_key_action_open_item(ctx); return 0;
        case FT_ACT_ENTER_SEARCH:       ft_key_action_enter_search(state); return 0;
        case FT_ACT_LEAVE_SEARCH:       ft_key_action_leave_search(state); return 0;
        case FT_ACT_CLOSE:              ft_key_action_close(state); return 0;
        case FT_ACT_WIDTH_SHRINK:       ft_key_action_width_shrink(ctx); return 0;
        case FT_ACT_WIDTH_GROW:         ft_key_action_width_grow(ctx); return 0;
        case FT_ACT_SEARCH_INPUT_CHAR:  ft_key_action_search_input_char(state,(wchar_t)ch); return 0;
        case FT_ACT_SEARCH_CONFIRM:     (void)ft_key_action_search_confirm(state); return 0;
        case FT_ACT_DIR_MEM_NAME_MOVE:  ft_key_action_move_dir_name_pos(state,ch); return 0;
        case FT_ACT_INPUT_CUR_MOVE:     ft_key_action_input_cur_move(state,ch);
        // ツリー画面のCtrl+hは編集画面側の操作IDで登録されている。
        case CMN_ACT_MOUSE:             ft_key_action_mouse(ctx); return 0;
        case CMN_ACT_QUIT:              return 1;
        default:                        return -1;
    }
}
