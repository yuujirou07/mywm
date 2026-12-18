#ifndef TXT_EDITOR_H_
#define TXT_EDITOR_H_

#include <ncurses.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <wchar.h>
#include <wctype.h>
#include <dirent.h>



#include"default_settings.h"
#include "editor_commands.h"
#include "keyboard/keyboard.h"
#include"lsp_src/lsp_communication.h"
#include "editor_types.h"
#include "settings_screen.h"
#include "start_menu.h"
#include"filetree.h"
#include"input_complete.h"
#include "editor_syntax.h"
#include "editor_mouse.h"
#include "public_data/c_settings/c_settings_setting.h"




#define SETTINGS_FILE_EXT_ ".json" // 設定ファイルとして受け付ける拡張子。

#define startuptime_log_file_argument_num_ 1 // 動作モードを指定するargv添字。"sttime"なら起動時間ログ、"mylsp"ならLSP有効で起動する(パスは受け取らない)。
#define FDS_N_ 4 // epoll_wait()で一度に受け取るイベント配列の要素数。
#define DRAW_BOX_REQUEST_MAX_ 64 // 1回の更新まで保持できる枠描画要求数。
#define box_retention_max_ 64    // 1回の更新まで保持できる矩形消去要求数。
#define screen_state_log_storage_ 256 // 画面遷移履歴へ保持できる状態数。
// ファイルブラウザ一覧に保持する名前の最大長。
// ファイルツリーはdirent.d_nameを直接持つので使わない。
#define DIR_ENTRY_NAME_MAX_ 256
// 各行へ前もって足す余白列数。これに収まる入力は再配置なしで処理できる。
#define EDITOR_LINE_COL_SLACK_ 16
// 1行が確保できる列数の上限。これを超える伸長要求は拒否する。
#define EDITOR_LINE_COL_MAX_ 65536


static const char *const MY_TXT_EDITOR_CURRENT_DIR_NAME = "my_txt_editor";


// update_screen()で再描画する領域を指定するビットフラグ。
enum render_flags {
    RENDER_NONE       = 0,          // 再描画要求なし。
    RENDER_LINE_STATUS     = 1 << 0,// 現在行表示を更新する。
    RENDER_STATUS_BAR_LINE = 1 << 1,// ステータスバーの区切り線を更新する。
    RENDER_LINE  = 1 << 2,          // 編集領域左の縦線を更新する。
    RENDER_STATUS_BAR = 1 << 3,     // ステータスバーの内容を更新する。
    RENDER_SELECT_DIR_SCENE_COLOR = 1 << 4, // ファイル選択行の反転表示を更新する。
    RENDER_EDIT_SCREEN_BASE = 1<<5, // 編集画面の枠や基本線を更新する。
    RENDER_FILE_DATA = 1<<6,        // 編集バッファの表示内容を更新する。
    RENDER_FILE_BROWSE = 1 << 7,    // ファイルブラウザ全体を更新する。
    RENDER_BOX        = 1 << 8,     // draw_box_queueに積まれた枠を描画する。
    RENDER_CLEAR_BOX = 1 << 9,      // clear_box_dataに積まれた範囲を消す。
    RENDER_ALL        = 1 << 10,    // 画面全体更新用の予約フラグ。
    RENDER_LINE_JUMP = 1 << 11,     // 行ジャンプ入力欄を更新する。
    RENDER_MAKE_FILE = 1 << 12,     // 新規ファイル作成ダイアログを更新する。
    RENDER_SETTINGS = 1 << 13,      //設定ファイルを描画する
    RENDER_EDIT_COMPLETE_WINDOW = 1 << 14,//入力補完ウィンドウの描画
    RENDER_COMMAND_MODE = 1 << 15, //コマンドモード
    RENDER_FILETREE = 1 << 16 // ファイルツリー(表示中のみ)を再描画する。
};




// ファイルツリーは編集画面の左端に重ね、編集領域をその幅だけ右へ寄せる。
// 位置がずれないよう、レイアウト計算はeditor_apply_write_area()に集約する。

// <sys/ttydefaults.h>も同値のCTRLを定義するため、外してから定義し直す。
#ifdef CTRL_
#undef CTRL_
#endif
#define CTRL_(x) ((x) & 0x1f) // ASCII文字から対応するCtrlキーコードを作る。

#define KEY_ESC(x) ((x) == 27) 

// ステータスバーを画面上端か下端のどちらに出すか。
enum status_bar_side{
    top,    // 画面上端。
    bottom, // 画面下端。
};

// 行ジャンプモード中に入力された行番号を保持する。
struct jump_mode{
    char jump_line_num[JUMP_LINE_NUM_DIGITS_ + 1]; // 入力中のジャンプ先行番号文字列。
    int  jump_line_num_counter; // jump_line_numに入っている文字数。
};



// 開いているファイルと、読み込み済みテキストの行情報。
struct file_data{
    FILE*   now_open_file; // 現在開いているFILE。未オープンならNULL。
    char**  file_str_data; // ファイルから読み込んだ各行の文字列配列。
    // 実際に編集・保存・LSP通知するファイルパス(ブラウザから開いたなら絶対パス)。
    // ファイルブラウザ用のパスとは別に保持する。
    char    now_open_path_name[DEFAULT_PATH_NAME_MAX_SIZE_];
    long*   file_line_start_num;  // 論理行番号(0始まり)で引く、その行がfile_str_dataで始まる添字。
    long    file_line_start_num_counter; // file_line_start_numに登録済みの行数。
    long    description_line_end; // 保存対象として扱う論理行数(論理行基準)。
    long    file_str_line_end;    // 可視文字がある最終行番号(論理行基準。画面・スクロール位置とは無関係)。
    long    file_total_str_size;  //ファイル内の合計文字数
    bool    is_open_file;         // ファイルを開いて編集しているならtrue。
};




// 新規ファイル作成ダイアログの入力状態。
struct make_file_mode_status{
    bool is_input_scene; // trueならファイル名入力欄を編集中。
    char new_file_name[DEFAULT_PATH_NAME_MAX_SIZE_]; // 入力された保存先。相対パスまたは絶対パス。
    int new_file_name_counter; // new_file_nameに入っている文字数。
};

// ファイルブラウザで決定された項目名と種別。
struct file_browse_select_state{
    enum path_type select_state; // 選択項目の種別(get_path_type()の判定結果。PATH_TYPE_DIRならフォルダ)。
    char select_name[NAME_MAX + 1]; // 選択された項目名。
};

// パスとdirent互換の名前・種別をまとめた一時的な項目情報。
struct dir_table{
    char *path_name; // 操作対象の借用パス。相対パスまたは絶対パス。
    char d_name[DIR_ENTRY_NAME_MAX_]; // 項目名のNUL終端文字列。
    unsigned char d_type; // dirent.d_typeと同じDT_*値。
};

// ファイルブラウザ一覧へ保持する1行分の項目情報。
struct dir_entry {
    char name[DIR_ENTRY_NAME_MAX_]; // 項目名のNUL終端文字列。
    unsigned char d_type; // dirent.d_typeと同じDT_*値。
};

// ファイルブラウザで反転表示する行の現在値と直前値。
struct file_select_line {
    int now_line; // 表示領域の先頭から数えた選択行。
    int previous_line; // 前回選択していた行。
    int now_logical_line; // dir_name_tableの表示開始添字。
};

// ファイルブラウザ画面の状態。描画側と入力側が同じ実体を直接参照する。
struct file_browse_state{
    struct box box; // ブラウザ全体の外枠(画面座標)。
    struct box search_box; // パス入力欄の枠(画面座標)。
    struct box area; // 外枠の内側で一覧を描く領域(画面座標)。
    struct dir_entry *dir_name_table; // 一覧に出す名前と種別。
    int dir_name_table_rows; // dir_name_tableの確保済み行数。
    int dir_num; // ディレクトリ内の全エントリ数。
    int dir_name_table_num; // 現在の表示範囲にある有効な行数。
    // 表示中のディレクトリ。初期値は絶対パスだが、パス入力で相対パスも入り得る。
    char path_name[PATH_MAX];
    bool path_input_mode; // trueならパス入力欄を編集中。
    struct file_select_line select_line; // 反転表示する行。
};


// 文字入力・描画が許可される編集領域。
struct write_possible_area {
    int x_start; // 入力可能範囲の左端(画面座標)。
    int y_start; // 入力可能範囲の上端(画面座標)。
    int x_end; // 入力可能範囲の右端(画面座標)。
    int y_end; // 入力可能範囲の下端(画面座標)。
    int w; // 入力可能範囲の幅(セル数)。
    int h; // 入力可能範囲の高さ(行数)。
};

// 画面サイズとスクロール開始行。カーソル位置はstruct cursorだけが持つ。
struct scr_data {
    struct pos scr_size; // 現在の画面サイズ(x=幅、y=高さ。座標ではなくセル数)。
    int scr_start_num; // 編集領域の先頭行に表示している論理行番号(論理行基準)。
};

// 編集カーソルの論理ファイル座標と、描画時に計算した画面座標。
struct cursor {
    struct pos file_pos; // 論理座標。x=行頭からの桁、y=ファイル先頭からの論理行(スクロールの影響を受けない)。
    struct pos screen_pos; // 画面座標。file_posからwrite_areaの開始位置とscr_start_numで換算した値。
    struct pos show_cur_pos_queue; // 画面座標。refresh直前にmove()へ渡す退避値。
    bool is_cur_show; // カーソル表示中ならtrue。
    CURSOR_MODE CurMode;
    CURSOR_COLOR Color;
};

// 入力した1文字と論理位置(行・桁)の組。入力履歴や補完で使う。
typedef struct{
    wint_t chr;//入力文字
    long line;//論理行
    long col;//論理桁
}input_data;


// input_dataの可変長配列。input_data_numが使用数、input_data_allocate_numが確保数。
typedef struct{
    input_data *input_data;
    size_t input_data_num;
    size_t input_data_allocate_num;
}_input_data_list;   


// 編集バッファ本体。行ごとに必要な分だけ連続領域へ詰め、画面幅とは独立している。
// 行の先頭位置はline_offset、確保済み列数はline_capが持つ。
struct str_data {
    wint_t *wint_line_str_data; // 編集中テキストを保持するワイド文字バッファ。
    char   *chr_file_all_str_data; // ファイル全体をUTF-8文字列化するときの作業バッファ。
    int    *line; // 各論理行の表示桁数(論理行番号で引く)。
    long   *line_offset; // 論理行番号で引く、その行がwint_line_str_data内で始まるインデックス。
    int    *line_cap; // 論理行番号で引く、その行に確保済みの列数。
    long    total_capacity; // wint_line_str_data全体の要素数。
    int     line_capacity; // 扱える最大行数。
    _input_data_list input_data_list;
};


// 後で消去する矩形領域を一時的に保持する。
struct clear_box_data{
    struct box clear_box[box_retention_max_]; // 消去予定の矩形配列(画面座標)。
    int clear_box_counter; // clear_boxに積まれている数。
};

// 次回更新で描く枠のキュー。件数と確保数の整合を保つため1つにまとめる。
struct box_queue{
    struct box box[DRAW_BOX_REQUEST_MAX_]; // 積まれた枠(画面座標)。先頭からcount個が有効。
    int count; // boxに入っている有効な数。
};

// 現在状態を末尾に保持する固定長の画面遷移履歴。
struct screen_state_log{
    enum screen_state screen_state_log[screen_state_log_storage_]; // 画面遷移履歴。
    int screen_state_log_counter; // 記録済みの遷移数。
};

// エディタ全体で共有する実行時状態。
struct editor_state {
    struct editor_input_context *input_ctx; // 色表などを参照するための借用ポインタ。init_input_contextが設定する。
    struct editor_settings    settings_data; // 設定ファイルとデフォルト値から作った設定。実体をここが所有する。
    struct scr_data            scr; // 画面サイズ・スクロール状態。
    struct str_data            str; // 編集バッファと行長情報。
    struct cursor              cursor; // 編集カーソルの論理位置。カーソルの唯一の情報源。
    struct write_possible_area write_area; // 編集可能な画面領域。
    struct make_file_mode_status make_file_mode_status; // 新規ファイル作成ダイアログ状態。
    struct box_queue           draw_box_queue; // 次回描画する枠のキュー。
    struct file_browse_state   file_browse; // ファイルブラウザ画面の状態。
    struct box                *status_bar; // main()が所有するステータスバー領域への借用ポインタ。
    struct box                 ask_make_file_box; // 新規ファイル作成ダイアログ外枠(画面座標)。
    struct box                 write_file_name_area; // 新規ファイル名入力欄(画面座標)。
    struct file_data           file_data; // 現在開いているファイルと行情報。
    struct jump_mode           jump_mode_data; // 行ジャンプ入力状態。
    struct clear_box_data      clear_box_data; // 次回消去する矩形領域。
    struct screen_state_log    screen_log; // 現在状態を末尾に持つ画面遷移履歴。
    settings_screen_data       settings_screen_data; // 設定画面の項目、選択、入力状
    editor_command_mode_data   command_mode_data;//コマンドモードデータ      
    file_tree_data             file_tree_data; // ファイルツリーの形状、所有ツリー、項目の表示状態。
    edit_input_complete_data   edit_input_complete_data;//入力補完データ
    key_board_data             key_board_data; //入力関連データ
    int                        render_flags; // update_screen()へ渡す再描画要求。
    bool                       mylsp_use; // 起動引数でLSP使用を要求されたならtrue。
};

// 画面遷移履歴を返す。history_offsetが0なら現在、1なら直前。
// 範囲外ならscreen_state_log_error。
enum screen_state editor_get_screen_state_log(struct editor_state *state,
                                              int history_offset);

// 現在の画面状態を返す。履歴が空ならscreen_state_log_error。
enum screen_state editor_get_screen_state(struct editor_state *state);



// 画面遷移履歴へnext_stateを追加する。
// 同じ画面への連続遷移は記録せず、満杯なら最古を捨てる。
void editor_set_screen_state(struct editor_state *state,
                             enum screen_state next_state);

//編集ファイルのスクロール処理
int editor_scroll_logical_line(struct editor_state *state,int diff);




// 編集画面の行番号欄と本文の境界線を描く端点。
struct edit_screen_context {
    struct pos line_start_pos; // 境界線の始点(画面座標)。
    struct pos line_end_pos; // 境界線の終点(画面座標)。
};

// 新規ファイル作成ダイアログを配置するための画面中央座標。
struct ask_make_file_mode_context {
    int screen_center_y; // 画面中央のy座標(画面座標)。
    struct pos screen_center_pos; // 画面中央のx/y座標(画面座標)。
};


// 読み込んだ共有ライブラリのdlopenハンドル配列(_numが使用数、_allocate_numが確保数)。
typedef struct{
    void **dl_handles_list;
    size_t dl_handles_list_num;
    size_t dl_handles_list_allocate_num;
}DL_handle_data;

// 読込対象の共有ライブラリのパス配列(_numが使用数、_allocate_numが確保数)。
typedef struct{
    char **loading_dl_lib;
    size_t now_loading_lib_num;
    size_t now_loading_lib_allocate_num;
}DL_load_path_data;

// 設定プログラム(共有ライブラリ)の読込状態。パス配列とハンドル配列は同じ添字で対応する。
typedef struct{
  DL_load_path_data dl_load_path_data;
  DL_handle_data    dl_handle_data;
}loading_dl_data;


// 全画面の入力ハンドラへ渡す共有参照と、画面別の配置情報。
struct editor_input_context {
    WINDOW *win; // ncursesの標準描画先への借用ポインタ。
    MEVENT mouse_event; // 直近のマウスイベント。
    struct editor_state *state; // エディタ全体の状態への借用ポインタ。
    lsp_server_data lsp_server_data; // 起動中の言語サーバー一覧(所有)。未起動時は空。
    syntax syntax_data; // 構文着色状態と、その所有する着色情報。
    struct edit_screen_context edit_screen; // 編集画面の配置情報。
    struct ask_make_file_mode_context ask_make_file_mode; // 新規作成ダイアログの配置情報。
    struct start_menu_screen_context start_menu_screen; // スタートメニューの借用データ。
    user_key_settings user_keys; // 設定プログラム(外部)が登録したキー設定。
    loading_dl_data dl_data;
    MY_TXT_EDITOR_API editor_api;
};

// ファイルツリー表示中に編集領域を右へ寄せる列数を返す。非表示・枠未設定なら0。
int editor_filetree_offset(struct editor_state *state);

// ファイルツリーの表示状態に合わせて編集領域の左端と幅を決め直す。
// x_endは呼び出し側が決めた値をそのまま使う。
void editor_apply_write_area(struct editor_state *state);

// 区切り線の座標をwrite_areaに合わせる。state->input_ctxは設定済みであること。
void editor_sync_split_line(struct editor_state *state);

// 編集対象として扱える最大行数(0以上)を返す。
int editor_line_limit(struct editor_state *state);

// 画面へ描ける桁数を返す。バッファ容量とは無関係で、リサイズで変わる。
int editor_view_cols(struct editor_state *state);

// line行に確保済みの列数を返す。行が不正なら0。
int editor_line_cap(struct editor_state *state, int line);

// 左上(x,y)と幅w・高さhからboxを作る。範囲検査はしない。
struct box create_box(int x,int y,int w,int h);
// write_areaをstruct boxへ変換する。
struct box comb_write_possible_area_to_box(struct write_possible_area write_area);

// line行のセル配列先頭への借用ポインタを返す。不正ならNULL。
// 本文の再確保後は取得し直すこと。
wint_t *editor_line_cells(struct editor_state *state, int line);

// line行の確保容量と可視幅の小さい方を有効セル数として返す。
// 横スクロール未対応のため可視幅を上限とする。
int editor_col_limit(struct editor_state *state, int line);

// 保存されている画面上のカーソル座標(cursor.screen_pos)を返す。
struct pos get_screen_cursor_pos(struct editor_state *state);

// valueをmin以上max以下に丸める。
int editor_clamp_int(int value, int min, int max);

// line行のセル数を行容量の範囲へ丸めて返す。不正な行は0。
// 表示幅では制限しない(保存時も画面外のセルを含む)。
int editor_line_len(struct editor_state *state, int line);

// colをline行で有効なカーソル桁(0〜行末)へ丸める。
// 横スクロール未実装のため、長い行は可視幅で止める。
int editor_clamp_col(struct editor_state *state, int line, int col);

// 幅2以上の文字の継続セル上にある桁を文字の先頭へ戻す。
int editor_cursor_col_boundary(struct editor_state *state, int line, int col);

// colの直前の文字の先頭桁を返す。行頭なら0。
int editor_previous_char_col(struct editor_state *state, int line, int col);

// colの文字幅だけ進んだ次の文字境界を返す。行末を越えない。
int editor_next_char_col(struct editor_state *state, int line, int col);

// 論理カーソル位置から画面座標を計算して保持し、その座標を返す。
struct pos editor_cursor_screen_pos(struct editor_state *state);

// 論理カーソル位置を、書き込み領域左上を原点とする座標へ変換する。
struct pos editor_cursor_write_area_pos(struct editor_state *state);

// 現在の論理カーソル行(ファイル先頭が0)を返す。
int editor_cursor_logical_line_pos(struct editor_state *state);

// カーソル行が編集領域内に見えているなら0、見えていなければ1を返す。
int editor_cursor_is_visible(struct editor_state *state);

// cur_pos_push()/set_cur_pos()はeditor_mouse.hで宣言している。

// 論理カーソル位置から表示座標を計算して反映待ちへ積む。
void editor_push_cursor_screen_pos(struct editor_state *state);

// 論理カーソルをline行・colセルへ丸めずに書く。範囲は呼び出し側で保証する。
// 返り値: 成功0、stateがNULLかline・colが負なら-1。
int editor_set_cursor_unchecked(struct editor_state *state, int line, int col);

// 論理カーソルをline行・colセルへ移し、行範囲・可視幅・文字境界へ丸める。
// 有効行がなければ(0,0)。端末への反映はeditor_push_cursor_screen_posで行う。
void editor_set_cursor(struct editor_state *state, int line, int col);

// 論理カーソル行をdelta行動かし、列を移動先の行へ丸める。
// 返り値: 成功0、範囲外なら変更せず1。
int editor_move_cursor_line(struct editor_state *state, int delta);

#include "editor_draw.h"
#include "editor_file.h"
#include "editor_func.h"
#include "status_bar/status_bar.h"

// screen_state/editor_edit_screen.c
int editor_input_str(struct editor_state *state,wchar_t *str);

// main.c
int cur_pos_mg(struct pos mouse_pos,enum flags flags);
void my_mvaddstr(struct pos pos,char *str);

// editor_func.c
int get_write_screen_pos_chr(struct editor_state *state,struct pos pos,char *chr);


#endif
