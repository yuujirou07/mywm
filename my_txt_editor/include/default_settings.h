#ifndef DEFALT_SETTINGS_H_
#define DEFALT_SETTINGS_H_

#include "editor_icon.h"
#include "input_complete.h"
#include<ncurses.h>
#include<editor_types.h>
#include <stddef.h>

#define MAX_LINES_    1000 // 初期設定で扱う最大行数。
#define MAX_LINE_SIZE_ 1024 // ファイル読込み時の1行バッファ長。
#define LINE_NUMBER_SPACE_ 4 // 行番号表示へ確保する端末セル数。
#define INDENT_RANGE_ 8 // Tab入力1回で挿入する空白数。
#define JMP_SET_CUR_POS_ 10 // 行ジャンプ後のカーソル位置として保持する既定値。
#define DEFAULT_LOAD_LINE_SIZE_ 9999 // 読み込める論理行数の既定上限。
#define LOAD_BUFFER_LINES_ 100 // 編集バッファへ最初に確保する行数。
#define SHOW_STATUS_BAR_ true // ステータスバーを表示する既定値。
#define DEFAULT_DRAW_SPLIT_LINE_ 1 // 行番号欄と本文の境界線を描く既定値。
#define DEFAULT_STATUS_BAR_SIDE_ top // ステータスバーを置く既定の画面端。
#define JUMP_LINE_NUM_DIGITS_ 4 // 行ジャンプ欄へ入力できる最大桁数。
#define DEFAULT_ASK_MAKE_FILE_ 1 // 未作成ファイルを開く際に作成確認を出す既定値。
#define DEFAULT_PATH_NAME_MAX_SIZE_ PATH_MAX // ファイルパス配列の要素数。
#define DEFAULT_FILE_SELECT_SCENE_LIGHTING_ true // ファイル選択行を反転表示する既定値。
#define DEFAULT_SHOW_START_MENU_ true // 起動時にスタートメニューを表示する既定値。
#define DEFAULT_LSP_PROCESS_LAUNCH_STARTUP_EDITOR_ true // 起動時にLSPを開始する既定値。
#define DEFAULT_EPOLL_TIME_OUT_MS_ 16 // LSPイベント待機の既定時間（ミリ秒）。
#define DEFAULT_LSP_USE_ true // LSP連携を有効にする既定値。
#define DEFAULT_USE_ICON_ false // ファイル種別アイコンを表示する既定値。
#define DEFAULT_BUILT_IN_SYNTAX_ true // 組込み構文着色を有効にする既定値。
#define DEFAULT_EDITOR_SCROLL_SENSITIVITY_ 1 // マウスホイール1回あたりのスクロール行数の既定値。

#define DEFAULT_AUTO_COMPLETE_ true // 自動補完を有効にする既定値。
#define DEFAULT_AUTO_COMPLETE_WINDOW_ true // 補完候補ウィンドウを表示する既定値。
#define DEFAULT_AUTO_COMPLETE_WINDOW_WIDTH_ 12 // 候補ウィンドウの既定幅（端末セル数）。
#define DEFAULT_AUTO_COMPLETE_WINDOW_HEIGHT_ 7 // 候補ウィンドウの既定高さ（端末行数）。
#define DEFAULT_AUTO_COMPLETE_POSITION_MODE_ EDIT_COMP_TRACKING // 候補ウィンドウを入力位置に追従させる既定値。

// 画面レイアウト比率（画面寸法をこの値で割って枠の大きさ・位置を決める）。
#define FILE_BROWSE_WIDTH_DIV_ 3 // ブラウザ幅 = 画面幅 / この値。
#define FILE_BROWSE_HEIGHT_DIV_ 2 // ブラウザ高 = 画面高 / この値。
#define FILE_BROWSE_TOP_DIV_ 4 // ブラウザ上端 = 画面高 / この値。
#define FILETREE_WIDTH_DIV_ 10 // ツリー幅 = 画面幅 / この値。
#define FILETREE_SEARCH_BOX_HEIGHT_ 1 // ツリー下端に置く検索欄の端末行数。

// 編集画面を組み立てる最小画面寸法。これ未満の間は警告だけを表示する。
#define SCREEN_MIN_WIDTH_ 61
#define SCREEN_MIN_HEIGHT_ 25
#define SETTINGS_STR_(x) #x
#define SETTINGS_STR(x) SETTINGS_STR_(x)
#define SCREEN_MIN_SIZE_MSG_ "Please set the dimensions to at least " \
    SETTINGS_STR(SCREEN_MIN_WIDTH_) " by " SETTINGS_STR(SCREEN_MIN_HEIGHT_) " cells."

#define DEFAULT_SETTINGS_LANGUAGE_ 2

#define DEFAULT_USE_KEY_LOG_ true
#define DEFAULT_KEY_LOG_BUFFER_SIZE_ 2048

#define DEFAULT_LSP_LANGUAGE_ "" // 起動対象の言語サーバー名の既定値。空なら未指定。
#define DEFAULT_EDITOR_SETTINGS_PROGRAM_ENABLED_ true // 設定プログラムを使う既定値。
#define DEFAULT_EDITOR_SETTINGS_PROGRAM_LANGUAGE_ editor_settings_program_lang_UNKNOWN // 設定プログラムの言語の既定値。
#define DEFAULT_EDITOR_SETTINGS_PROGRAM_SO_PATH_ "so_file/settings.so" // 設定プログラムの既定パス(editor_settings/からの相対)。



// 設定JSONのキーをまとめたID。NONEは未設定を表す。
typedef enum :uint32_t
{
    // ルートキー
    ROOT_KEY_BUFFER,
    ROOT_KEY_DISPLAY,
    ROOT_KEY_EDITOR,
    ROOT_KEY_AUTO_COMPLETE,
    ROOT_KEY_KEY_LOG,
    ROOT_KEY_SETTINGS_LANGUAGE,
    ROOT_KEY_LSP,
    ROOT_KEY_SETTINGS_PROGRAM,
    ROOT_KEY_EDITOR_SCROLL_SENSITIVITY,
    // bufferセクションのキー
    BUFFER_KEY_MAX_LINES,
    BUFFER_KEY_MAX_LINE_SIZE,
    BUFFER_KEY_DEFAULT_LOAD_LINE_SIZE,
    BUFFER_KEY_LOAD_BUFFER_LINES,
    // displayセクションのキー
    DISPLAY_KEY_LINE_NUMBER_SPACE,
    DISPLAY_KEY_SHOW_STATUS_BAR,
    DISPLAY_KEY_STATUS_BAR_SIDE,
    DISPLAY_KEY_DRAW_SPLIT_LINE,
    DISPLAY_KEY_SHOW_START_MENU,
    DISPLAY_KEY_USE_ICON,
    // editorセクションのキー
    EDITOR_KEY_INDENT_RANGE,
    EDITOR_KEY_JMP_SET_CUR_POS,
    EDITOR_KEY_BUILT_IN_SYNTAX,
    EDITOR_KEY_AUTO_COMPLETE,
    // auto_completeセクションのキー
    AUTO_COMPLETE_KEY_ENABLED,
    AUTO_COMPLETE_KEY_WINDOW,
    // 補完ウィンドウ設定のキー
    WINDOW_KEY_SHOW,
    WINDOW_KEY_WIDTH,
    WINDOW_KEY_HEIGHT,
    WINDOW_KEY_POSITION_MODE,
    // key_logセクションのキー
    KEY_LOG_KEY_ENABLED,
    KEY_LOG_KEY_BUFFER_SIZE,
    // lspセクションのキー
    LSP_KEY_LAUNCH_STARTUP_EDITOR,
    LSP_KEY_EPOLL_TIMEOUT_MS,
    // 設定プログラム設定のキー
    EDITOR_SETTINGS_PROGRAM_ENABLED,
    EDITOR_SETTINGS_PROGRAM_LANGUAGE,

}_JSON_KEY_ID;




// 設定JSONのキーが持つ値の型。
typedef enum :uint8_t
{
    JSON_VALUE_TYPE_BOOL = 0, // trueまたはfalse。
    JSON_VALUE_TYPE_INT,      // 整数。
    JSON_VALUE_TYPE_STR,      // 文字列。
    JSON_VALUE_TYPE_OBJECT,   // オブジェクト(セクションや入れ子の設定)。
    JSON_VALUE_TYPE_ARRAY,    // 配列。
    JSON_VALUE_TYPE_UNKNOWN,  // 複数の型を取り得るキーや未対応の型。
}_JSON_VALUE_TYPE;

typedef struct{
    _JSON_VALUE_TYPE value_type_t;
    _JSON_KEY_ID JsonKeyID;
    const char *KeyStr;
}JSON_SCHEMA;


// _JSON_KEY_IDの添字でJSONのキー情報を引く表。
static const JSON_SCHEMA SETTINGS_JSON_SCHEMA[] = {
    [ROOT_KEY_BUFFER]                    = {JSON_VALUE_TYPE_OBJECT, ROOT_KEY_BUFFER, "buffer"},
    [ROOT_KEY_DISPLAY]                   = {JSON_VALUE_TYPE_OBJECT, ROOT_KEY_DISPLAY, "display"},
    [ROOT_KEY_EDITOR]                    = {JSON_VALUE_TYPE_OBJECT, ROOT_KEY_EDITOR, "editor"},
    [ROOT_KEY_AUTO_COMPLETE]             = {JSON_VALUE_TYPE_OBJECT, ROOT_KEY_AUTO_COMPLETE, "auto_complete"},
    [ROOT_KEY_KEY_LOG]                   = {JSON_VALUE_TYPE_OBJECT, ROOT_KEY_KEY_LOG, "key_log"},
    [ROOT_KEY_SETTINGS_LANGUAGE]         = {JSON_VALUE_TYPE_STR, ROOT_KEY_SETTINGS_LANGUAGE, "settings_language"},
    [ROOT_KEY_LSP]                       = {JSON_VALUE_TYPE_OBJECT, ROOT_KEY_LSP, "lsp"},
    [ROOT_KEY_SETTINGS_PROGRAM]          = {JSON_VALUE_TYPE_OBJECT, ROOT_KEY_SETTINGS_PROGRAM, "editor_settings_program"},
    [ROOT_KEY_EDITOR_SCROLL_SENSITIVITY] = {JSON_VALUE_TYPE_INT, ROOT_KEY_EDITOR_SCROLL_SENSITIVITY, "editor_scroll_sensitivity"},
    [BUFFER_KEY_MAX_LINES]               = {JSON_VALUE_TYPE_INT, BUFFER_KEY_MAX_LINES, "max_lines"},
    [BUFFER_KEY_MAX_LINE_SIZE]           = {JSON_VALUE_TYPE_INT, BUFFER_KEY_MAX_LINE_SIZE, "max_line_size"},
    [BUFFER_KEY_DEFAULT_LOAD_LINE_SIZE]  = {JSON_VALUE_TYPE_INT, BUFFER_KEY_DEFAULT_LOAD_LINE_SIZE, "default_load_line_size"},
    [BUFFER_KEY_LOAD_BUFFER_LINES]       = {JSON_VALUE_TYPE_INT, BUFFER_KEY_LOAD_BUFFER_LINES, "load_buffer_lines"},
    [DISPLAY_KEY_LINE_NUMBER_SPACE]      = {JSON_VALUE_TYPE_INT, DISPLAY_KEY_LINE_NUMBER_SPACE, "line_number_space"},
    [DISPLAY_KEY_SHOW_STATUS_BAR]        = {JSON_VALUE_TYPE_BOOL, DISPLAY_KEY_SHOW_STATUS_BAR, "show_status_bar"},
    [DISPLAY_KEY_STATUS_BAR_SIDE]        = {JSON_VALUE_TYPE_STR, DISPLAY_KEY_STATUS_BAR_SIDE, "status_bar_side"},
    [DISPLAY_KEY_DRAW_SPLIT_LINE]        = {JSON_VALUE_TYPE_BOOL, DISPLAY_KEY_DRAW_SPLIT_LINE, "draw_split_line"},
    [DISPLAY_KEY_SHOW_START_MENU]        = {JSON_VALUE_TYPE_BOOL, DISPLAY_KEY_SHOW_START_MENU, "show_start_menu"},
    [DISPLAY_KEY_USE_ICON]               = {JSON_VALUE_TYPE_BOOL, DISPLAY_KEY_USE_ICON, "use_icon"},
    [EDITOR_KEY_INDENT_RANGE]            = {JSON_VALUE_TYPE_INT, EDITOR_KEY_INDENT_RANGE, "indent_range"},
    [EDITOR_KEY_JMP_SET_CUR_POS]         = {JSON_VALUE_TYPE_INT, EDITOR_KEY_JMP_SET_CUR_POS, "jmp_set_cur_pos"},
    [EDITOR_KEY_BUILT_IN_SYNTAX]         = {JSON_VALUE_TYPE_BOOL, EDITOR_KEY_BUILT_IN_SYNTAX, "built_in_syntax"},
    [EDITOR_KEY_AUTO_COMPLETE]           = {JSON_VALUE_TYPE_UNKNOWN, EDITOR_KEY_AUTO_COMPLETE, "auto_complete"},
    [AUTO_COMPLETE_KEY_ENABLED]          = {JSON_VALUE_TYPE_BOOL, AUTO_COMPLETE_KEY_ENABLED, "enabled"},
    [AUTO_COMPLETE_KEY_WINDOW]           = {JSON_VALUE_TYPE_OBJECT, AUTO_COMPLETE_KEY_WINDOW, "window"},
    [WINDOW_KEY_SHOW]                    = {JSON_VALUE_TYPE_BOOL, WINDOW_KEY_SHOW, "show"},
    [WINDOW_KEY_WIDTH]                   = {JSON_VALUE_TYPE_INT, WINDOW_KEY_WIDTH, "width"},
    [WINDOW_KEY_HEIGHT]                  = {JSON_VALUE_TYPE_INT, WINDOW_KEY_HEIGHT, "height"},
    [WINDOW_KEY_POSITION_MODE]           = {JSON_VALUE_TYPE_STR, WINDOW_KEY_POSITION_MODE, "position_mode"},
    [KEY_LOG_KEY_ENABLED]                = {JSON_VALUE_TYPE_BOOL, KEY_LOG_KEY_ENABLED, "enabled"},
    [KEY_LOG_KEY_BUFFER_SIZE]            = {JSON_VALUE_TYPE_INT, KEY_LOG_KEY_BUFFER_SIZE, "buffer_size"},
    [LSP_KEY_LAUNCH_STARTUP_EDITOR]      = {JSON_VALUE_TYPE_BOOL, LSP_KEY_LAUNCH_STARTUP_EDITOR, "launch_startup_editor"},
    [LSP_KEY_EPOLL_TIMEOUT_MS]           = {JSON_VALUE_TYPE_INT, LSP_KEY_EPOLL_TIMEOUT_MS, "epoll_timeout_ms"},
    [EDITOR_SETTINGS_PROGRAM_ENABLED]    = {JSON_VALUE_TYPE_BOOL, EDITOR_SETTINGS_PROGRAM_ENABLED, "enabled"},
    [EDITOR_SETTINGS_PROGRAM_LANGUAGE]   = {JSON_VALUE_TYPE_STR, EDITOR_SETTINGS_PROGRAM_LANGUAGE, "language"},
};




// 設定ファイルや補完で扱う言語の種別。LANG_NUMは言語数を表す番兵。
typedef enum{
    settings_lang_C        = 0,
    settings_lang_LUA      = 1,
    settings_lang_UNKNOWN  = 2,
    settings_lang_LANG_NUM = 3,
}settings_lang;


// 設定プログラムの記述言語の種別。LANG_NUMは言語数を表す番兵。
typedef enum{
    editor_settings_program_lang_C = 0,
    editor_settings_program_lang_LUA = 1,
    editor_settings_program_lang_UNKNOWN = 2,
    editor_settings_program_lang_LANG_NUM = 3,
}editor_settings_program_lang;


static const char *const SETTINGS_LANGUAGE_JSON_KEY_STR[] =
    {
        "c",
        "lua",
        "unknown",
    };

// 端末カーソルの形状。値はDECSCUSRの形状番号で、terminfoのSsへそのまま渡せる。
typedef enum{
    CURSOR_INPUT_MODE   = 6, // 縦棒。
    CURSOR_NORMAL_MODE  = 2, // ブロック。
    CURSOR_DEFAULT_MODE = 0, // 端末既定。
}CURSOR_MODE;


// 端末カーソルの形状制御文字列。CURSOR_MODEの値を添字に引く。
static const char *const CURSOR_SHAPE[] = 
    {
        [CURSOR_INPUT_MODE]   = "\033[6 q",
        [CURSOR_NORMAL_MODE]  = "\033[2 q",
        [CURSOR_DEFAULT_MODE] = "\033[0 q",
    };



static const char *const CURSOR_COLOR_ESC[] = 
    {
        "\033]12;#ffffff\a",
        "\033]112\a",
    };


// 端末カーソルの色。CURSOR_COLOR_ESCの添字。
typedef enum{
    CURSOR_COLOR_WHITE   = 0,
    CURSOR_COLOR_DEFAULT = 1,
}CURSOR_COLOR;



settings_lang comb_str_to_lang(char *str);
editor_settings_program_lang comb_str_to_program_lang(char *str);




// LSPの有効状態、起動方法、ポーリング条件を保持する設定。
struct lsp_settings_data{
    bool lsp_use; // LSPとの送受信を行うならtrue。
    bool lsp_launch_startup_editor; // エディタ起動時に言語サーバーを開始するならtrue。
    int lsp_epoll_timeout_ms; // epoll_wait()の待機時間（ミリ秒）。
    char lsp_language[32]; // 起動対象の言語サーバー名を保持するNUL終端文字列。
};

// 自動補完と候補ウィンドウの表示設定。
typedef struct{
    bool auto_complete_enabled; // 自動補完機能を有効にするならtrue。
    bool auto_complete_window_enable; // 候補ウィンドウを表示するならtrue。
    struct pos auto_complete_window_size; // x=幅、y=高さ。どちらも枠を含む端末セル数。
    EDIT_COMPLETE_POSITION_MODE auto_complete_position_mode; // JSONのwindow.position_modeを列挙値で保持する。
}auto_complete_settings_data;


// キー履歴の記録設定。
typedef struct{
    bool use_key_log; // キー履歴を記録するならtrue。
    size_t key_log_buffer_size; // 記録する最大件数。設定JSONでは1〜65535。
}key_log_settings;


// 設定プログラムの有効可否と言語をまとめた設定。
typedef struct{
    bool enabled;
    editor_settings_program_lang language;
}editor_settings_program_data;

// 既定値と設定JSONを統合した、実行中のエディタ設定。
struct editor_settings{
    int max_lines; // 扱う最大行数として保持する設定値。
    int max_line_size; // ファイル読込み時の1行バッファ長。
    int line_number_space; // 行番号欄へ確保する端末セル数。
    int indent_range; // Tab入力1回で挿入する空白数。
    int jmp_set_cur_pos; // 行ジャンプ後のカーソル位置として保持する設定値。
    int default_load_line_size; // 読込みと行管理配列に使う論理行数の上限。
    int load_buffer_lines; // 編集バッファへ最初に確保する行数。
    int bar_side_state; // enum status_bar_sideの値。
    bool show_status_bar; // ステータスバーを表示するならtrue。
    bool draw_split_line; // 行番号欄と本文の境界線を描くならtrue。
    bool ask_make_file; // 未作成ファイルを開く際に作成確認を出すならtrue。
    bool show_start_menu; // 起動時にスタートメニューを表示するならtrue。
    bool file_select_scene_lighting; // ファイルブラウザの選択行を反転表示するならtrue。
    bool use_icon; // ファイル種別アイコンを表示するならtrue。
    bool built_in_syntax; // 組込み構文着色を使うならtrue。
    int editor_scroll_sensitivity; // マウスホイール1回あたりのスクロール行数。
    auto_complete_settings_data auto_complete_settings_data; // 自動補完の設定一式。
    key_log_settings key_log_settings;
    struct lsp_settings_data lsp; // LSP連携の設定一式。
    icon_data icon_data; // 読み込んだ拡張子別アイコン配列を所有する。
    settings_lang settings_lang;
    editor_settings_program_data editor_settings_program;
};






#endif 
