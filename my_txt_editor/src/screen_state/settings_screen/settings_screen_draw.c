// 設定画面(setting_screen_mode)の描画。入力処理と枠の計算は editor_settings_screen.c が持つ。

#include <string.h>

#include "editor.h"
#include "editor_draw.h"
#include "editor_color.h"
#include "settings_screen.h"

static void draw_explanation_str(const char *str,struct box box);

// 枠の上辺中央へタイトルを重ねる(draw_boxの後に呼ぶ)。収まらなければ描かない。
static void draw_settings_title(struct box box){
    const char *title = " Settings ";
    int title_len = (int)strlen(title);
    if(box.w < title_len + 2)return;

    int title_x = box.pos.x + (box.w - title_len) / 2;
    attr_t accent_attr = COLOR_PAIR(PAIR_ACCENT_) | A_BOLD;
    attron(accent_attr);
    mvaddstr(box.pos.y,title_x,title);
    attroff(accent_attr);
}

// 設定項目を枠内に複数列で描き、項目名とキーを左右に揃えて選択項目を強調する。
void draw_settings_screen(struct editor_state *state){
    settings_screen_data st_scr_data = state->settings_screen_data;

    draw_box(st_scr_data.box);
    draw_settings_title(st_scr_data.box);

    int item_num = st_scr_data.settings_item_data_num;
    int inner_w = st_scr_data.box.w - 2;
    //内側に並べられるのは上下の枠線を除いた分だけ。
    int inner_h = st_scr_data.box.h - 2;
    if(item_num <= 0 || inner_w <= 0 || inner_h <= 0)return;

    //1列に入りきらない分を次の列へ回す。端数は最終列に入る。
    int col_count = (item_num + inner_h - 1) / inner_h;
    //狭い枠で列を増やしすぎると1列が潰れるため、最小幅で頭打ちにする。
    int col_count_max = inner_w / SETTINGS_ITEM_COLUMN_MIN_WIDTH_;
    if(col_count > col_count_max)col_count = col_count_max;
    if(col_count < 1)col_count = 1;

    //余りは切り捨てる。はみ出した分は使わないだけで、枠線へは被らない。
    int col_w = inner_w / col_count;
    //枠が広いときはキーが右端まで離れてしまうため、列幅に上限を設ける。
    if(col_w > SETTINGS_ITEM_COLUMN_MAX_WIDTH_)col_w = SETTINGS_ITEM_COLUMN_MAX_WIDTH_;
    //使わなくなった幅は左右へ均等に割って、項目の並びを中央へ寄せる。
    int items_pos_x = st_scr_data.box.pos.x + 1 + (inner_w - col_w * col_count) / 2;

    //列の外側に前回の描画が残らないよう、内側を一度消してから並べる。
    for(int y = 0; y < inner_h;y++){
        mvhline(st_scr_data.box.pos.y + y + 1,st_scr_data.box.pos.x + 1,' ',inner_w);
    }

    for(int c = 0; c < col_count;c++){
        //列の左端。マーカーはこの位置、名前はその2つ右に置く。
        const int col_pos_x = items_pos_x + c * col_w;
        const int mark_pos_x = col_pos_x;
        const int item_pos_x = col_pos_x + 2;
        //キーは列の右端から桁数と余白1つ分だけ内側へ寄せる。
        int key_pos_x = col_pos_x + col_w - 1 - SETTINGS_ITEM_KEY_WIDTH_ - 1;

        for(int i = 0; i < inner_h;i++){
            int item_index = c * inner_h + i;
            if(item_index >= item_num)break;

            settings_items_data item = st_scr_data.item_data[item_index];
            int scr_pos_y = st_scr_data.box.pos.y + i + 1;
            bool is_select = (item_index == st_scr_data.select_line);

            if(is_select){
                mvaddnwstr(scr_pos_y,mark_pos_x,L"\u276F",1);
            }

            attron(A_BOLD);
            my_mvaddstr((struct pos){item_pos_x,scr_pos_y},(char *)item.name);
            attroff(A_BOLD);

            //名前の後ろからキーの手前まで空白で埋める。
            int name_width = settings_item_name_width(item.name);
            if(name_width < 0)name_width = 0;
            for(int blank = item_pos_x + name_width;blank < key_pos_x;blank++){
                mvaddch(scr_pos_y,blank,' ');
            }

            wchar_t key_code[SETTINGS_ITEM_KEY_WIDTH_ + 1] =
                {L'[',(wchar_t)item.key_code,L']',WNUL_};
            attr_t accent_attr = COLOR_PAIR(PAIR_ACCENT_) | A_BOLD;
            attron(accent_attr);
            mvaddnwstr(scr_pos_y,key_pos_x,key_code,SETTINGS_ITEM_KEY_WIDTH_);
            attroff(accent_attr);

            //反転は最後に重ねる。名前とキーの色より選択表示を優先する。
            if(is_select){
                mvchgat(scr_pos_y,col_pos_x,col_w,A_NORMAL,PAIR_SELECT_,NULL);
            }
        }
    }
}

// 選択項目の型名と入力中の値を設定画面上部へ描く。返り値: 成功0、配置できなければ-1。
int draw_settings_search_box(struct editor_state *state){

    settings_screen_data st_scr_data = state->settings_screen_data;

    if(st_scr_data.box.pos.y <= 0){
        return -1;
    }

    struct pos search_box_pos = (struct pos){st_scr_data.box.pos.x,st_scr_data.box.pos.y - 3};
    struct box search_box = {search_box_pos,st_scr_data.box.w,3};
    draw_box(search_box);
    int input_w = search_box.w - 2;
    if(input_w <= 0){
        return -1;
    }

    mvhline(search_box.pos.y + 1,search_box.pos.x + 1,' ',input_w);

    settinge_value_type value_type = st_scr_data.item_data[st_scr_data.select_line].value_type;
    wchar_t value_type_str[32];
    switch(value_type){
        case VALUE_TYPE_BOOL:
            wcscpy(value_type_str,L"BOOL:");
            break;
        case VALUE_TYPE_INT:
            wcscpy(value_type_str,L"INT:");
            break;
        case VALUE_TYPE_STR:
            wcscpy(value_type_str,L"STR:");
            break;
        case VALUE_TYPE_UNKNOWN:
            wcscpy(value_type_str,L"UNKNOWN:");
            break;
    }

    int input_start = st_scr_data.input_value_len - input_w;
    if(input_start < 0)input_start = 0;
    const int value_type_str_len = wcslen(value_type_str);
    mvaddwstr(search_box.pos.y + 1,search_box.pos.x + 1,value_type_str);

    if(st_scr_data.input_value_len > input_start){
        mvaddnwstr(
            search_box.pos.y + 1,
            search_box.pos.x + 1 + value_type_str_len,
            &st_scr_data.input_value[input_start],
            input_w
        );
    }
    return 0;
}

// 選択中の項目の説明枠を設定画面の右側へ描く。幅か説明文が無ければ描かない。
void draw_settings_explanation_box(struct editor_input_context *ctx){
    struct editor_state *state = ctx->state;
    settings_screen_data st_scr_data = state->settings_screen_data;

    int set_mouse_pos_x;
    int set_mouse_pos_y;
    getyx(ctx->win,set_mouse_pos_y,set_mouse_pos_x);

    bool is_cur_showed = false;
    if(state->cursor.is_cur_show){
        my_cur_set(state,false);
        is_cur_showed = true;
    }
    int x;
    int y;
    getmaxyx(ctx->win,y,x);

    int explanation_box_pos_x = st_scr_data.box.pos.x + st_scr_data.box.w;
    int explanation_box_max_w = x - explanation_box_pos_x;
    if(explanation_box_max_w < SETTINGS_EXPLATAION_BOX_MIN_W_)return;
    

    struct pos explanation_pos = {explanation_box_pos_x,st_scr_data.box.pos.y};
    size_t explanation_str_len = strlen(st_scr_data.item_data[st_scr_data.select_line].explanation);
    if(explanation_str_len <= 0)return;
    //説明ウィンドウの座標から画面下までのセル数
    int explanation_box_max_h = (y - st_scr_data.box.pos.y);
    // 最小幅で説明文を折り返したときの必要行数。これを満たす最小の枠を下で探す。
    int explanation_str_h = (explanation_str_len/(SETTINGS_EXPLATAION_BOX_MIN_W_ - 2)) + 1;
    
    int area_w = 0;
    int area_h = 0;
    for(int w = SETTINGS_EXPLATAION_BOX_MIN_W_;w < explanation_box_max_w;w++){
        for(int h = st_scr_data.box.h; h < explanation_box_max_h;h++){
            int explanation_box_area = w * h;
            if(explanation_box_area < explanation_str_h){
                continue;
            }
            area_w = w;
            area_h = h;
            break;
        }
        if(area_h != 0)break;
    }

    struct box explanation_box = {explanation_pos,area_w,area_h};
    draw_box(explanation_box);
    draw_explanation_str(st_scr_data.item_data[st_scr_data.select_line].explanation,
        explanation_box);
    move(set_mouse_pos_y,set_mouse_pos_x);
    if(is_cur_showed)my_cur_set(state,true);
}

// 説明文をboxの内側幅で分割し、上から順に描く。
static void draw_explanation_str(const char *str,struct box box){
    if(str == NULL || box.w <= 2 || box.h <= 0){
        return;
    }

    const int str_line_len = box.w - 2;
    const int str_len  = strlen(str);
    const int str_start_pos_x = box.pos.x + 1; 

    int str_offset = 0;
    for(int h = 0;h < box.h - 2 ;h++){
        if( h * str_line_len >= str_len){
            return;
        }
        mvaddnstr(box.pos.y + h + 1,str_start_pos_x,&str[str_offset],str_line_len);
        str_offset += str_line_len;
    }

    return;
}
