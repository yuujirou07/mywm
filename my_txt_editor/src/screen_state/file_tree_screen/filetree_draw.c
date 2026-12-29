#include <bits/types/mbstate_t.h>
#include <errno.h>
#include <ncurses.h>
#include <stddef.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <time.h>
#include <wchar.h>
#include <wctype.h>

#include "editor.h"
#include "editor_log.h"
#include "editor_types.h"
#include "filetree.h"
#include "ftj.h"
#include "editor_screen.h"
#include "editor_color.h"


static struct pos ft_get_item_name_pos(struct box ft_box,int file_h,int layer);

// tree_tableの子の名前を枠左上からlayer列・pos_y行の位置へ描く。返り値: 常に0。
// 現実装は座標を進めず、同じ場所へ重ねて描く。
int set_tree_item(struct box filetree_box,int layer,int pos_y,struct table *tree_table){
    const int x = filetree_box.pos.x + layer;
    const int y = filetree_box.pos.y + pos_y;

    for(int i = 0; i < tree_table->c_table_num;i++){
        mvaddstr(y,x,tree_table->c_table[i].s_data.d_name);
    }
    return 0;
}


// table_num件の項目へ表示座標と階層を再帰的に割り当てる(描画はしない)。
// layerは深さ、*file_hは次の相対行。枠の下端か確保失敗で打ち切る。
static void ft_update_filetree_data(struct editor_state *state,
                                file_tree_data *filetree_data,
                                struct table *table,int table_num,
                                int layer,int *file_h){
                                    
    struct box box = filetree_data->ft_item_box;

    for(int i = 0;i < table_num;i++){
        // スクロール分ずらした枠内の相対行
        int view_h = *file_h - filetree_data->scroll_y;
        //ファイルツリー外描画ガード
        if(view_h >= box.h - 1)return;
        ft_item_view_data *item_data =
            get_filetree_item_data(filetree_data,&table[i]);
        if(item_data == NULL)return;

        item_data->layer = layer;
        // 上へスクロールアウトした項目はscreen_y=-1のまま残す
        if(view_h >= 1){
            // i番目の要素の名前を描く画面座標
            struct pos item_name_pos = 
                ft_get_item_name_pos(box,view_h,layer);
            item_data->screen_y = item_name_pos.y;
            item_data->screen_x = item_name_pos.x;
        }   
        (*file_h)++;
        // 開いているディレクトリなら子の項目も再帰的に割り当てる。
        if(table[i].s_data.d_type == DT_DIR && item_data->is_open){
            if(load_child_dir(&table[i]) == 0){
                ft_update_filetree_data(
                    state,
                    filetree_data,
                    table[i].c_table,
                    table[i].c_table_num,
                    layer + 1,
                    file_h
                );
            }
        }
    }
}


// 枠内を消して境界線を描き、項目の座標を振り直してから項目を描く。返り値: 常に0。
int draw_filetree(struct editor_state *state,file_tree_data *filetree_data){
    struct box box = filetree_data->ft_box;

    if(box.w <= 2 || box.h <= 2 || filetree_data->root_node == NULL){
        return 0;
    }

    //前に表示されていたツリーをクリアする
    clear_box_area(box);


    //開発用
    filetree_data->ft_side = LEFT;

    // ツリーが左右にあるなら反対側に境界線を引く。
    if(filetree_data->ft_side == LEFT || filetree_data->ft_side == RIGHT){
        int wall_pos_x = (filetree_data->ft_side == LEFT)
            ?(box.pos.x + box.w):box.pos.x;  

        for(int i = box.pos.y;i < box.pos.y + box.h;i++){
            mvaddch(i,wall_pos_x,ACS_VLINE);
        }
    }
    
    // 画面行は描画のたびに振り直す。-1のまま残った項目は画面外で、クリック判定に当たらない。
    for(int i = 0;i < filetree_data->item_view_info.item_view_count_num;i++){
        filetree_data->item_view_info.item_view_data[i].screen_y = -1;
        filetree_data->item_view_info.item_view_data[i].screen_x = -1;
    }

    int file_h = 1;
    ft_update_filetree_data(
        state,filetree_data,
        filetree_data->root_node->c_table,
        filetree_data->root_node->c_table_num,
        0,
        &file_h
    );
    
    ft_draw_filetree_data(state,filetree_data);
    //ファイル検索で入力された文字の描画処理
    if(filetree_data->ft_search_data.is_search_mode){
        ft_draw_serch_input(state);
    }

    return 0;
}


// 相対行file_h・階層layerの項目名を描く画面座標を返す(階層ごとに2列字下げ)。
// file_hは項目領域の先頭を1とする。範囲検査はしない。
static struct pos ft_get_item_name_pos(struct box ft_box,int file_h,int layer){
    struct pos tmp_pos;
    tmp_pos.x = ft_box.pos.x + 1 + (layer * 2);
    tmp_pos.y = ft_box.pos.y + file_h - 1;
    return tmp_pos;
}


// 項目1件をscreen_y/screen_xへアイコンと名前の順に描く。
// 名前を描く幅が残っていなければ名前は描かない。
static void ft_draw_item_data(struct editor_state *state,struct box ft_box,
                         ft_item_view_data *view_data){

    const char *item_name = view_data->table_ptr->s_data.d_name;
    
    const char *icon;
    //ディレクトリは開閉状態、それ以外は拡張子に応じたアイコンを使う
    if(view_data->table_ptr->s_data.d_type == DT_DIR){
        icon = view_data->is_open ? FILE_TREE_ICON_OPEN_ : FILE_TREE_ICON_CLOSE_;
    }
    else{
        icon = get_file_ext_code(item_name,&state->icon_data);
    }

    //ワイド文字変換時の配列数取得
    size_t w_icon_len      = mbsrtowcs(NULL,&icon,0,NULL);
    size_t w_item_name_len = mbsrtowcs(NULL,&item_name,0,NULL);
    
    if(w_icon_len == (size_t)-1 || w_item_name_len == (size_t)-1){
        wrp_stderr_puts_(strerror(errno));
        return;
    }

    wchar_t w_icon[w_icon_len + 1];
    wchar_t w_item[w_item_name_len + 1];

    //ワイド文字変換処理
    size_t w_icon_rt = mbsrtowcs(w_icon,&icon,w_icon_len + 1,NULL);
    size_t w_item_rt = mbsrtowcs(w_item,&item_name,w_item_name_len + 1,NULL);

    if(w_icon_rt == (size_t)-1 || w_item_rt == (size_t)-1){
        wrp_stderr_puts_(strerror(errno));
        return;
    }

    //アイコンとディレクトリ内メンバ名統合
    wchar_t w_draw_data[w_icon_len + w_item_name_len + 1];
    wmemcpy(w_draw_data,w_icon,w_icon_len);
    wmemcpy(w_draw_data + w_icon_len,w_item,w_item_name_len);
    w_draw_data[w_icon_len + w_item_name_len] = WNUL_;

    const size_t draw_data_start_num = state->file_tree_data.item_view_info.item_data_draw_start_num;

    //draw_data_start_numが0以上であればアイコンは一番右にあり、必ず非表示になるので、
    //draw_data_start_num - 1をし、アイコンは配列を2要素使う場合もあるので、w_icon_len分を加算した値にする
    size_t draw_data_start_offset = 0;
    if(draw_data_start_num > 0){
        draw_data_start_offset =  draw_data_start_num - 1 + w_icon_len;
    }

    
    int w_icon_width = wcswidth(w_icon,w_icon_len);
    int w_item_with = wcswidth(w_item,w_item_name_len);
    
    if(w_icon_width <= 0 || w_item_with <= 0){
        wrp_stderr_puts_("item draw data under flow error");
        return;
    }

    size_t size_t_cast_w_icon_width = w_icon_width;
    size_t size_t_cast_w_item_width = w_item_with;

    if(draw_data_start_offset >= size_t_cast_w_icon_width + size_t_cast_w_item_width){
        return;
    }

    //枠内描画制限
    const size_t draw_data_max_size = (ft_box.w - 1) - view_data->screen_x;
    
    mvaddnwstr(
        view_data->screen_y,
        view_data->screen_x,
        &w_draw_data[draw_data_start_offset],
        draw_data_max_size
    );
    
    return;
}


// 枠の高さ-1件までの項目を記録済みの座標へアイコン付きで描く。返り値: 常に0。
int ft_draw_filetree_data(struct editor_state *state,file_tree_data *file_tree_data){
       
    struct box ft_box = file_tree_data->ft_box;
    ft_item_view_data **sorted_item_view_data;
    //y座標の昇順にソートした配列を取得する
    int sorted_num = ft_get_sorted_screen_y_item_view_data(
            file_tree_data->item_view_info.item_view_data,
            file_tree_data->item_view_info.item_view_count_num,
            &sorted_item_view_data
        );

    if(sorted_num <= 0){
        return -1;
    }

    int i = 0;
    //実際に表示するアイテム個数カウンター
    int drawing_item_count = 0;
    while(i < sorted_num){
        ft_item_view_data *tmp_view_data = sorted_item_view_data[i];

        if(tmp_view_data->screen_y < 1){
            i++;
            continue;
        }
        
        // screen_y=-1は画面外の項目。表示行はft_update_filetree_dataで枠内に制限済み。
        if(tmp_view_data->screen_y < 0){
            i++;
            continue;
        }


        ft_draw_item_data(state,ft_box,tmp_view_data);


        // 選択中の項目は行の幅いっぱい(枠線を除く)を薄い白背景にする。
        // 選択行は項目領域内の0始まりなので、screen_yを同じ基準に直して比べる。
        const int item_row = tmp_view_data->screen_y - file_tree_data->ft_item_box.pos.y;
        //ファイルツリーにフォーカスしているときだけ色を変える
        if(item_row == file_tree_data->item_view_info.ft_item_select_line && 
            editor_get_screen_state(state) == filetree_screen_mode){
            set_cell_color_pair(
                PAIR_FILETREE_SELECT_,
                ft_box.pos.x,
                tmp_view_data->screen_y,
                ft_box.w
            );
        }
        
        drawing_item_count++;
        i++;
    }
    
    file_tree_data->item_view_info.drawing_item_num = drawing_item_count;

    free(sorted_item_view_data);
    
    return 0;
}


int ft_draw_serch_input(struct editor_state *state){
    
    const ft_search_data *tmp_search_data = &state->file_tree_data.ft_search_data;
    const int str_draw_width_max = tmp_search_data->ft_search_box.w - 1;
    
    const wchar_t *tmp_wchr = &tmp_search_data->serch_str[0];

    //search_str文字配列の使用文字数
    const int wstr_len = wcslen(tmp_wchr);

    // 検索文字列は表示幅で判定し、枠に収まる末尾の部分を描く(入力中の文字が見えるように)。
    if(str_draw_width_max > 0){
        int draw_str_len = 0;
        int draw_width = 0;

        for(int i = wstr_len - 1;i >= 0;i--){
            const int wchr_width = wcwidth(tmp_wchr[i]);
            //幅を持たない文字と、枠に収まらない文字の手前で打ち切る
            if(wchr_width < 1 || draw_width + wchr_width > str_draw_width_max){
                break;
            }
            draw_width += wchr_width;
            draw_str_len++;
        }
        tmp_wchr = &tmp_wchr[wstr_len - draw_str_len];
    }
    else{
        //枠に描ける幅が無ければ空文字列にする
        tmp_wchr = &tmp_wchr[wstr_len];
    }

    struct pos cur_pos = tmp_search_data->ft_search_box.pos;

    mvaddwstr(
        tmp_search_data->ft_search_box.pos.y,
        tmp_search_data->ft_search_box.pos.x,
        tmp_wchr
    );
    
    cur_pos.x = state->file_tree_data.ft_search_data.search_str_cur_idx;
    
    cur_pos_push(cur_pos,state);

   return 0;
}