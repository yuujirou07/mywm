#include <ncurses.h>
#include <stddef.h>
#include <stdlib.h>
#include <wchar.h>

#include "editor.h"
#include "editor_log.h"
#include "editor_types.h"
#include "filetree.h"
#include "ftj.h"
#include "path_util.h"


// ツリーのデータを初期状態(領域0・未作成・非表示)にする。返り値: 成功0、NULLなら-1。
int ft_init_file_tree(file_tree_data *file_tree){
    if(file_tree == NULL){
        return -1;
    }

    file_tree->ft_box = (struct box){(struct pos){0,0},0,0};

    // 検索欄は高さだけ機能上の既定値(1行)を持つ。位置と幅はset_filetree_boxが枠から決める。
    file_tree->ft_search_data.ft_search_box =
        (struct box){(struct pos){0,0},0,FILETREE_SEARCH_BOX_HEIGHT_};
    file_tree->ft_search_data.is_search_mode = false;
    file_tree->ft_search_data.serch_str[0] = WNUL_;
    file_tree->ft_item_box = (struct box){(struct pos){0,0},0,0};
    file_tree->root_node = NULL;
    file_tree->is_show = false;
    file_tree->outline_click_data.outline_click_count = 0;
    file_tree->outline_click_data.first_click_time.tv_nsec = 0;
    file_tree->outline_click_data.first_click_time.tv_sec = 0;
    file_tree->item_view_info.item_data_draw_start_num = 0;
    file_tree->ft_search_data.search_str_cur_idx = 0;
    file_tree->ft_search_data.serch_str_draw_start_pos_ptr = &file_tree->ft_search_data.serch_str[0];
    
    return 0;
}


// pathを起点とするツリーと直下項目の表示状態を作る。返り値: 成功0、失敗-1。
// root_nodeはclose_tree、item_view_dataはfreeで呼び出し側が解放する。
int get_root_file_tree_data(file_tree_data *file_tree,const char *path){
    if(file_tree->root_node != NULL){
        close_tree(file_tree->root_node);        
    }

    file_tree->root_node = create_tree(path);
    if(file_tree->root_node == NULL){
        error_log_("can not create file tree");
        return -1;
    }

    const int mem_num = file_tree->root_node->c_table_num; 
    if(mem_num == 0)return 0;
    
    if(file_tree->item_view_info.item_view_data == NULL){
        file_tree->item_view_info.item_view_data = malloc(sizeof(ft_item_view_data) * mem_num);
        if(file_tree->item_view_info.item_view_data == NULL){
            close_tree(file_tree->root_node);
            file_tree->root_node = NULL;
            return -1;
        }
    }
    else if(file_tree->item_view_info.item_view_data_allocate_num <= mem_num){
        ft_item_view_data *tmp_item_view_data = 
            realloc(
                file_tree->item_view_info.item_view_data,
                sizeof(ft_item_view_data) * mem_num
            );
        if(tmp_item_view_data == NULL){
            wrp_stderr_puts_("realloc error");
            return -1;
        }
        file_tree->item_view_info.item_view_data = tmp_item_view_data;
    }
    file_tree->item_view_info.item_view_count_num = mem_num;
    file_tree->item_view_info.item_view_data_allocate_num = mem_num;

    for(int i = 0;i < mem_num;i++){
        file_tree->item_view_info.item_view_data[i].table_ptr = &file_tree->root_node->c_table[i];
        file_tree->item_view_info.item_view_data[i].is_open = false;
        file_tree->item_view_info.item_view_data[i].layer = 0;
        file_tree->item_view_info.item_view_data[i].screen_y = -1;
        file_tree->item_view_info.item_view_data[i].screen_x = -1;
    }

    return 0;
}


// table_ptrの表示状態を探し、無ければ閉じた状態で追加する。
// 返り値: 要素の借用ポインタ、失敗NULL(後の追加で無効になり得る)。
ft_item_view_data *get_filetree_item_data(file_tree_data *file_tree,
                                                struct table *table_ptr){

    for(int i = 0;i < file_tree->item_view_info.item_view_count_num;i++){
        if(file_tree->item_view_info.item_view_data[i].table_ptr == table_ptr){
            return &file_tree->item_view_info.item_view_data[i];
        }
    }

    int new_count = file_tree->item_view_info.item_view_count_num + 1;
    ft_item_view_data *new_data = file_tree->item_view_info.item_view_data;

    // 確保数が足りないときだけ2倍に拡張する(確保数0からは1にする)。
    if(file_tree->item_view_info.item_view_data_allocate_num < new_count){

        int new_allocate_num = (file_tree->item_view_info.item_view_data_allocate_num > 0)
            ?file_tree->item_view_info.item_view_data_allocate_num * 2 : 1;

        new_data 
            = realloc(
            file_tree->item_view_info.item_view_data,
            sizeof(ft_item_view_data) * new_allocate_num
            );
            
        if(new_data == NULL)return NULL;
        file_tree->item_view_info.item_view_data_allocate_num = new_allocate_num;
    }

    file_tree->item_view_info.item_view_data = new_data;
    file_tree->item_view_info.item_view_count_num = new_count;
    
    new_data[new_count - 1].table_ptr = table_ptr;
    new_data[new_count - 1].is_open = false;
    new_data[new_count - 1].layer = 0;
    new_data[new_count - 1].screen_y = -1;
    new_data[new_count - 1].screen_x = -1;
    return &new_data[new_count - 1];
}


// 選択行をline_numにする。返り値: 成功0、NULL・範囲外なら-1。
int ft_set_file_tree_item_select_line(file_tree_data *file_tree_data,int line_num){
    if(file_tree_data == NULL || line_num < 0){
        return -1;
    }

    if(file_tree_data->ft_box.h <= line_num || 
        file_tree_data->item_view_info.drawing_item_num <= line_num){
        return -1;
    }

    file_tree_data->item_view_info.ft_item_select_line = line_num;
    return 0;
}


// 枠をfiletree_boxにし、項目領域と検索欄(枠の最上行)も求め直す。返り値: 常に0。
int set_filetree_box(file_tree_data *filetree_data,struct box filetree_box){
    int search_h = FILETREE_SEARCH_BOX_HEIGHT_;
    if(search_h > filetree_box.h)search_h = filetree_box.h;

    filetree_data->ft_box = filetree_box;
    filetree_data->ft_item_box = filetree_box;
    filetree_data->ft_item_box.pos.y += search_h;
    filetree_data->ft_item_box.h -= search_h;

    // 検索欄は枠の最上行。入力中はここへ検索文字列を描く。
    filetree_data->ft_search_data.ft_search_box = (struct box){
        {filetree_box.pos.x,filetree_box.pos.y},
        filetree_box.w,
        search_h
    };
    return 0;
}


// draw_file_member_start_num以降のlayer階層の項目を集め、ポインタ配列を*item_view_dataへ確保する。
// 返り値: 件数(0件ならNULL)、失敗-1。配列は呼び出し側でfreeする(要素は借用)。
int ft_get_same_layer_item_view_data(file_tree_data *file_tree_data,int layer,
                                    ft_item_view_data ***item_view_data,int *item_view_num){

    if(layer < 0 || file_tree_data == NULL || 
        item_view_data == NULL || item_view_num == NULL){
        return -1;
    }


    ft_item_view_data *tmp_item_view_data_list[file_tree_data->item_view_info.item_view_count_num];
    int tmp_item_view_data_count = 0;

    for(int i = file_tree_data->item_view_info.draw_file_member_start_num;i < file_tree_data->item_view_info.item_view_count_num;i++){
        ft_item_view_data *tmp_item_view_data = &file_tree_data->item_view_info.item_view_data[i];

        if(tmp_item_view_data->layer == layer){
            tmp_item_view_data_list[tmp_item_view_data_count] = tmp_item_view_data;
            tmp_item_view_data_count++;
        }
    }
    
    if(tmp_item_view_data_count <= 0){
        *item_view_num = 0;
        *item_view_data = NULL;
        return 0;
    }

    ft_item_view_data **layer_item_view_data = 
        malloc(sizeof(ft_item_view_data *) * tmp_item_view_data_count);

    if(layer_item_view_data == NULL){
        *item_view_num = 0;
        *item_view_data = NULL;
        wrp_stderr_puts_("file tree view malloc error");
        return -1;
    }

    for(int i = 0;i < tmp_item_view_data_count;i++){
        layer_item_view_data[i] = tmp_item_view_data_list[i];
    }

    *item_view_data = layer_item_view_data;
    *item_view_num = tmp_item_view_data_count;

    return tmp_item_view_data_count;
}


// qsort用: 要素a,bをscreen_yで比較する。
static int ft_cmp_screen_y(const void *a,const void *b){
    const ft_item_view_data *item_a = *(ft_item_view_data * const *)a;
    const ft_item_view_data *item_b = *(ft_item_view_data * const *)b;
    return (item_a->screen_y > item_b->screen_y) - (item_a->screen_y < item_b->screen_y);
}


// item_view_dataをscreen_y昇順に並べたポインタ配列を*sorted_dataへ確保する。
// 返り値: 件数、失敗-1。*sorted_dataは呼び出し側でfreeする(要素は借用)。
int ft_get_sorted_screen_y_item_view_data(
    ft_item_view_data *item_view_data,
    int item_view_num,
    ft_item_view_data ***sorted_data){

    if(item_view_data == NULL || 
        item_view_num < 0     || 
        sorted_data == NULL){
        
        return -1;
    }
    *sorted_data = NULL;
    if(item_view_num == 0)return 0;

    ft_item_view_data **tmp_sorted_data = 
        malloc(sizeof(ft_item_view_data *) * item_view_num);
        
    if(tmp_sorted_data == NULL){
        wrp_stderr_puts_("file tree sort malloc error");
        return -1;
    }

    // 構造体の配列から各要素へのポインタを並べる(中身のコピーではなく借用)
    for(int i = 0;i < item_view_num;i++){
        tmp_sorted_data[i] = &item_view_data[i];
    }

    qsort(
        tmp_sorted_data,
        item_view_num,
        sizeof(ft_item_view_data *),
        ft_cmp_screen_y
    );

    *sorted_data = tmp_sorted_data;
    
    return item_view_num;
}


// 表示項目の最大階層を返す。0件以下なら0、NULLなら-1。
int ft_get_max_layer_item_view_data(ft_item_view_data *item_view_data,int item_view_num){
    if(item_view_data == NULL){
        return -1;
    }
    if(item_view_num <= 0){
        return 0;
    }

    int tmp_layer = 0;
    for(int i = 0;i < item_view_num;i++){
        if(item_view_data[i].layer > tmp_layer){
            tmp_layer = item_view_data[i].layer;
            continue;
        }        
    }
    return tmp_layer;
}

int end_search_mode(file_tree_data *file_tree_data){
    ft_search_data *tmp_search_data = &file_tree_data->ft_search_data;
    tmp_search_data->serch_str[0] = WNUL_;
    tmp_search_data->is_search_mode = false;
    tmp_search_data->search_str_cur_idx = 0;
    return 0;
}



int ft_change_root_dir(file_tree_data *ft_tree_data,const char *path){
    
    enum path_type type = get_path_type(path);
    if(type != PATH_TYPE_DIR && type != PATH_TYPE_LNK){
        return -1;
    }

    struct root_node *tmp_root_node = create_tree(path); 
    if(tmp_root_node == NULL){
        return -1;
    }

    const int root_mem = tmp_root_node->c_table_num;
    if(root_mem <= 0){
        return -1;
    }

    ft_item_view_data *tmp_item_data = ft_tree_data->item_view_info.item_view_data; 
    if(tmp_item_data == NULL){
        tmp_item_data = malloc(root_mem * sizeof(ft_item_view_data));
        if(tmp_item_data == NULL){
            wrp_stderr_puts_("malloc error");
            close_tree(tmp_root_node);
            return -1;
        }
        ft_tree_data->item_view_info.item_view_data_allocate_num = root_mem;
    }
    else if(ft_tree_data->item_view_info.item_view_data_allocate_num <= root_mem){
        ft_item_view_data *tmp_tmp_item_data = 
            realloc(
                tmp_item_data,
                root_mem * sizeof(ft_item_view_data)
            );
        if(tmp_tmp_item_data == NULL){
            wrp_stderr_puts_("realloc error");
            close_tree(tmp_root_node);   
            return -1;
        }
        tmp_item_data = tmp_tmp_item_data;
        ft_tree_data->item_view_info.item_view_data_allocate_num = root_mem;
    }

    // 新しい根へ差し替え、古いツリーは解放する。
    close_tree(ft_tree_data->root_node);
    ft_tree_data->root_node = tmp_root_node;
    ft_tree_data->item_view_info.item_view_data = tmp_item_data;
    ft_tree_data->item_view_info.item_view_count_num = root_mem;

    // 直下項目を閉じた状態・階層0で並べる(表示位置は描画時に求める)。
    for(int i = 0;i < root_mem;i++){
        tmp_item_data[i].table_ptr = &tmp_root_node->c_table[i];
        tmp_item_data[i].is_open = false;
        tmp_item_data[i].layer = 0;
        tmp_item_data[i].screen_y = -1;
        tmp_item_data[i].screen_x = -1;
    }

    return 0;
}

//画面内のカーソル移動処理
void ft_screen_search_input_cur_move(struct editor_state *state,int diff){
    if(state == NULL){
        return;
    }

    ft_search_data *tmp_search_data = &state->file_tree_data.ft_search_data;


    if(diff < 0){
        //もしカーソル位置が0以下の場合、カーソルではなく、入力文字列の描画位置を左にずらす
        if(tmp_search_data->search_str_cur_idx <= 0){
            if(tmp_search_data->serch_str_draw_start_pos_ptr + diff > &tmp_search_data->serch_str[0]){
                tmp_search_data->serch_str_draw_start_pos_ptr += diff;
            }
        }
        else{
            if(tmp_search_data->search_str_cur_idx > (size_t)abs(diff)){
                tmp_search_data->search_str_cur_idx += diff;
            }
            else{
                tmp_search_data->search_str_cur_idx = 0;
            }
        }
    }

    else if(diff > 0){
        //もし、カーソル位置がファイルツリーの右終端にいたら、入力文字の描画位置を右にずらす
        if(tmp_search_data->search_str_cur_idx >= (size_t)state->file_tree_data.ft_box.w - 2){
            
            size_t str_len = wcslen(tmp_search_data->serch_str);
            if(tmp_search_data->serch_str_draw_start_pos_ptr < 
                tmp_search_data->serch_str + str_len){
                tmp_search_data->serch_str_draw_start_pos_ptr++;
            }
        }
        else{
            size_t wcs_len = wcslen(tmp_search_data->serch_str_draw_start_pos_ptr);
            if((size_t)wcswidth(tmp_search_data->serch_str_draw_start_pos_ptr,wcs_len) > tmp_search_data->search_str_cur_idx + diff){
                tmp_search_data->search_str_cur_idx += diff;
            }
            else{

            }
        }
    }
    return;
}