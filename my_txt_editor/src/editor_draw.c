#include "editor_draw.h"
#include <ncurses.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>



#include "editor.h"
#include"editor_color.h"
#include "editor_mouse.h"
#include "editor_types.h"


// 線の向きから描画範囲・移動量・罫線文字を求める。
// 返り値: 縦線か横線なら0、斜め線なら1。
static int line_draw_info(struct pos start_pos, struct pos end_pos,
                int *range, int *step_x, int *step_y, chtype *line_ch){
    if(start_pos.x == end_pos.x){
        *range = abs(start_pos.y - end_pos.y);
        *step_x = 0;
        *step_y = 1;
        *line_ch = ACS_VLINE;
        return 0;
    }
    if(start_pos.y == end_pos.y){
        *range = abs(start_pos.x - end_pos.x);
        *step_x = 1;
        *step_y = 0;
        *line_ch = ACS_HLINE;
        return 0;
    }
    return 1;
}

// start_posからstep方向へrangeセル分の罫線を描く。
static void draw_full_line(struct pos start_pos, int range, int step_x, int step_y, chtype line_ch){
    for(int i = 0; i < range; i++){
        move(start_pos.y + i * step_y, start_pos.x + i * step_x);
        addch(line_ch);
    }
}

// セルの罫線が壊れていれば描き直す。返り値: 正しかったら0、描き直したら1。
static int fix_line_cell(int y, int x, chtype line_ch){
    if(mvinch(y, x) == line_ch){
        return 0;
    }
    move(y, x);
    addch(line_ch);
    return 1;
}

// 両端から罫線を確かめ、壊れたセルだけ補修する。
static void fix_line_damage(struct pos start_pos, int range, int step_x, int step_y, chtype line_ch){
    int is_fixed_all = 0;

    for(int i = 0; i < range; i++){
        is_fixed_all += (fix_line_cell(
            start_pos.y + i * step_y,
            start_pos.x + i * step_x,
            line_ch
        ) == 0);

        is_fixed_all += (fix_line_cell(
            start_pos.y + (range - i) * step_y,
            start_pos.x + (range - i) * step_x,
            line_ch
        ) == 0);

        // 両端から見て正常なセルが2つ続いたら、内側は無事とみなして打ち切る。
        if(is_fixed_all >= 2){
            break;
        }
    }
}

// 論理行lineを編集領域内のwrite_y行目(write_area上端が0)へ描く。
void draw_editor_buffer_line(struct editor_state *state, int line, int write_y){
    int screen_y = state->write_area.y_start + write_y;
    //描画に使うのは可視幅だけ。バッファ側の容量とは無関係。
    int col_limit = editor_view_cols(state);
    if(screen_y < state->write_area.y_start || 
        screen_y >= state->write_area.y_end || col_limit <= 0){
        return;
    }

    mvhline(screen_y, state->write_area.x_start, ' ', col_limit);
    if(line < 0 || line >= editor_line_limit(state)) return;
    if(state->str.line[line] <= 0) return;

    // セルは画面位置に合わせて格納しているので、全角文字でずれないよう1セルずつ描く。
    wint_t *cells = editor_line_cells(state, line);
    if(cells == NULL){
        return;
    }

    int max_col = editor_line_len(state, line);
    if(max_col > col_limit) max_col = col_limit;

    for(int col = 0; col < max_col; col++){
        wint_t cell = cells[col];
        if(cell == 0){
            continue;
        }

        wchar_t ch = (wchar_t)cell;
        mvaddnwstr(screen_y, state->write_area.x_start + col, &ch, 1);
    }
}

// 表示開始行に対応する行番号を描く。端末カーソル位置は復元しない。
void draw_line_numbers(struct editor_state *state) {
    struct scr_data *scr_data = &state->scr;
    struct write_possible_area *area = &state->write_area;
    const int line_number_space = (area->x_start > 0) ? area->x_start - 1 : 0;

    for (int i = 0; i < area->h; i++) {
        //終端文字を入れるため+1する
        char num_str[LINE_NUMBER_SPACE_ + 1];

        const int size = ulitoa(num_str,LINE_NUMBER_SPACE_ + 1,(scr_data->scr_start_num + i) + 1);
        if(size != 0)continue;
        int draw_x = line_number_space - strlen(num_str);
        if(draw_x < 0){draw_x = 0;}
        mvhline(area->y_start + i,0, ' ', line_number_space);
        mvprintw(area->y_start + i, draw_x, "%s", num_str);
    }
}

// start_posからend_posへの水平・垂直罫線を、modeに応じて全描画または補修する。
// 終点は描かず、始点は左か上に置く。斜線は描かない。
void draw_line(struct pos start_pos,struct pos end_pos,enum line_mode mode){

    int range;
    int step_x;
    int step_y;
    chtype line_ch;

    if(line_draw_info(
        start_pos, end_pos,
        &range,
        &step_x,
        &step_y,
        &line_ch) != 0){
        return;
    }

    switch(mode){
        case all_draw_mode:
            draw_full_line(start_pos, range, step_x, step_y, line_ch);
            break;

        case fix_scr_line_damage:
            fix_line_damage(start_pos, range, step_x, step_y, line_ch);
            break;
    }
}

// セルの文字部分だけを返す(mvinch()の色・属性は除く)。何も無ければ空白。
static chtype box_existing_chr(int y, int x){
    return (chtype)(mvinch(y, x) & A_CHARTEXT);
}

// cornerに重なる既存罫線に合わせ、接続用のT字か元の角文字を返す。
static chtype box_joint_chr(chtype corner, chtype existing){
    if(existing == ACS_HLINE){
        //上側の角なら下へ、下側の角なら上へ伸びる
        if(corner == ACS_ULCORNER || corner == ACS_URCORNER)return ACS_TTEE;
        if(corner == ACS_LLCORNER || corner == ACS_LRCORNER)return ACS_BTEE;
        return corner;
    }
    if(existing == ACS_VLINE){
        //左側の角なら右へ、右側の角なら左へ伸びる
        if(corner == ACS_ULCORNER || corner == ACS_LLCORNER)return ACS_LTEE;
        if(corner == ACS_URCORNER || corner == ACS_LRCORNER)return ACS_RTEE;
        return corner;
    }
    return corner;
}

// boxの枠を描き、既存罫線に重なる角は接続用文字に置き換える。
// 幅・高さが0以下なら描かない。
void draw_box(struct box box){

    int x = box.pos.x;
    int y = box.pos.y;
    int w = box.w;
    int h = box.h;

    if(w <= 0 || h <= 0)return;
    

    struct pos top_left     = {x,     y};
    struct pos top_right    = {x + w - 1, y};
    struct pos bottom_left  = {x,         y + h - 1};
    struct pos bottom_right = {x + w - 1, y + h - 1};

    //角に重なる罫線は、線を引く前に読んでおく。
    chtype corner_ul = box_joint_chr(ACS_ULCORNER,box_existing_chr(y,         x));
    chtype corner_ur = box_joint_chr(ACS_URCORNER,box_existing_chr(y,         x + w - 1));
    chtype corner_ll = box_joint_chr(ACS_LLCORNER,box_existing_chr(y + h - 1, x));
    chtype corner_lr = box_joint_chr(ACS_LRCORNER,box_existing_chr(y + h - 1, x + w - 1));

    draw_line(top_left,    bottom_left, all_draw_mode);
    draw_line(top_right,   bottom_right, all_draw_mode);
    draw_line(top_left,    top_right, all_draw_mode);
    draw_line(bottom_left, bottom_right, all_draw_mode);

    mvaddch(y,         x,         corner_ul);
    mvaddch(y,         x + w - 1, corner_ur);
    mvaddch(y + h - 1, x,         corner_ll);
    mvaddch(y + h - 1, x + w - 1, corner_lr);

}

// キューの矩形を消去してから枠を順に描き、件数を0へ戻す。
static void flush_box_queue(struct box_queue *queue){

    for(int i = 0; i < queue->count; i++){
        clear_box_area(queue->box[i]);
        draw_box(queue->box[i]);
    }
    queue->count = 0;
}

// 次回更新で描く枠をキューへ追加する。満杯なら追加しない。
void request_draw_box(struct editor_state *state,struct box box){
    struct box_queue *queue = &state->draw_box_queue;

    if(queue->count >= DRAW_BOX_REQUEST_MAX_)return;
    queue->box[queue->count++] = box;
    state->render_flags |= RENDER_BOX;
}



// 表示開始行とカーソル行をnum行(正で下)動かし、着色位置もずらして再描画を要求する。
// 移動先が有効なときだけ更新し、桁は移動先の行へ丸める。
void editor_screen_move_line(syntax *syntax,struct editor_state *state,int num){
    int line_limit = SETTINGS_DATA[SETTINGS_ID_DEFAULT_LOAD_LINE_SIZE].ValueData.Value.int_value;
    int next_cursor_line = state->cursor.file_pos.y + num;
    int next_scr_start = state->scr.scr_start_num + num;
    if(line_limit <= 0 || next_cursor_line < 0 || next_cursor_line >= line_limit || next_scr_start < 0){
        return;
    }

    state->cursor.file_pos.y = next_cursor_line;
    state->cursor.file_pos.x = editor_cursor_col_boundary(state, next_cursor_line,
        state->cursor.file_pos.x);
    state->scr.scr_start_num = next_scr_start;

    // 表示がnum行ずれるので構文情報は逆向きにずらし、新しく見える端の1行だけ解析し直す。
    if(SETTINGS_DATA[SETTINGS_ID_BUILT_IN_SYNTAX].ValueData.Value.bool_value){
        scroll_syntax_pos_data(syntax,-num,state->write_area.h);
        int update_line = num > 0 ? state->write_area.h - 1 : 0;
        update_line_syntax_data(syntax, state,update_line);
    }

    state->render_flags |= RENDER_EDIT_SCREEN_BASE;
    state->render_flags |= RENDER_FILETREE;
    state->render_flags |= RENDER_FILETREE;
    state->render_flags |= RENDER_FILE_DATA;
}


// ステータスバー関連の描画は status_bar/status_bar_draw.c へ移した。
// ここでは宣言(editor.h)経由で呼ぶだけ。



// 登録済みの矩形を空白で消し、件数を0へ戻す。
void clear_box(struct clear_box_data *clear_box){
    for(int f = 0;f < clear_box->clear_box_counter;f++){
        struct box box = clear_box->clear_box[f];
        for(int i = box.pos.y;i < box.pos.y + box.h;i++){
            mvhline(i,box.pos.x,' ',box.w);
        }
    }
    clear_box->clear_box_counter = 0;
}

// フラグが立っているとき、予約済み矩形を消去する。
static void render_clear_box(unsigned int flags, struct editor_state *state){
    if(flags & RENDER_CLEAR_BOX){
        clear_box(&state->clear_box_data);
    }
}

// フラグが立っているとき、ステータスバーの区切り線を描く。
static void render_status_bar_line(unsigned int flags, struct editor_state *state){
    if(flags & RENDER_STATUS_BAR_LINE){
        draw_status_bar_line(state, *state->status_bar);
    }
}

// フラグが立っているとき、現在行表示を更新する。
static void render_line_status(unsigned int flags, struct editor_state *state, WINDOW *win){
    if(flags & RENDER_LINE_STATUS){
        draw_line_status(state, win);
    }
}

// フラグが立っているとき、設定画面と説明欄を描画する。
static void render_settings(unsigned int flags, struct editor_input_context *ctx,
                            struct editor_state *state){
    if(flags & RENDER_SETTINGS){
        bool is_cur_move = false;
        struct pos mouse_pos;
        draw_settings_screen(state);
        if(state->settings_screen_data.value_input_mode){
            draw_settings_search_box(state);
            getyx(ctx->win,mouse_pos.y,mouse_pos.x);
            is_cur_move = true;
        }
        draw_settings_explanation_box(ctx);
        if(is_cur_move)cur_pos_push(mouse_pos,state);
    }
}

// フラグが立っているとき、編集バッファを描画する。
static void render_file_data(unsigned int flags, struct editor_state *state){
    if(flags & RENDER_FILE_DATA){
        draw_file_data(state);
    }
}

// フラグが立っているとき、編集領域左の線を描画する。
static void render_line(unsigned int flags, struct editor_input_context *ctx){
    if(flags & RENDER_LINE){
        draw_line(ctx->edit_screen.line_start_pos,
                  ctx->edit_screen.line_end_pos, all_draw_mode);
    }
}

// フラグが立っているとき、ファイルブラウザの選択色を更新する。
static void render_select_dir_scene_color(unsigned int flags, struct editor_state *state){
    if(flags & RENDER_SELECT_DIR_SCENE_COLOR){
        fb_draw_select_scene_color(state,state->file_browse.dir_name_table_num,PAIR_SELECT_);
    }
}

// フラグが立っているとき、編集画面の枠と基本線を描画する。
static void render_edit_screen_base(unsigned int flags, struct editor_input_context *ctx,
                                    struct editor_state *state, WINDOW *win){
    if(flags & RENDER_EDIT_SCREEN_BASE){
        draw_edit_screen_base(state, win, ctx->edit_screen.line_start_pos,
                              ctx->edit_screen.line_end_pos);
    }
}

// フラグが立ち、ツリー表示中ならファイルツリーを描画する。
static void render_filetree(unsigned int flags, struct editor_state *state){
    if((flags & RENDER_FILETREE) && state->file_tree_data.is_show){
        draw_filetree(state,&state->file_tree_data);
    }
}

// フラグが立っているとき、ファイルブラウザを描画する。
static void render_file_browse(unsigned int flags, struct editor_input_context *ctx){
    if(flags & RENDER_FILE_BROWSE){
        fb_draw(ctx);
    }
}

// フラグが立っているとき、予約済みの枠を描画する。
static void render_box(unsigned int flags, struct editor_state *state){
    if(flags & RENDER_BOX){
        flush_box_queue(&state->draw_box_queue);
    }
}

// フラグが立っているとき、行ジャンプ入力欄を描画する。
static void render_line_jump(unsigned int flags, struct editor_state *state){
    if(flags & RENDER_LINE_JUMP){
        draw_line_jump(state);
    }
}

// フラグが立っているとき、新規ファイル作成ダイアログを描画する。
static void render_make_file(unsigned int flags, struct editor_input_context *ctx){
    if(flags & RENDER_MAKE_FILE){
        draw_make_file_dialog(ctx);
    }
}

// フラグが立っているとき、入力補完ウィンドウを描画する。
static void render_edit_complete_window(unsigned int flags, struct editor_input_context *ctx,
                                        struct editor_state *state){
    if(flags & RENDER_EDIT_COMPLETE_WINDOW){
        draw_editor_complete_word_box(&ctx->syntax_data, state);
        draw_edit_complete_world(state);
    }
}

// フラグが立ち、コマンド文字列があるとき、コマンド欄を描画する。
static void render_command_mode(unsigned int flags, struct editor_state *state){
    if((flags & RENDER_COMMAND_MODE) &&
       state->command_mode_data.command_str_data.command_str_len > 0){
        draw_command_str(state);
    }
}

// 単一の描画フラグに対応する描画処理を呼ぶ。未対応フラグなら-1を返す。
static int draw_flags_action(struct editor_input_context *ctx,enum render_flags flags){
    struct editor_state *state = ctx->state;

    switch(flags){
        case RENDER_LINE_STATUS:           render_line_status(flags,state,ctx->win); break;
        case RENDER_STATUS_BAR_LINE:       render_status_bar_line(flags,state); break;
        case RENDER_LINE:                  render_line(flags,ctx); break;
        case RENDER_SELECT_DIR_SCENE_COLOR:render_select_dir_scene_color(flags,state); break;
        case RENDER_EDIT_SCREEN_BASE:      render_edit_screen_base(flags,ctx,state,ctx->win); break;
        case RENDER_FILE_DATA:             render_file_data(flags,state); break;
        case RENDER_FILE_BROWSE:           render_file_browse(flags,ctx); break;
        case RENDER_BOX:                   render_box(flags,state); break;
        case RENDER_CLEAR_BOX:             render_clear_box(flags,state); break;
        case RENDER_LINE_JUMP:             render_line_jump(flags,state); break;
        case RENDER_MAKE_FILE:             render_make_file(flags,ctx); break;
        case RENDER_SETTINGS:              render_settings(flags,ctx,state); break;
        case RENDER_EDIT_COMPLETE_WINDOW:  render_edit_complete_window(flags,ctx,state); break;
        case RENDER_COMMAND_MODE:          render_command_mode(flags,state); break;
        case RENDER_FILETREE:              render_filetree(flags,state); break;
        case RENDER_NONE:
        case RENDER_ALL:
            return 0;
        default:
            return -1;
    }
    return 0;
}

// render_flagsの描画要求を順に処理し、予約済みカーソルを反映してフラグを戻す。
// RENDER_ALLは現在空処理。
void update_screen(struct editor_input_context *ctx){
    uint32_t flags = ctx->state->render_flags;
    struct editor_state *state = ctx->state;

    // refresh中に端末カーソルが途中位置で点滅しないよう、一度隠してから戻す。
    bool is_cur_hide = false;
    if(ctx->state->cursor.is_cur_show){
        my_cur_set(ctx->state,false);
        is_cur_hide = true;
        refresh();
    }
    

    if(!(flags & RENDER_ALL)){
        // 配列順が描画順。本文の後に枠やブラウザを描いて重ねる。
        static const enum render_flags render_order[] = {
            RENDER_CLEAR_BOX,
            RENDER_STATUS_BAR_LINE,
            RENDER_LINE_STATUS,
            RENDER_SETTINGS,
            RENDER_FILE_DATA,
            RENDER_LINE,
            RENDER_SELECT_DIR_SCENE_COLOR,
            RENDER_EDIT_SCREEN_BASE,
            RENDER_FILETREE,
            RENDER_FILE_BROWSE,
            RENDER_BOX,
            RENDER_LINE_JUMP,
            RENDER_MAKE_FILE,
            RENDER_EDIT_COMPLETE_WINDOW,
            RENDER_COMMAND_MODE,
        };

        for(size_t i = 0; i < sizeof(render_order) / sizeof(render_order[0]); i++){
            if(flags & render_order[i]){
                draw_flags_action(ctx,render_order[i]);
            }
        }
    }

    //内蔵ハイライトの描画更新
    screen_state scr_state = editor_get_screen_state(state);
    if(scr_state == edit_screen_mode || scr_state == filetree_screen_mode){
        if(SETTINGS_DATA[SETTINGS_ID_BUILT_IN_SYNTAX].ValueData.Value.bool_value){
            apply_syntax_color(state,ctx->syntax_data);
        }
        if(scr_state == edit_screen_mode){
            editor_push_cursor_screen_pos(state);
        }
    }

    set_cur_pos(state);
    ctx->state->render_flags = RENDER_NONE;

    
    if(is_cur_hide){
        my_cur_set(ctx->state,true);
    }


    refresh();
}





// 次回更新で消す矩形を要求配列へ追加する。満杯ならエラー画面へ遷移する。
void request_clear_box(struct editor_state *state, struct box box){
    if(state->clear_box_data.clear_box_counter >= box_retention_max_){
        editor_error_screen(state,"clear box over flow ");
        return;
    }
    int *counter = &state->clear_box_data.clear_box_counter;
    state->clear_box_data.clear_box[(*counter)++] = box; 
    state->render_flags |= RENDER_CLEAR_BOX;
}



// 消去対象の矩形を末尾へ追加する。返り値: 成功0、NULLか満杯なら-1。
int set_clear_box(struct clear_box_data *clear_box_data,struct box box){
    if(clear_box_data == NULL){
        return -1;
    }
    if((int)(sizeof(clear_box_data->clear_box)/sizeof(struct box)) <= clear_box_data->clear_box_counter){
        return -1;   
    }

    clear_box_data->clear_box[clear_box_data->clear_box_counter++] = box;
    return 0;
}





// 補完候補枠(編集領域内座標)を画面座標へ変換したコピーを返す。
struct box complete_box_screen(struct editor_state *state){
    struct box b = state->edit_input_complete_data.box;
    b.pos.x += state->write_area.x_start;
    b.pos.y += state->write_area.y_start;
    return b;
}

// 補完設定とカーソル位置から候補枠を配置して描く(枠は領域内座標で保存)。
// 返り値: 常に0。縦の余地が足りなければエラー画面へ遷移する。
int draw_editor_complete_word_box(syntax *syntax,struct editor_state *state){

    struct pos tmp_mouse_pos;
    state->edit_input_complete_data.show = true;
    struct pos tmp_pos = editor_cursor_write_area_pos(state);

    // 枠は入力ごとに動くため、先に旧枠を消し、隠れていた本文は後で描き直す。
    if(state->edit_input_complete_data.box.h > 0 && 
        state->edit_input_complete_data.box.w > 0){
        clear_box_area(complete_box_screen(state));
    }

    struct box old_box = {0};
    if(state->edit_input_complete_data.show_data.pos_mode == EDIT_COMP_TRACKING){
        old_box = state->edit_input_complete_data.box;
    }

    switch(state->edit_input_complete_data.show_data.pos_mode){
        case EDIT_COMP_TRACKING:
        case EDIT_COMP_UNKNOWN:
            tmp_mouse_pos = tmp_pos;
            tmp_mouse_pos.y += 1;
            break;

        case EDIT_COMP_FIXED_TOP_LEFT:
            tmp_mouse_pos = (struct pos){0,0};
            break;

        case EDIT_COMP_FIXED_TOP_RIGHT:
            tmp_mouse_pos = (struct pos){state->write_area.w,0};
            break;

        case EDIT_COMP_FIXED_BOTTOM_LEFT:
            tmp_mouse_pos = (struct pos){0,state->write_area.h};
            break;

        case EDIT_COMP_FIXED_BOTTOM_RIGH:
            tmp_mouse_pos = (struct pos){state->write_area.w,state->write_area.h};
            break;

        default:
            tmp_mouse_pos = tmp_pos;
            tmp_mouse_pos.y += 1;
    }


    struct box tmp_comp_box = (struct box){
        tmp_mouse_pos,
        state->edit_input_complete_data.show_data.size.x,
        state->edit_input_complete_data.show_data.size.y
    };

    /* 入力候補ウィンドウ画面内収束処理*/
    if(tmp_comp_box.pos.x < 0 ){
        tmp_comp_box.pos.x = 0;
    }

    else if(tmp_comp_box.pos.x + tmp_comp_box.w >= state->write_area.w){
        tmp_comp_box.pos.x = state->write_area.w - tmp_comp_box.w;
    }   

    // 下に収まらないときはカーソルの上側へ表示する。
    if(state->write_area.h - tmp_comp_box.pos.y < tmp_comp_box.h){
        if(tmp_comp_box.pos.y < tmp_comp_box.h){
            editor_error_screen(state,"youre screen is so small resize bigger");
            return 0;
        }
        tmp_comp_box.pos.y = tmp_pos.y - tmp_comp_box.h;
    }
    state->edit_input_complete_data.box = tmp_comp_box;

    //補完ウィンドウ移動後の下の文字の再描画(未表示なら旧枠はw,hが0)
    if(old_box.w > 0 && old_box.h > 0){
        redraw_write_area_line_str(state,old_box.pos.y,old_box.h);
        if(SETTINGS_DATA[SETTINGS_ID_BUILT_IN_SYNTAX].ValueData.Value.bool_value){
            set_syntax_color_line(syntax, state,old_box.pos.y,old_box.h);
        }
    }
    clear_box_area(complete_box_screen(state));
    draw_box(complete_box_screen(state));
    state->render_flags |= RENDER_BOX;
    return 0;
}


// boxの範囲を空白で消す。返り値: 幅・高さが2以下なら-1、それ以外0。
int clear_box_area(struct box b){
    if(b.h <= 2 || b.w <= 2)return -1;
    attr_t clear_attr = COLOR_PAIR(PAIR_TEXT_);
    for(int i = 0;i < b.h;i++){
        mvhline(
            b.pos.y + i,
            b.pos.x,L' '|clear_attr,
            b.w 
        );
    }
    return 0;
}


// 補完候補を候補枠の大きさに合わせて描く。候補が無ければ描かない。返り値: 常に0。
int draw_edit_complete_world(struct editor_state *state){
    complete_world_data *cmp_data = &state->edit_input_complete_data.word_data;
    struct box tmp_cmp_box = complete_box_screen(state);

    if(state->edit_input_complete_data.word_data.world_num <= 0)return 0;
    
    for(int i = 0;i < state->edit_input_complete_data.box.h - 2;i++){
        if(cmp_data->world[i][0] == WNUL_){
            continue;
        }
        mvaddnwstr(
            tmp_cmp_box.pos.y + i,
            tmp_cmp_box.pos.x + 1,
            cmp_data->world[i],
            tmp_cmp_box.w - 2
        );
    }
    return 0;
}

// 編集領域のline行目からsize行分を再描画する(sizeは領域の高さで切り詰める)。
// 返り値: 成功0、未オープンか範囲外なら-1。
int redraw_write_area_line_str(struct editor_state *state,uint16_t line,uint16_t size){

    if(line > state->write_area.h){
        return -1;
    }

    size = (size > state->write_area.h - line)?state->write_area.h - line:size;
    for(int i = 0;i < size;i++){
        //行の範囲外はdraw_editor_buffer_line()が空行として扱う
        draw_editor_buffer_line(
            state,
            state->scr.scr_start_num + line + i,
            line + i
        );
        
    }
    return 0;
}


// 標準画面の背景を色ペアcolorにする。返り値: 成功0、colorが範囲外なら-1。
int set_editor_background_color(short color){
    if(color >= COLOR_PAIRS)return -1;
    bkgd(COLOR_PAIR(color));
    return 0;
}

// 画面全体の背景描画(未実装、stateの検証のみ)。返り値: NULLなら-1、それ以外0。

struct pos get_screen_cursor_pos(struct editor_state *state){
    return state->cursor.screen_pos;
}

struct pos editor_cursor_screen_pos(struct editor_state *state){
    state->cursor.screen_pos.x = state->write_area.x_start + state->cursor.file_pos.x;
    state->cursor.screen_pos.y = state->write_area.y_start + 
        (state->cursor.file_pos.y - state->scr.scr_start_num);
    return state->cursor.screen_pos;
}

struct pos editor_cursor_write_area_pos(struct editor_state *state){
    return (struct pos){state->cursor.file_pos.x,state->cursor.file_pos.y - state->scr.scr_start_num};
}

int editor_cursor_is_visible(struct editor_state *state){
    struct pos pos = editor_cursor_screen_pos(state);
    return (pos.y >= state->write_area.y_start && pos.y < state->write_area.y_end) ? 0 : 1;
}

int draw_screen_back_ground(struct editor_state *state){
    if(state == NULL){
        return - 1;
    }






    return 0;
}
