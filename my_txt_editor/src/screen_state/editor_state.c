#include "editor.h"
#include "editor_mouse.h"
#include "editor_screen.h"
#include "editor_types.h"

// 現在のscreen_stateに応じて入力処理を各画面の関数へ振り分ける。
// 返り値: 続けるなら0、終了要求なら1。
int editor_handle_screen_input(struct editor_input_context *ctx, int input_result, wint_t ch){
    switch (editor_get_screen_state(ctx->state)){
        case start_menu_screen_mode:
            return handle_start_menu_input(ctx, ch);
        case edit_screen_mode:
            return handle_edit_screen_input(ctx, input_result, ch);
        case file_browse_screen_mode:
            return fb_handle_screen_input(ctx, input_result, ch);
        case line_jump_mode:
            return handle_line_jump_mode_input(&ctx->syntax_data, ctx->state, ch);
        case error_screen_mode:
            return handle_error_screen_input(ctx->state, ch);
        case ask_make_file_mode:
            return handle_ask_make_file_mode_input(ctx->state, input_result, ch);
        case setting_screen_mode:
            return handle_settings_screen_input(ctx->state,ch,input_result);
        case filetree_screen_mode:
            return handle_filetree_screen_input(ctx,ch,input_result);
        case editor_command_mode:
            return handle_command_mode(ctx->state,ch,input_result);
        case screen_state_log_error_mode:
            return 0;
    }
    return 0;
}

// target_lineを有効行の範囲へ丸める。有効行がなければ0。
static long clamp_editor_target_line(struct editor_state *state, long target_line){
    int line_limit = editor_line_limit(state);

    if(line_limit <= 0){
        return 0;
    }
    if(target_line >= line_limit){
        return line_limit - 1;
    }
    if(target_line < 0){
        return 0;
    }
    return target_line;
}

// target_lineを少し下に表示するための表示開始行を返す。
static int draw_start_line_for_target(struct editor_state *state, long target_line){
    int line_limit = SETTINGS_DATA[SETTINGS_ID_DEFAULT_LOAD_LINE_SIZE].ValueData.Value.int_value;
    int context_lines = state->write_area.h - 1;
    if(context_lines > 15) context_lines = 15;
    if(context_lines < 0) context_lines = 0;

    target_line = (target_line + state->write_area.h > line_limit)
        ? line_limit - state->write_area.h + context_lines : target_line;
        
    return (target_line > context_lines) ? (target_line - context_lines) : 0;
}

// 編集画面の再描画を要求し、標準画面を消去する(描画はupdate_screenで行う)。
static void redraw_edit_screen(struct editor_state *state){
    clear();
    state->render_flags |= RENDER_EDIT_SCREEN_BASE;
    state->render_flags |= RENDER_FILETREE;
    state->render_flags |= RENDER_FILE_DATA;
}

// ファイルブラウザやジャンプ入力から編集画面へ戻す。
void restore_edit_screen(struct editor_state *state){
    editor_set_screen_state(state, edit_screen_mode);
    my_cur_set(state,true);
    redraw_edit_screen(state);
    // 編集位置はstate->cursorに残っているため、退避しておいた画面座標は要らない。
    editor_push_cursor_screen_pos(state);
}

// target_lineが見える位置へ表示開始行を動かし、カーソルをその行のcol桁へ移す。
void move_view_to_line(struct editor_state *state, long target_line, int col){
    target_line = clamp_editor_target_line(state, target_line);
    int draw_start_line = draw_start_line_for_target(state,target_line);
    state->scr.scr_start_num = draw_start_line;
    editor_set_cursor(state, (int)target_line, col);
    redraw_edit_screen(state);
    editor_push_cursor_screen_pos(state);
}

// browse_boxの枠とその上のパス2行を含む消去矩形を返す(上端は0で止める)。
static struct box browser_clear_area(struct box browse_box){
    struct box area = browse_box;

    area.pos.y = (browse_box.pos.y >= 2) ? browse_box.pos.y - 2 : 0;
    area.h     = browse_box.h + (browse_box.pos.y - area.pos.y);
    return area;
}

// boxを画面範囲へ切り詰めた矩形を返す。残らない寸法は0にする。
static struct box clamp_box_to_screen(struct editor_state *state, struct box box){
    if(box.pos.x < 0){
        box.w += box.pos.x;
        box.pos.x = 0;
    }
    if(box.pos.y < 0){
        box.h += box.pos.y;
        box.pos.y = 0;
    }
    if(box.pos.x + box.w > state->scr.scr_size.x){
        box.w = state->scr.scr_size.x - box.pos.x;
    }
    if(box.pos.y + box.h > state->scr.scr_size.y){
        box.h = state->scr.scr_size.y - box.pos.y;
    }
    if(box.w < 0){
        box.w = 0;
    }
    if(box.h < 0){
        box.h = 0;
    }
    return box;
}

// 現在の画面の枠・配置・表示位置を新しい画面寸法へ合わせ、再描画を要求する。
// 返り値: 更新したら0、ctxかstateがNULLなら1。
int update_screen_ratio(struct editor_input_context *ctx){
    if(ctx == NULL || ctx->state == NULL)return 1;

    struct editor_state *state = ctx->state;

    // 中央寄せ基準はどの画面でも使うため先に更新する
    ctx->ask_make_file_mode.screen_center_y = state->scr.scr_size.y / 2;
    ctx->ask_make_file_mode.screen_center_pos = (struct pos){
        state->scr.scr_size.x / 2,
        ctx->ask_make_file_mode.screen_center_y
    };

    enum screen_state now_state = editor_get_screen_state(ctx->state);
    switch(now_state){
        case file_browse_screen_mode: {
            // 縮小時に古い枠が残るため、start menuのロゴを消さないよう
            // clear()ではなく「前の枠+パス表示2行」だけを消去予約する。
            struct box old_box = state->file_browse.box;

            fb_resize(state);

            struct box clear_area = clamp_box_to_screen(state, browser_clear_area(old_box));
            bool is_box_moved = (old_box.pos.x != state->file_browse.box.pos.x ||
                                 old_box.pos.y != state->file_browse.box.pos.y ||
                                 old_box.w     != state->file_browse.box.w ||
                                 old_box.h     != state->file_browse.box.h);

            if(is_box_moved && clear_area.w > 0 && clear_area.h > 0){
                request_clear_box(state, clear_area);
            }
            state->render_flags |= RENDER_FILE_BROWSE;
            break;
        }
        case ask_make_file_mode:
            // 確認枠と入力欄は新しい中央基準で置き直す。下の編集画面ごと描き直す。
            clear();
            show_make_file_prompt(ctx->win, state, &state->ask_make_file_box,
                                  ctx->ask_make_file_mode.screen_center_y,
                                  ctx->ask_make_file_mode.screen_center_pos);
            state->render_flags |= RENDER_EDIT_SCREEN_BASE;
            state->render_flags |= RENDER_FILETREE;
            state->render_flags |= RENDER_FILE_DATA;
            state->render_flags |= RENDER_MAKE_FILE;
            break;
        case line_jump_mode:
            // 入力欄の位置はステータスバー基準で毎回計算されるので描き直すだけでよい
            clear();
            state->render_flags |= RENDER_EDIT_SCREEN_BASE;
            state->render_flags |= RENDER_FILETREE;
            state->render_flags |= RENDER_FILE_DATA;
            state->render_flags |= RENDER_LINE_JUMP;
            break;
        case error_screen_mode:
            // エラー文言を保持していないので描き直せない。戻ったときずれないよう基準だけ合わせる。
            fb_resize(state);
            break;
        case start_menu_screen_mode:
            // start menu pluginが次のループで新しい画面サイズを見て描き直す
            break;
        case setting_screen_mode: {
            // 縮小時に古い枠が残らないよう、前の枠の範囲を消去予約してから作り直す。
            struct box old_box = state->settings_screen_data.box;

            set_settings_screen_box(state);

            struct box clear_area = clamp_box_to_screen(state, old_box);
            bool is_box_moved =
                (old_box.pos.x != state->settings_screen_data.box.pos.x ||
                 old_box.pos.y != state->settings_screen_data.box.pos.y ||
                 old_box.w     != state->settings_screen_data.box.w ||
                 old_box.h     != state->settings_screen_data.box.h);

            if(is_box_moved && clear_area.w > 0 && clear_area.h > 0){
                request_clear_box(state, clear_area);
            }
            state->render_flags |= RENDER_SETTINGS;
            break;
        }
        case filetree_screen_mode:
            // ツリーの枠と編集領域の左端を新しい画面幅で作り直す。古い枠は先に消しておく。
            clear();
            show_filetree(ctx,state->file_tree_data.ft_box);
            editor_push_cursor_screen_pos(state);
            break;
        case edit_screen_mode:
        default: {
            // カーソル行が編集領域からはみ出したときだけ表示開始行を取り直す。
            if(editor_cursor_is_visible(state) != 0){
                //内部でclear()と再描画要求、カーソル移動まで行う
                move_view_to_line(state, state->cursor.file_pos.y, state->cursor.file_pos.x);
                break;
            }

            clear();
            state->render_flags |= RENDER_EDIT_SCREEN_BASE;
            state->render_flags |= RENDER_FILETREE;
            state->render_flags |= RENDER_FILE_DATA;
            editor_push_cursor_screen_pos(state);
            break;
        }
    }

    return 0;
}


enum screen_state editor_get_screen_state_log(struct editor_state *state,
                                              int history_offset){
    if(history_offset < 0 ||
       history_offset >= state->screen_log.screen_state_log_counter){
        return screen_state_log_error_mode;
    }

    int log_index = state->screen_log.screen_state_log_counter - history_offset - 1;
    return state->screen_log.screen_state_log[log_index];
}

enum screen_state editor_get_screen_state(struct editor_state *state){
    return editor_get_screen_state_log(state,0);
}

void editor_set_screen_state(struct editor_state *state,
                             enum screen_state next_state){
    SetCursorModeScreen(state,next_state);

    struct screen_state_log *log = &state->screen_log;

    if(log->screen_state_log_counter > 0 &&
       log->screen_state_log[log->screen_state_log_counter - 1] == next_state){
        return;
    }
    else if(log->screen_state_log_counter >= screen_state_log_storage_){
        for(int i = 1; i < screen_state_log_storage_; i++){
            log->screen_state_log[i - 1] = log->screen_state_log[i];
        }
        log->screen_state_log_counter = screen_state_log_storage_ - 1;
    }
    log->screen_state_log[log->screen_state_log_counter++] = next_state;
}

// 編集ファイルのスクロール処理。表示開始行をdiff行動かし、範囲内へ丸める。
// 返り値: 成功0、stateがNULLなら-1。
int editor_scroll_logical_line(struct editor_state *state,int diff){
    if(state == NULL){
        return -1;
    }
    int tmp_line_num = 
        state->scr.scr_start_num + diff;
  
    //スクロール時の最小値ガード
    if(tmp_line_num < 0){
        tmp_line_num = 0;
    }
    //最大値ガード
    else if(tmp_line_num + state->write_area.h >
        SETTINGS_DATA[SETTINGS_ID_DEFAULT_LOAD_LINE_SIZE].ValueData.Value.int_value){

        tmp_line_num = 
            SETTINGS_DATA[SETTINGS_ID_DEFAULT_LOAD_LINE_SIZE].ValueData.Value.int_value - state->write_area.h;
    }
    state->scr.scr_start_num = tmp_line_num;

    //カーソルの編集画面外時のカーソル表示設定    
    if(state->cursor.file_pos.y < tmp_line_num){
        if(state->cursor.is_cur_show){
            my_cur_set(state,false);
        }
    }
    else if(state->cursor.file_pos.y <= 
        tmp_line_num + state->write_area.h){
        my_cur_set(state,true);
    }
    

    return 0;
}

int editor_filetree_offset(struct editor_state *state){
    if(!state->file_tree_data.is_show){
        return 0;
    }
    int offset = state->file_tree_data.ft_box.pos.x +
                 state->file_tree_data.ft_box.w + 1;

    return (offset > 0) ? offset : 0;
}

void editor_apply_write_area(struct editor_state *state){
    state->write_area.x_start = SETTINGS_DATA[SETTINGS_ID_LINE_NUMBER_SPACE].ValueData.Value.int_value + 1 +
                                editor_filetree_offset(state);
    int w = state->write_area.x_end - state->write_area.x_start;
    state->write_area.w = (w > 0) ? w : 0;
}

void editor_sync_split_line(struct editor_state *state){
    struct editor_input_context *ctx = state->input_ctx;
    int x = state->write_area.x_start - 1;

    ctx->edit_screen.line_start_pos = (struct pos){x,state->write_area.y_start};
    ctx->edit_screen.line_end_pos   = (struct pos){x,state->write_area.y_end};
}

int editor_view_cols(struct editor_state *state){
    return (state->write_area.w > 0) ? state->write_area.w : 0;
}

int editor_cursor_logical_line_pos(struct editor_state *state){
    return state->cursor.file_pos.y;
}

int editor_set_cursor_unchecked(struct editor_state *state, int line, int col){
    if(state == NULL || line < 0 || col < 0){
        return -1;
    }
    state->cursor.file_pos.y = line;
    state->cursor.file_pos.x = col;
    return 0;
}

void editor_set_cursor(struct editor_state *state, int line, int col){
    int line_limit = editor_line_limit(state);
    if(line_limit <= 0){
        (void)editor_set_cursor_unchecked(state,0,0);
        return;
    }
    int clamped_line = editor_clamp_int(line, 0, line_limit - 1);
    // 丸め済みで負にならないため-1は返らない。
    (void)editor_set_cursor_unchecked(state,clamped_line,editor_cursor_col_boundary(state, clamped_line, col));
}

int editor_move_cursor_line(struct editor_state *state, int delta){
    int next = state->cursor.file_pos.y + delta;
    if(next < 0 || next >= editor_line_limit(state)){
        return 1;
    }
    state->cursor.file_pos.y = next;
    state->cursor.file_pos.x = editor_cursor_col_boundary(state, next, state->cursor.file_pos.x);

    return 0;
}


