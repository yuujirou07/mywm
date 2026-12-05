#include<stdlib.h>
#include<string.h>
#include "editor_color.h"
#include"editor_log.h"
#include "editor_types.h"
#include "settings_screen.h"
#include "keyboard/builtin_key_binding.h"



settings_items_data *get_now_select_settings_item(settings_screen_data *screen_data);

// 設定画面の入力(選択移動・値入力・Tabでの復帰)を処理する。確定値は設定本体へ反映しない。
// 返り値: 入力モード外のqは1、それ以外0。
int handle_settings_screen_input(struct editor_state *state,wint_t ch,int input_result){
    settings_screen_data *screen_data = &state->settings_screen_data;

    // 値入力中は表に無い入力なので、ここで完結させる。
    if(screen_data->value_input_mode){
        if(ch == KEY_ENTER || ch == '\n' || ch == '\r'){
            screen_data->value_input_mode = false;
            my_cur_set(state,false);
        }
        else if(ch == KEY_BACKSPACE){
            if(screen_data->input_value_len > 0){
                screen_data->input_value[--screen_data->input_value_len] = WNUL_;
            }
        }
        else if(input_result == OK && iswprint(ch) &&
            screen_data->input_value_len < SETTINGS_INPUT_MAX_ - 1){

            screen_data->input_value[screen_data->input_value_len++] = ch;
            screen_data->input_value[screen_data->input_value_len] = WNUL_;
        }
        state->render_flags |= RENDER_SETTINGS;
        return 0;
    }

    // 項目キー(key_code)は項目ごとに動的に決まるため、表に置けない。
    if(input_result == OK && iswprint(ch)){
        for(int i = 0;i < screen_data->settings_item_data_num;i++){
            if(screen_data->item_data[i].key_code == ch){
                screen_data->value_input_mode = true;
                screen_data->input_value_len = 0;
                screen_data->input_value[0] = WNUL_;
                my_cur_set(state,true);
                state->render_flags |= RENDER_SETTINGS;
                int select_item_delta = i - screen_data->select_line;
                move_settings_select_line(screen_data,select_item_delta);
            }
        }
    }

    // 選択移動・復帰・確定・終了キーは組み込みの割り当て表が持つ。
    int key_result = key_input_event_handle(state->input_ctx, setting_screen_mode, ch);
    if(key_result >= 0){
        return key_result;
    }

    if(input_result == ERR)editor_error_screen(state,"key input error");
    return 0;
}

// 選択行をdeltaだけ動かす。端ではそのまま止める。
void move_settings_select_line(settings_screen_data *settings_screen_data,int delta){
    if(settings_screen_data == NULL)return;

    int line_limit = settings_screen_data->settings_item_data_num;
    if(line_limit <= 0)return;

    int next_line = settings_screen_data->select_line + delta;
    if(next_line < 0)next_line = 0;
    if(next_line >= line_limit)next_line = line_limit - 1;
    settings_screen_data->select_line = next_line;
}


// 項目配列の末尾へitem_dataを値コピーで追加する(文字列は複製せず所有権を移す)。
// 返り値: 成功0、確保失敗-1。
int add_settings_screen_item(settings_screen_data *settings_screen_data,settings_items_data item_data){
    if(settings_screen_data->item_data == NULL){
        settings_screen_data->settings_item_data_allocate_num = 16; 
        settings_screen_data->item_data = malloc(sizeof(settings_items_data) *
            settings_screen_data->settings_item_data_allocate_num);
        if(settings_screen_data->item_data == NULL){
            wrp_stderr_puts_("settings item data malloc error");
            return -1;
        }
    }
    if(settings_screen_data->settings_item_data_num >= settings_screen_data->settings_item_data_allocate_num){
        settings_items_data *tmp_item_data = realloc(settings_screen_data->item_data
            ,sizeof(settings_items_data) * (settings_screen_data->settings_item_data_num * 2));
        if(tmp_item_data == NULL){
            wrp_stderr_puts_("settings item data realloc error");
            return -1;
        }
        settings_screen_data->item_data = tmp_item_data;
        settings_screen_data->settings_item_data_allocate_num *= 2;
    }
    settings_screen_data->item_data[settings_screen_data->settings_item_data_num] = item_data;
    settings_screen_data->settings_item_data_num++;
    return 0;
}

// 選択中の設定項目への借用ポインタを返す。選択位置が不正なときの動作は未定義。
settings_items_data *get_now_select_settings_item(settings_screen_data *screen_data){
    return &screen_data->item_data[screen_data->select_line];
}

// 項目名nameの表示セル数を返す(最大255文字まで)。失敗なら-1。
// 枠の計算(このファイル)と描画(settings_screen_draw.c)の両方から使う。
int settings_item_name_width(const char *name){
    if(name == NULL)return -1;

    wchar_t wide_name[256];
    size_t converted = mbstowcs(wide_name,name,sizeof(wide_name)/sizeof(wide_name[0]) - 1);
    if(converted == (size_t)-1)return -1;
    wide_name[converted] = WNUL_;

    int width = wcswidth(wide_name,converted);
    return (width < 0) ? -1 : width;
}

// 設定画面の描画は settings_screen_draw.c が持つ。

// 項目名の幅・項目数・画面寸法から、中央寄せした設定画面の枠を決める(描画はしない)。
// 高さに収まらない項目は複数列に配置する。
void set_settings_screen_box(struct editor_state *state){
    if(state == NULL)return;
    settings_screen_data *st_scr_data = &state->settings_screen_data;

    //枠の上限。画面の端まで届かせず、上下左右に余白を残す。
    const int limit_w = state->scr.scr_size.x - state->scr.scr_size.x / SETTINGS_SCREEN_MARGIN_DIV_;
    const int limit_h = state->scr.scr_size.y - state->scr.scr_size.y / SETTINGS_SCREEN_MARGIN_DIV_;

    //一番長い項目名にキーと余白を足して、1列分の幅を決める。
    int name_width_max = 0;
    for(int i = 0;i < st_scr_data->settings_item_data_num;i++){
        int name_width = settings_item_name_width(st_scr_data->item_data[i].name);
        if(name_width > name_width_max)name_width_max = name_width;
    }
    int col_w = name_width_max + SETTINGS_ITEM_KEY_WIDTH_ + 5;
    if(col_w < SETTINGS_ITEM_COLUMN_MIN_WIDTH_)col_w = SETTINGS_ITEM_COLUMN_MIN_WIDTH_;
    if(col_w > SETTINGS_ITEM_COLUMN_MAX_WIDTH_)col_w = SETTINGS_ITEM_COLUMN_MAX_WIDTH_;

    //枠の内側に並べられる行数。上下の枠線の分を引く。
    int rows = limit_h - 2;
    if(rows < 1)rows = 1;

    //縦に収まらない分は列を増やして横へ送る。
    int col_count = (st_scr_data->settings_item_data_num + rows - 1) / rows;
    if(col_count < 1)col_count = 1;

    int box_w = col_w * col_count + 2;
    int box_h = st_scr_data->settings_item_data_num + 2;
    //項目が少なくても小さくなりすぎないよう、最小サイズまで広げる。
    if(box_w < SETTINGS_SCREEN_MIN_W_)box_w = SETTINGS_SCREEN_MIN_W_;
    if(box_h < SETTINGS_SCREEN_MIN_H_)box_h = SETTINGS_SCREEN_MIN_H_;
    if(box_w > limit_w)box_w = limit_w;
    if(box_h > limit_h)box_h = limit_h;

    //残った余白は左右と上下へ均等に割って中央へ寄せる。
    st_scr_data->box.pos = (struct pos){
        (state->scr.scr_size.x - box_w) / 2,
        (state->scr.scr_size.y - box_h) / 2
    };
    st_scr_data->box.w = box_w;
    st_scr_data->box.h = box_h;
}

// 設定項目の描画は settings_screen_draw.c が持つ。

