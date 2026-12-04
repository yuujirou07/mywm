#include <stdlib.h>
#include <string.h>
#include "editor_func.h"
#include "editor_screen.h"
#include "editor_types.h"
#include "lsp_src/lsp_settings.h"

static void editor_mouse_click_event(struct editor_state *state,MEVENT *mev);

// 編集画面のキー入力を処理する。返り値: 続けるなら0、qで終了するなら1。
int handle_edit_screen_input(struct editor_input_context *ctx, int input_result, wint_t ch){
    struct editor_state *state = ctx->state;
    WINDOW *win = ctx->win;

    if(state->file_data.now_open_path_name[0] != NUL_ && state->settings_data.show_status_bar){
        state->render_flags |= RENDER_EDIT_SCREEN_BASE;
        state->render_flags |= RENDER_FILETREE;
    }

    // 組み込みの割り当て表にあるキー(ショートカット・矢印・確定・マウス)は表へ任せる。
    // 表に無い入力(印刷可能文字)だけ、下の既定経路で処理する。
    int key_result = key_input_event_handle(ctx, edit_screen_mode, (wchar_t)ch);
    if(key_result >= 0){
        return key_result;
    }
    
    if (input_result == KEY_CODE_YES && ch == KEY_BACKSPACE && state->cursor.is_cur_show) {
        reduce_edit_comp_candidacy_part_data(state);
        handle_backspace(&ctx->syntax_data, state);
        if(state->settings_data.lsp.lsp_use){
            send_lsp_did_change(ctx);
        }
        if(state->settings_data.built_in_syntax){
            set_syntax_data(&ctx->syntax_data,state);
        }
        return 0;
    }
    else if(ch == CTRL_('h')){
        editor_set_screen_state(state, line_jump_mode);
        reset_jump_mode(state);
        state->render_flags |= RENDER_LINE_JUMP;
        return 0;
    }
    else if (ch == CTRL_('f')) {
        my_cur_set(state,false);
        editor_set_screen_state(state, file_browse_screen_mode);
        state->render_flags |= RENDER_FILE_BROWSE;
        return 0;
    }
    else if(ch == CTRL_('s')){
        file_save_motion(ctx);
        return 0;
    }
    else if(ch == CTRL_('n')){
        editor_set_screen_state(state,filetree_screen_mode);
        // 編集領域をツリーの幅だけ右へ寄せる。
        int x;
        int y;
        getmaxyx(win, y, x);
        struct box tmp_ft_box = 
            {(struct pos){0,0},x / FILETREE_WIDTH_DIV_,y};
        show_filetree(ctx,tmp_ft_box);
        my_cur_set(state,false);
    }
    else if(ch == CTRL_('u')){
        editor_set_screen_state(state,editor_command_mode);
        cursor_set_command_mode_position(state);
        return 0;
    }
    //デバッグ用
    else if(ch == CTRL_(' ')){
       struct lsp_process *lsp = lsp_get_active(ctx);
       if(lsp != NULL){
           lsp_send_completion(lsp->to_server_fd,state);
       }
    }
    if (ch == KEY_MOUSE) {
        handle_mouse(ctx, 0);
        state->render_flags |= RENDER_LINE;

        return 0;
    }
    if (state->cursor.is_cur_show) {
        
        if (ch == KEY_ENTER || ch == '\n' || ch == '\r') {
            if(state->settings_data.built_in_syntax){
                syntax *tmp_syntax = &ctx->syntax_data;
                apply_completion_to_editor(tmp_syntax,state);
            }
        } else if (ch == '\t') {
            init_edit_comt_candidacy_part_data(state);
            handle_tab(win, state);
        } else if (ch == KEY_LEFT || ch == KEY_RIGHT || ch == KEY_UP || ch == KEY_DOWN){
            handle_input_allow(&ctx->syntax_data, state,ch);
        //通常可視文字入力
        } else if (input_result == OK && iswprint((wint_t)ch)) {
            //デバッグ用
            if (ch == 'q') {
                return 1;

            }
            handle_char_input(win, (wchar_t)ch, state);
            if(state->settings_data.lsp.lsp_use){
                send_lsp_did_change(ctx);
            }
        }
        //struct pos write_area_pos = editor_cursor_write_area_pos(state);
        if(state->settings_data.built_in_syntax){
            set_syntax_data(&ctx->syntax_data,state);
        }
        state->render_flags |= RENDER_LINE_STATUS;
    } 
    else {
        if (input_result == OK && iswprint((wint_t)ch)) {
            // カーソル非表示中は、論理行を見える位置へ戻してから入力する。
            if(editor_line_limit(state) == 0){
                return 0;
            }
            move_view_to_line(state, state->cursor.file_pos.y, state->cursor.file_pos.x);
            my_cur_set(state,true);

            handle_char_input(win, (wchar_t)ch, state);
            if(state->settings_data.lsp.lsp_use){
                send_lsp_did_change(ctx);
            }
            if(state->settings_data.built_in_syntax){
                set_syntax_data(&ctx->syntax_data,state);
            }
            state->render_flags |= RENDER_LINE_STATUS;
        }
        if (ch == KEY_LEFT || ch == KEY_RIGHT || ch == KEY_UP || ch == KEY_DOWN){
            // nは現在の論理行。move_view_to_line()がstateを書き換える前に保持する。
            int n = editor_cursor_logical_line_pos(state);
            my_cur_set(state,true);
            move_view_to_line(state, n - 1, 0);

            if(state->settings_data.built_in_syntax){
                set_syntax_data(&ctx->syntax_data,state);
            }
            
            if(state->settings_data.auto_complete_settings_data.auto_complete_enabled){
                state->edit_input_complete_data.show = true;
                state->render_flags |= RENDER_FILE_DATA;
            }
        }
    }
    if(ch == 'q') {
        return 1;
    }

    return 0;
}

// 編集バッファ全体をUTF-8化してLSPへ変更通知を送る。
// 送信成功時の文字列はstateが保持し、失敗時はここで解放する。
void send_lsp_did_change(struct editor_input_context *ctx){


    struct editor_state *state = ctx->state;
    struct lsp_process *lsp = lsp_get_active(ctx);
    char uri[(PATH_MAX * 3) + sizeof("file://")];
    char *text;
    int next_version;

    if(!state->settings_data.lsp.lsp_use || lsp == NULL ||
       !lsp->initialized || lsp->to_server_fd < 0 ||
       lsp->update_data.file_update_counter < 1 ||
       strcmp(lsp->update_data.path_name, state->file_data.now_open_path_name) != 0 ||
       lsp_path_to_file_uri(uri, sizeof(uri), state->file_data.now_open_path_name) == -1){
        return;
    }

    // 危険: 入力ごとに全文をUTF-8化して同期送信するため、重いと入力が長時間止まる。
    text = editor_buffer_to_utf8(state);
    if(text == NULL){
        return;
    }

    next_version = lsp->update_data.file_update_counter + 1;
    if(lsp_send_did_change(lsp->to_server_fd, uri, next_version, text) == 0){
        lsp->update_data.file_update_counter = next_version;
        free(state->str.chr_file_all_str_data);
        state->str.chr_file_all_str_data = text;
        return;
    }

    free(text);
}


// state->status_barへboxを値コピーする。範囲検査・再描画要求はしない。返り値: 常に0。
int set_status_bar_size(struct editor_state *state,struct box box){
    *state->status_bar = box;
    return 0;
}


// ワイド文字列strをカーソル位置から1文字ずつ入力する。返り値: 空文字列なら-1、それ以外0。
int editor_input_str(struct editor_state *state,wchar_t *str){
    int str_len = wcslen(str);
    if(str_len <= 0)return -1;
    for(int i = 0;i < str_len;i++){
        handle_char_input(stdscr,str[i],state);
    }
    return 0;
}

// 行番号と、有効な区切り線・ステータスバーを描く。start_pos/end_posは区切り線の端点。
void draw_edit_screen_base(struct editor_state *state,WINDOW *win,struct pos start_pos,struct pos end_pos){
    draw_line_numbers(state);
    if(state->settings_data.draw_split_line){
        draw_line(start_pos,end_pos, all_draw_mode);
    }
    if(state->settings_data.show_status_bar){
        // draw_status_bar_path()は行を丸ごと塗り直すため、行ステータスより先に描く。
        draw_status_bar_line(state,*state->status_bar);
        draw_status_bar_path(state);
        draw_line_status(state,win);
    }
}

// 読み込んだファイル内容のうち、画面に見える範囲を描く。
void draw_file_data(struct editor_state *state){
    for(int i = 0; i < state->write_area.h; i++){
        int line = state->scr.scr_start_num + i;
        draw_editor_buffer_line(state, line, i);
    }
}

// 表示開始行がmoved行(正で下)動いた分だけ構文情報をずらし、新しく見える行を解析し直す。
static void sync_syntax_after_scroll(syntax *syntax,struct editor_state *state,int moved){
    if(!state->settings_data.built_in_syntax || moved == 0)return;

    const int h = state->write_area.h;
    int amount = moved > 0 ? moved : -moved;
    // 構文情報は画面相対行で持つ。下へ動くと既存分は上(負)へ、上へ動くと下(正)へずれる。
    scroll_syntax_pos_data(syntax,-moved,h);

    // 下へ動けば最下行側、上へ動けば最上行側のamount行が新しく見える。
    if(amount > h)amount = h;
    int first_line = moved > 0 ? h - amount : 0;
    for(int line = first_line;line < first_line + amount;line++){
        update_line_syntax_data(syntax, state,line);
    }
}

// ホイール1回分と、溜まった同方向のホイール入力をまとめてスクロールする。
// 別種の入力は押し戻して抜け、nodelayは必ず元へ戻す。
static void scroll_editor_by_wheel(syntax *syntax,struct editor_state *state,bool scroll_up){
    const mmask_t same_dir_ev = scroll_up
        ? (BUTTON4_PRESSED | BUTTON4_CLICKED)
        : (BUTTON5_PRESSED | BUTTON5_CLICKED);
    const int sensitivity = state->settings_data.editor_scroll_sensitivity;
    wint_t chr;
    MEVENT tmp_msev;

    // 溜まったスクロール入力を、一時的にノンブロッキングにして消化する。
    nodelay(stdscr,true);
    do{
        const int before_scr_start_num = state->scr.scr_start_num;
        editor_scroll_logical_line(state,scroll_up ? -sensitivity : sensitivity);
        sync_syntax_after_scroll(syntax, state,state->scr.scr_start_num - before_scr_start_num);

        if(get_wch(&chr) == ERR){
            break;
        }
        if(chr == KEY_MOUSE){
            // 同方向のホイールなら続けて消化し、それ以外のマウス入力は戻して終了する。
            if(getmouse(&tmp_msev) == OK && !(tmp_msev.bstate & same_dir_ev)){
                ungetmouse(&tmp_msev);
                break;
            }
        }
        else{
            unget_wch(chr);
            break;
        }
    }while(1);
    nodelay(stdscr,false);
}

// 編集画面でのマウスクリックを処理する(クリック位置へのカーソル移動など)。
static void editor_mouse_click_event(struct editor_state *state,MEVENT *mev){
    

    const int x = mev->x;
    const int y = mev->y;
    
    const struct box tmp_write_area_box = 
        {(struct pos){
            state->write_area.x_start,
            state->write_area.y_start
        },
            state->write_area.w,
            state->write_area.h
        };
    if(box_contains_point(tmp_write_area_box,(struct pos){x,y}) == 0){
        struct pos write_area_pos;
        write_area_pos.y = y - state->write_area.y_start;
        write_area_pos.x = x - state->write_area.x_start;
        int line_num = state->scr.scr_start_num + write_area_pos.y;
        if(state->file_data.description_line_end < line_num){
            line_num = *state->str.line;
        }
        editor_set_cursor(state,line_num,write_area_pos.x);
    }
    return;
}


// 取得済みマウスイベントでスクロール・本文クリック・ツリーへの移行を処理する。
void editor_screen_mouse_event(struct editor_input_context *ctx){
    MEVENT *event = &ctx->mouse_event;
    struct editor_state *state = ctx->state;

    // ファイルツリー内でスクロールやクリックをしたら、ツリーにフォーカスを移す。
    if(state->file_tree_data.is_show){
        if(box_contains_point(
            state->file_tree_data.ft_box,
            (struct pos){event->x,event->y}) == 0){
            editor_set_screen_state(state,filetree_screen_mode);
            my_cur_set(state,false);
            return;
        }
    }

    //ホイールの向き(上下)ごとのイベントマスク
    const mmask_t button5_ev = BUTTON5_CLICKED | BUTTON5_PRESSED;
    const mmask_t button4_ev = BUTTON4_CLICKED | BUTTON4_PRESSED;

    //ホイールスクロール処理(上下共通)。上下同時に立っている場合は上を優先する。
    if(event->bstate & (button5_ev | button4_ev)){
        scroll_editor_by_wheel(&ctx->syntax_data, state,(event->bstate & button4_ev) != 0);
    }

    if(event->bstate &
       (BUTTON1_PRESSED |
        BUTTON1_CLICKED  | 
        BUTTON1_DOUBLE_CLICKED)){
        editor_mouse_click_event(state,event);
    }
    else{
        return;
    }

    // カーソル行が編集領域から出たら隠す。戻ってきたらまた出す。
    my_cur_set(state,editor_cursor_is_visible(state) == 0);
}

// カーソル左の1文字をセル幅ごと削除する。行頭なら前行へ結合して結合位置へ移る。
void handle_backspace(syntax *syntax,struct editor_state *state) {
    int line = state->cursor.file_pos.y;
    if(line < 0 || line >= editor_line_limit(state)){
        return;
    }
    state->cursor.file_pos.x = editor_cursor_col_boundary(state, line,
        state->cursor.file_pos.x);

    if (state->cursor.file_pos.x > 0) {
        // 行内の1文字削除。列容量が要るのはこちらの経路だけ。
        int col_limit = editor_col_limit(state, line);
        if(col_limit <= 0){
            return;
        }
        int del_pos = editor_previous_char_col(state, line, state->cursor.file_pos.x);
        if(del_pos < 0 || del_pos >= col_limit || del_pos >= state->str.line[line]){
            return;
        }
        wint_t *cells = editor_line_cells(state, line);
        if(cells == NULL){
            return;
        }
        int old_len = editor_line_len(state, line);
        int char_width = wcwidth((wchar_t)cells[del_pos]);
        if(char_width < 1){
            char_width = 1;
        }
        if(del_pos + char_width > old_len){
            char_width = old_len - del_pos;
        }
        int new_len = old_len - char_width;
        state->str.line[line] = new_len;

        //画面外にある桁も含めて行末まで詰める
        int move_count = old_len - del_pos - char_width;
        if (move_count > 0)
            memmove(&cells[del_pos], &cells[del_pos + char_width],
                    move_count * sizeof(wint_t));

        memset(&cells[new_len], 0, char_width * sizeof(wint_t));
        state->cursor.file_pos.x = del_pos;


    } else if (line > 0) {
        // 結合後のカーソル位置として、上の行の元の長さを結合前に控える。
        int join_col = editor_line_len(state, line - 1);

        if(remove_line_join_str_data(state,line) < 0){
            return;
        }

        // 移動先の行が画面内に残るなら行だけ動かし、画面先頭より上へ出るならスクロールする。
        if(line > state->scr.scr_start_num){
            editor_move_cursor_line(state, -1);
            state->render_flags |= RENDER_LINE_STATUS;
        }
        else{
            //関数内でcursor.file_pos.yの値も変更される
            editor_screen_move_line(syntax, state,-1);
        }
        //どちらの経路も桁は触らないため、ここで結合位置へ寄せる
        state->cursor.file_pos.x = editor_clamp_col(state, state->cursor.file_pos.y, join_col);
        state->render_flags |= RENDER_EDIT_SCREEN_BASE;
        state->render_flags |= RENDER_FILETREE;
        state->render_flags |= RENDER_FILETREE;
    }
    state->render_flags |= RENDER_FILE_DATA;
}

// カーソル位置で行を分割して右側を新しい行へ移し、カーソルを次の行頭へ進める。
void handle_newline(syntax *syntax,struct editor_state *state) {
    int line = state->cursor.file_pos.y;
    if(line < 0 || line >= editor_line_limit(state)){
        return;
    }

    // 分割位置は現在のカーソル桁で決まるため、カーソルを動かす前に呼ぶ。
    // 行スロットの伸長も行うので、editor_line_limit()が広がる可能性がある。
    if(make_new_line_space(state, line) < 0){
        return;
    }

    // 次の行が編集領域の中に収まるならカーソル行だけ進め、下端なら画面をスクロールする。
    if (line - state->scr.scr_start_num + 1 < state->write_area.h){
        editor_move_cursor_line(state, 1);
    }
    else{
        // editor_screen_move_line()がcursor.file_pos.yの+1も行うため、ここでは動かさない
        editor_screen_move_line(syntax, state,1);
    }
    state->cursor.file_pos.x = 0;

    if(state->cursor.file_pos.y >= state->file_data.description_line_end){
        //行カウントは0から始まるので1足す
        state->file_data.description_line_end = state->cursor.file_pos.y + 1;
    }
    state->render_flags |= RENDER_EDIT_SCREEN_BASE;
    state->render_flags |= RENDER_FILETREE;
    state->render_flags |= RENDER_FILETREE;
    state->render_flags |= RENDER_FILE_DATA;
}

// カーソル位置へindent_range個の空白をhandle_char_input経由で挿入する。
void handle_tab(WINDOW *win, struct editor_state *state) {
    int line = state->cursor.file_pos.y;
    if(line < 0 || line >= editor_line_limit(state)){
        return;
    }

    for(int i = 0; i < state->settings_data.indent_range; i++){
        handle_char_input(win, L' ', state);
    }
}

// カーソル位置へchを挿入し、後続セル・行長・カーソル・補完状態を更新する。winは未使用。
// 行が無効・表示幅不足・確保失敗なら挿入しない。全角の継続セルは0にする。
void handle_char_input(WINDOW *win, wchar_t ch, struct editor_state *state){
    (void)win;

    int line = state->cursor.file_pos.y;
    if(line < 0 || line >= editor_line_limit(state)){
        return;
    }

    int char_width = wcwidth(ch);
    if(char_width < 1){
        char_width = 1;
    }

    int view_cols = editor_view_cols(state);
    if(view_cols <= 0){
        return;
    }

    state->cursor.file_pos.x = 
        editor_clamp_int(
            state->cursor.file_pos.x,
            0,
             view_cols - 1
        );

    state->cursor.file_pos.x = 
        editor_cursor_col_boundary(
            state,
            line,
            state->cursor.file_pos.x
        );

    int writing_area = state->cursor.file_pos.x;

    //上のまるめ作業でほぼ成立しないが、仕様変更などの保険で判定している
    if(writing_area < 0 || writing_area >= view_cols){
        return;
    }

    // 挿入後に必要な桁数を先に確保する(行末なら書き込み位置+文字幅、途中なら行長+文字幅)。
    int line_len = editor_line_len(state, line);

    int need = (writing_area < line_len) ? 
        line_len + char_width : writing_area + char_width;
        
    if(editor_ensure_line_cap(state, line, need) != 0){
        return;
    }

    int col_limit = editor_col_limit(state, line);
    if(col_limit <= 0 || writing_area + char_width > col_limit){
        return;
    }

    wint_t *cells = editor_line_cells(state, line);
    if(cells == NULL){
        return;
    }

    if(writing_area < line_len){
        //画面外にある桁も含めて右へずらす
        int insert_count = line_len - writing_area;
        if (insert_count > 0)
            memmove(&cells[writing_area + char_width],
                &cells[writing_area],
                insert_count * sizeof(wint_t));
    }

    cells[writing_area] = ch;
    memset(&cells[writing_area + 1],0,(char_width - 1) * sizeof(wint_t));
    
    if(state->str.line[line] <= writing_area){
        state->str.line[line] = writing_area + char_width;
    }
    else if(state->str.line[line] + char_width <= editor_line_cap(state, line)){
        state->str.line[line] += char_width;
    }

    // 保存対象はdescription_line_endまでなので、それより後ろへ書いたら伸ばす。
    if(line >= state->file_data.description_line_end){
        //行カウントは0から始まるので1足す
        state->file_data.description_line_end = line + 1;
    }

    state->cursor.file_pos.x = writing_area + char_width;
    //自動で改行する仕様。判定は挿入前の桁で行う(可視幅の右端に居たかどうか)。
    if (writing_area >= view_cols - 1 && line + 1 < editor_line_limit(state)){
        editor_move_cursor_line(state, 1);
        state->cursor.file_pos.x = 0;
        if(state->cursor.file_pos.y >= state->file_data.description_line_end){
            //行カウントは0から始まるので1足す
            state->file_data.description_line_end = state->cursor.file_pos.y + 1;
        }
    }

    //入力候補ウィンドウ処理
    if(state->settings_data.auto_complete_settings_data.auto_complete_enabled){
        if(ch != L' '){
            state->edit_input_complete_data.show = true;
            set_edit_comp_candidacy_part_data(state,ch);
        }
        else{
            init_edit_comt_candidacy_part_data(state);
        }
    }
    state->render_flags |= RENDER_FILE_DATA;
}

// 矢印キーでカーソルを動かす(行長を超えない)。画面端ではスクロールする。
void handle_input_allow(syntax *syntax,struct editor_state *state,wchar_t ch){
    int line_limit = state->settings_data.default_load_line_size;
    if(line_limit <= 0)return;
    

    // 画面内で動けるかは、カーソル行が表示範囲のどこにいるかで判定する。
    int line = state->cursor.file_pos.y;
    bool can_move_up_in_view   = (line > state->scr.scr_start_num);
    bool can_move_down_in_view = (line - state->scr.scr_start_num + 1 < state->write_area.h);
    state->cursor.file_pos.x = editor_cursor_col_boundary(state, line,
        state->cursor.file_pos.x);

    switch(ch){
        case KEY_UP:{
            if (can_move_up_in_view && line > 0) {
                editor_move_cursor_line(state, -1);
            }
            else if(state->scr.scr_start_num > 0){
              editor_screen_move_line(syntax, state,-1);
            }
            break;
        }
        case KEY_DOWN:{
            if(line + 1 >= line_limit)break;
            if (can_move_down_in_view)editor_move_cursor_line(state, 1);
            else editor_screen_move_line(syntax, state,1);
            break;
        }
        case KEY_LEFT:{
            if (state->cursor.file_pos.x > 0){
                state->cursor.file_pos.x = editor_previous_char_col(state, line,
                    state->cursor.file_pos.x);
            }
            else if (can_move_up_in_view && line > 0) {
                editor_move_cursor_line(state, -1);
                state->cursor.file_pos.x = editor_clamp_col(state, state->cursor.file_pos.y,
                    editor_line_len(state, state->cursor.file_pos.y));
            }
            break;
        }
        case KEY_RIGHT:{
            if(line < 0 || line >= line_limit){
                break;
            }
            if (state->cursor.file_pos.x < editor_clamp_col(state, line, editor_line_len(state, line))){
                state->cursor.file_pos.x = editor_next_char_col(state, line,
                    state->cursor.file_pos.x);
            }
            else if (can_move_down_in_view && line + 1 < line_limit) {
                editor_move_cursor_line(state, 1);
                state->cursor.file_pos.x = 0;
            }
            break;
        }
    }
    state->render_flags |= RENDER_LINE_STATUS;
}
