#include <limits.h>
#include <locale.h>
#include <stdlib.h>
#include <string.h>
#include "editor.h"
#include "editor_log.h"
#include "editor_screen.h"
#include"editor_color.h"

// winの寸法からctxの編集領域・各画面配置・カーソル列を更新し、再描画を要求する。
// 返り値: なし。幅61セル・高さ25行未満では、サイズが足りるまで入力を待ち続ける。
void handle_resize(WINDOW *win, struct editor_input_context *ctx){

    struct editor_state *state = ctx->state;
    bool is_cur_show = state->cursor.is_cur_show;
    int right_margin = state->scr.scr_size.x - state->write_area.x_end;
    int bottom_margin = state->scr.scr_size.y - state->write_area.y_end;

    getmaxyx(win, state->scr.scr_size.y, state->scr.scr_size.x);

    // 最小サイズ未満の間は編集画面を組み立てず、警告だけ出して十分な広さになるまで待つ。
    const char *resize_msg = SCREEN_MIN_SIZE_MSG_;
    int resize_msg_len = strlen(resize_msg);

    while(state->scr.scr_size.x < SCREEN_MIN_WIDTH_ || state->scr.scr_size.y < SCREEN_MIN_HEIGHT_){
        my_cur_set(state,false);

        // 画面幅に収まらない場合は右端で切り詰めてから中央へ寄せる
        int draw_len = (resize_msg_len < state->scr.scr_size.x)
            ? resize_msg_len : state->scr.scr_size.x;
        int msg_x = (state->scr.scr_size.x - draw_len) / 2;
        int msg_y = state->scr.scr_size.y / 2;

        clear();
        attr_t error_attr = COLOR_PAIR(PAIR_ERROR_);
        attron(error_attr);
        mvaddnstr(msg_y, msg_x, resize_msg, draw_len);
        attroff(error_attr);
        refresh();

        // リサイズ以外の入力は捨て、サイズが変わるたびに新しい中央へ描き直す
        if(getch() == KEY_RESIZE){
            getmaxyx(win, state->scr.scr_size.y, state->scr.scr_size.x);
        }
    }
    my_cur_set(state,is_cur_show);

    state->write_area.x_end = state->scr.scr_size.x - right_margin;
    state->write_area.y_end = state->scr.scr_size.y - bottom_margin;
    if(state->settings_data.show_status_bar){
        state->status_bar->w = state->scr.scr_size.x;
        state->status_bar->h = 1;
        if(state->settings_data.bar_side_state == top){
            state->status_bar->pos.y = state->write_area.y_start - state->status_bar->h;
        }
        else{
            state->status_bar->pos.y = state->write_area.y_end;
        }
    }
    // ファイルツリーを表示中なら、新しい画面幅でも寄せた左端を保つ。
    editor_apply_write_area(state);
    state->write_area.h = state->write_area.y_end - state->write_area.y_start;

    editor_sync_split_line(state);

    // 幅が縮むと桁が可視範囲外へ出るため、新しい可視幅で丸め直す。
    // 行番号は変わらないので、行方向はupdate_screen_ratio()側の判定に任せる。
    state->cursor.file_pos.x = editor_cursor_col_boundary(state, state->cursor.file_pos.y,
        state->cursor.file_pos.x);

    //各画面の枠やカーソル位置を新しい画面サイズの比率へ合わせ、再描画を要求する
    update_screen_ratio(ctx);
}

// stateのremove_line_num行（1以上）を直前の行へ結合し、後続の行情報を前へ詰める。
// 返り値: 結合後のセル数、状態・行・セルが不正なら-1。結合した行が削除行の容量も引き継ぐ。
int remove_line_join_str_data(struct editor_state *state,long remove_line_num){
    if(state == NULL || state->str.line_offset == NULL || state->str.line_cap == NULL ||
       state->str.line == NULL || remove_line_num < 1 ||
       remove_line_num >= state->str.line_capacity){
        return -1;
    }

    int prev   = (int)remove_line_num - 1;
    int target = (int)remove_line_num;

    wint_t *prev_cells   = editor_line_cells(state, prev);
    wint_t *target_cells = editor_line_cells(state, target);
    if(prev_cells == NULL || target_cells == NULL){
        return -1;
    }

    int prev_len = state->str.line[prev];
    int join_len = state->str.line[target];

    // 前の行の実データ末尾へ、削除行の実データをそのまま詰める
    if(join_len > 0){
        memmove(&prev_cells[prev_len], target_cells, (size_t)join_len * sizeof(wint_t));
    }

    // 削除行の領域終端までを前の行が吸収する
    long region_end = state->str.line_offset[target] + state->str.line_cap[target];
    int joined_len = prev_len + join_len;
    int joined_cap = (int)(region_end - state->str.line_offset[prev]);

    // memmoveは移動元を消さないため、結合部より後ろに古いセルが残る。
    // line[]までしか通常は読まないが、行が伸びたときに露出しないよう0で埋めておく。
    if(joined_cap > joined_len){
        memset(&prev_cells[joined_len], 0,
               (size_t)(joined_cap - joined_len) * sizeof(wint_t));
    }
    state->str.line[prev]     = joined_len;
    state->str.line_cap[prev] = joined_cap;

    // 削除行より後ろの行情報を1つ前へ詰めて、境界を1つ消す
    int move_count = state->str.line_capacity - target - 1;
    if(move_count > 0){
        memmove(
            &state->str.line_offset[target],
            &state->str.line_offset[target + 1],
            sizeof(long) * (size_t)move_count
        );

        memmove(
            &state->str.line_cap[target],
            &state->str.line_cap[target + 1],
            sizeof(int) * (size_t)move_count
        );
        
        memmove(&state->str.line[target],
            &state->str.line[target + 1],
            sizeof(int) * (size_t)move_count
        );
    }

    // 詰めた分だけ空いた末尾スロットを、未確保として扱われる状態にしておく
    int last = state->str.line_capacity - 1;
    state->str.line[last]        = 0;
    state->str.line_cap[last]    = 0;
    state->str.line_offset[last] = state->str.total_capacity;

    if(state->file_data.description_line_end > 0){
        state->file_data.description_line_end--;
    }
    if(state->file_data.file_line_start_num_counter > 0){
        state->file_data.file_line_start_num_counter--;
    }

    return joined_len;
}


// stateのmake_space_line_num行を現在のカーソル列で分割し、後半を直後の新しい行とする。
// 返り値: 新しい行のセル数、行・状態不正や行情報確保失敗は-1。本文の所有権はstateに残る。
int make_new_line_space(struct editor_state *state,long make_space_line_num){
    if(state == NULL || state->str.line == NULL || state->str.line_offset == NULL ||
       state->str.line_cap == NULL || make_space_line_num < 0 ||
       make_space_line_num >= editor_line_limit(state)){
        return -1;
    }

    int line    = (int)make_space_line_num;
    int old_len = state->str.line[line];

    // 分割位置はカーソルの現在桁。端末へ問い合わせず、モデルの値をそのまま使う。
    // 行長を超えないよう丸める。
    int col = editor_clamp_int(state->cursor.file_pos.x, 0, old_len);

    // 分割後、行make_space_line_num+1が実データとして加わる分だけ、
    // 「実際に使用中の行数」を伸ばす必要がある。
    long used_rows = state->file_data.description_line_end;
    if(used_rows < make_space_line_num + 1){
        used_rows = make_space_line_num + 1;
    }
    if(used_rows > INT_MAX - 2){
        return -1;
    }

    // 挿入先(line+1)を空けるための空き行スロットが末尾に無ければ、行情報配列を伸ばす
    if(!editor_ensure_row_capacity(state, (int)used_rows + 1)){
        return -1;
    }

    int target = line + 1;

    // targetより後ろの実データ行(target..used_rows-1)を1つ後ろへずらし、
    // targetの位置を新しい行のために空ける
    int move_count = (int)used_rows - target;
    if(move_count > 0){
        memmove(
            &state->str.line_offset[target + 1],
            &state->str.line_offset[target],
            sizeof(long) * (size_t)move_count
        );

        memmove(
            &state->str.line_cap[target + 1],
            &state->str.line_cap[target],
            sizeof(int) * (size_t)move_count
        );

        memmove(
            &state->str.line[target + 1],
            &state->str.line[target],
            sizeof(int) * (size_t)move_count
        );
    }

    // lineが持っていた容量域を2つに割り直す。物理セル(wint_line_str_data)は動かさない。
    long old_offset = state->str.line_offset[line];
    int  old_cap    = state->str.line_cap[line];
    int  new_len    = old_len - col;

    state->str.line[line]     = col;
    state->str.line_cap[line] = col;

    state->str.line_offset[target] = old_offset + col;
    state->str.line_cap[target]    = old_cap - col;
    state->str.line[target]        = new_len;

    // 元の行に余白が無い状態で行末分割すると、割り当てる容量が0の行ができてしまう。
    // 容量0の行は編集経路の列容量チェックに引っかかって操作を受け付けなくなるため、
    // 最低限の余白を持たせておく(伸長は後続行のoffsetまで面倒を見てくれる)。
    if(state->str.line_cap[target] <= 0){
        editor_ensure_line_cap(state, target, EDITOR_LINE_COL_SLACK_);
    }
    if(state->str.line_cap[line] <= 0){
        editor_ensure_line_cap(state, line, EDITOR_LINE_COL_SLACK_);
    }

    state->file_data.description_line_end = used_rows + 1;
    if(state->file_data.file_line_start_num_counter <
       state->settings_data.default_load_line_size){
        state->file_data.file_line_start_num_counter++;
    }

    return new_len;
}

// 言語を保存し、有効な構文着色と補完データを初期化する。
// 引数: syntax=初期化する構文情報、state=settings_dataが設定済みのエディタ状態、lang=新しい言語。 返り値: 常に0。現実装では補完データの初期化失敗を返さない。
int editor_set_env_lang(syntax *syntax,struct editor_state *state,language lang){
    if(state->settings_data.built_in_syntax){
        init_syntax(syntax);
        set_syntax_language(lang,syntax);
    }
    env_language_ctl(&lang,set);
    if(state->settings_data.auto_complete_settings_data.auto_complete_enabled){
        init_edit_complete_data(state);
    }

    return 0;
}



// ctxを0クリアし、stateの借用先とキーマップ配列を設定する。win・lsp_data・画面配置は呼び出し側が後で設定する。
// 返り値: 成功0、キーマップ配列の確保失敗-1。stateはctxより長く生きること。
int init_input_context(struct editor_input_context *ctx,struct editor_state *state){
    memset(ctx,0,sizeof(*ctx));
    ctx->state       = state;
    state->input_ctx = ctx;

    if(key_map_list_init(&ctx->input_manager.key_maps) != 0){
        return -1;
    }
    return 0;
}

// state->settings_dataへ既定値を設定してから、設定JSONの有効な項目で上書きする。
// 返り値: 常に0。stateは呼び出し前に初期化しておく。
int init_settings_data(struct editor_state *state){
    //最初にデフォルト設定を読み込みユーザーが設定している項目だけ更新する
    load_default_editor_settings(&state->settings_data);
    load_custom_editor_settings(&state->settings_data);
    return 0;
}


// env_language_ctl()に保存された現在の言語を取得する。
// 返り値: 未設定ならUNKNOWN、設定済みなら最後に保存した言語。
language get_env_language(){
    language tmp_lang;
    env_language_ctl(&tmp_lang,get);
    return tmp_lang;
}


// getなら保存済み言語をlangへ書き、setならlangの値を保存する。
// 引数: lang=読み書き先の有効なポインタ、flags=getまたはset。 返り値: 現実装ではflagsにかかわらず0。
int env_language_ctl(language *lang,enum flags flags){
    static language static_env_lang = UNKNOWN;
    if(flags == get){
        *lang = static_env_lang;
        return 0;
    }
    else if(flags == set){
        static_env_lang = *lang;
        return 0;
    }
    return 0;
}



// 画面上の位置posにある文字を取得する。
// 返り値: 成功時0、ファイル未オープンまたは領域外は-1。
int get_write_screen_pos_chr(struct editor_state *state,struct pos pos,char *chr){
    if(state->file_data.is_open_file == false){
        chr = NULL;
        return -1;
    }

    //write_area.wは0からカウントしないため-1して判定
    if(pos.x < 0 || pos.y < 0 ||
        state->write_area.w-1 <= pos.x ||
        state->write_area.h-1 <= pos.y){
            chr = NULL;
            return -1;
    }

    const int logical_line_pos = state->scr.scr_start_num + pos.y;
    const int line_start_num = state->file_data.file_line_start_num[logical_line_pos];
    const char *str_line_start_ptr = state->file_data.file_str_data[line_start_num];
    if((int)strlen(str_line_start_ptr) < pos.x){
        chr = NULL;
        return -1;
    }
    
    *chr = str_line_start_ptr[pos.x];
    return pos.x;
}


// 文字列strの端末上の表示幅(桁数)を返す。
// 返り値: 表示幅。NULLは0、マルチバイト変換に失敗したら-1。
int str_display_width(const char *str){
    if(str == NULL){
        return 0;
    }

    size_t str_len = strlen(str);
    wchar_t wstr[str_len + 1];
    if(mbstowcs(wstr,str,str_len + 1) == (size_t)(-1)){
        return -1;
    }
    return wcswidth(wstr,str_len);
}


// 非負のnumを10進文字列へ変換する。str=書込み先、maxlen=strの容量(終端NULを含む)。
// 返り値: 成功0、引数不正-1、容量不足は必要桁数を返す(書き込まない)。
int ulitoa(char *str,size_t maxlen,unsigned long num){
    if(str == NULL || maxlen == 0){
        return -1;
    }

    //桁を求める。tmp_numは10の累乗で、numを初めて超えたところで止まる。
    unsigned long tmp_num = 10;
    uint num_digit = 1;
    while(num >= tmp_num){
        num_digit++;
        //10倍するとlongの範囲を超えるので打ち切る(LONG_MAXは19桁)。
        if(tmp_num > LONG_MAX / 10){
            break;
        }
        tmp_num *= 10;
    }
    //終端NULの分も要るため、maxlenは桁数より1以上大きいこと
    if(maxlen <= num_digit){
        return (int)num_digit;
    }

    //下の桁から決まるので、配列の末尾から前へ埋める。
    for(uint i = num_digit;i > 0;i--){
        str[i - 1] = (char)('0' + (int)(num % 10));
        num /= 10;
    }
    str[num_digit] = NUL_;
    return 0;
}

// ここから下はeditor.hでインライン定義していた関数の実体。

// 左上座標(x,y)と幅w・高さhからstruct boxを作る。値の範囲検査は行わない。
struct box create_box(int x,int y,int w,int h){
    return (struct box){(struct pos){x,y},w,h};
}

// 入力可能領域write_areaをstruct boxへ変換する。
struct box comb_write_possible_area_to_box(struct write_possible_area write_area){
    return create_box(write_area.x_start,write_area.y_start,write_area.w,write_area.h);
}

// valueをmin以上max以下に丸める。
int editor_clamp_int(int value, int min, int max){
    if(value < min){
        return min;
    }
    if(value > max){
        return max;
    }
    return value;
}

// 端末をncursesモードへ入れ、色・カーソル・マウス・画面寸法を初期化する。
// 返り値: 成功0、initscr()失敗1。state->input_ctxとsettings_dataは設定済みであること。
int init_terminal(struct editor_state *state){
    setlocale(LC_ALL, "");

    WINDOW *win = initscr();
    if(win == NULL){
        return 1;
    }
    // 以降の入力・描画処理はctx->winを参照する。
    state->input_ctx->win = win;

    cbreak();
    noecho();
    nodelay(stdscr,false);
    keypad(win, TRUE);
    my_cur_set(state,false);
    set_escdelay(25);
    init_curses_color(state);

    // 固定の色ペアはinit_curses_colorが登録済み。構文色はPAIR_SYNTAX_BASE以降へ登録する。
    if(state->settings_data.built_in_syntax){
        init_syntax_colors();
    }

    // 編集カーソルはここが唯一の初期化場所。以降の反映はeditor_sync_cursor()が行う。
    state->cursor.file_pos = (struct pos){0,0};

    getmaxyx(win, state->scr.scr_size.y, state->scr.scr_size.x);
    clear();

    my_cur_set(state,true);
    raw();
    scrollok(win, TRUE);
    mouseinterval(0); // クリックの判定待ちを最小にして、ダブルクリックを待たず即反応させる。
    mousemask(ALL_MOUSE_EVENTS | REPORT_MOUSE_POSITION, NULL);
    printf("\033[?1002h");
    fflush(stdout);

    return 0;
}

// 画面寸法から各画面の枠・編集領域・ステータスバーを決め、state->status_barを接続する。
// 返り値: なし。status_barは呼び出し側が所有し、stateはそれを借用する。
void init_layout(struct editor_state *state, struct editor_input_context *ctx,
                 struct box *status_bar){
    ctx->ask_make_file_mode.screen_center_y = state->scr.scr_size.y / 2;
    ctx->ask_make_file_mode.screen_center_pos.x = state->scr.scr_size.x / 2;
    ctx->ask_make_file_mode.screen_center_pos.y = ctx->ask_make_file_mode.screen_center_y;

    state->file_browse.box.w = state->scr.scr_size.x / FILE_BROWSE_WIDTH_DIV_;
    state->file_browse.box.h = ctx->ask_make_file_mode.screen_center_y;
    state->file_browse.box.pos.x = (state->scr.scr_size.x / 2) - state->file_browse.box.w / 2;
    state->file_browse.box.pos.y = state->scr.scr_size.y / FILE_BROWSE_TOP_DIV_;

    // 枠の内側は枠線1セル分だけ内側へ寄せる。
    state->file_browse.area.pos.x = state->file_browse.box.pos.x + 1;
    state->file_browse.area.pos.y = state->file_browse.box.pos.y + 1;
    state->file_browse.area.h = state->file_browse.box.h - 2; // 上下の枠線を除く。
    state->file_browse.area.w = state->file_browse.box.w - 2; // 左右の枠線を除く。

    ft_init_file_tree(&state->file_tree_data);

    state->edit_input_complete_data.box.pos = (struct pos){0,0};
    state->edit_input_complete_data.box.h =
        state->settings_data.auto_complete_settings_data.auto_complete_window_size.y;
    state->edit_input_complete_data.box.w =
        state->settings_data.auto_complete_settings_data.auto_complete_window_size.x;

    state->write_area.x_start = state->settings_data.line_number_space + 1;
    state->write_area.y_start = 0;
    state->write_area.x_end   = state->scr.scr_size.x-1;
    state->write_area.y_end   = state->scr.scr_size.y;
    if(state->settings_data.show_status_bar){
        status_bar->w = state->scr.scr_size.x;
        status_bar->h = 1;
        if(state->settings_data.bar_side_state == top){
            status_bar->pos = (struct pos){0, 1};
            state->write_area.y_start = status_bar->pos.y + status_bar->h;
        }
        else{
            status_bar->pos = (struct pos){0, state->scr.scr_size.y - 1};
            state->write_area.y_end = status_bar->pos.y;
        }
    }
    state->status_bar = status_bar;
    editor_apply_write_area(state);
    state->write_area.h = state->write_area.y_end - state->write_area.y_start;

    snprintf(state->settings_data.lsp.lsp_language,
         sizeof(state->settings_data.lsp.lsp_language),
         "%s", "c");

    memset(&state->write_file_name_area,0,sizeof(struct box));
}

