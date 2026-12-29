
#ifndef BUILTIN_KEY_BINDING_H_
#define BUILTIN_KEY_BINDING_H_

#include <ncurses.h>
#include <wchar.h>
#include "editor_types.h"

// 組み込みキーバインド(キー→操作IDのデータのみ)。処理は各画面のハンドラが持つ。
// 設定プログラムが登録する割り当てはuser_key_settings側で別管理する。

// Ctrl+文字のキーコード。単体でincludeできるようeditor.hのCTRL_とは別名で持つ。
#ifndef BIND_CTRL_
#define BIND_CTRL_(x) ((x) & 0x1f)
#endif

// 表で使うキー。get_wch()の戻り値と比較する。ncursesのKEY_*はそのまま使う。
#define BIND_KEY_ESC   (27)  // Esc。editor.hのKEY_ESCと同じ値。
#define BIND_KEY_ENTER L'\n' // 改行キー。'\r'を受ける端末もあるため表では別途登録する。
#define BIND_KEY_CR    L'\r' // キャリッジリターン。
#define BIND_KEY_TAB   L'\t' // Tab。インデント挿入・画面復帰に使う。
#define BIND_KEY_SPACE L' '  // 空白。確定キーとして使う画面がある。

#define BIND_KEY_H L'h' // 上へ/親ディレクトリ。
#define BIND_KEY_I L'i' // 入力モード・検索モードへ入る。
#define BIND_KEY_J L'j' // 下へ。
#define BIND_KEY_K L'k' // 上へ。
#define BIND_KEY_Q L'q' // 終了。
#define BIND_KEY_LT L'<' // ツリー幅を縮める。
#define BIND_KEY_GT L'>' // ツリー幅を広げる。
#define BIND_KEY_L L'l'

#define BIND_KEY_UP KEY_UP
#define BIND_KEY_DOWN KEY_DOWN
#define BIND_KEY_LEFT KEY_LEFT
#define BIND_KEY_RIGTH KEY_RIGHT


// Ctrl+文字。
#define BIND_KEY_CTRL_H BIND_CTRL_(BIND_KEY_H) // 行ジャンプ/キャンセル。
#define BIND_KEY_CTRL_F BIND_CTRL_('f')        // ファイルブラウザ。
#define BIND_KEY_CTRL_N BIND_CTRL_('n')        // ファイルツリー表示/閉じる。
#define BIND_KEY_CTRL_S BIND_CTRL_('s')        // 保存。
#define BIND_KEY_CTRL_U BIND_CTRL_('u')        // コマンドモード。
#define BIND_KEY_CTRL_SPACE BIND_CTRL_(BIND_KEY_SPACE) // LSP補完要求(デバッグ用)。


// 操作ID。画面ごとにenumと値の範囲を分け、接頭辞で名前の衝突を避ける。
// 値は保存形式やログにも出るため、番号を変えないこと。

// どの画面のenum値でも格納できる操作IDの型。比較は各画面のディスパッチ関数が行う。
typedef int key_action_id;

// 全画面共通の操作(0〜)。
typedef enum{
    CMN_ACT_NONE  = 0, // 割り当てなし。
    CMN_ACT_MOUSE = 1, // マウスイベントを現在の画面へ渡す。
    CMN_ACT_QUIT  = 2, // 入力ループを終了する。
    CMN_ACT_NUM   = 3, // 共通操作の総数。操作としては使わない。
}common_action;

// 編集画面(edit_screen_mode)の操作(100〜)。
typedef enum{
    EDIT_ACT_BACKSPACE         = 100, // カーソル左の1文字を行内・行跨ぎで削除する。
    EDIT_ACT_INPUT_CHAR        = 101, // 印刷可能文字を現在位置へ挿入する(既定経路)。
    EDIT_ACT_ENTER             = 102, // 行を分割して改行する。
    EDIT_ACT_TAB               = 103, // インデントを挿入し補完候補を初期化する。
    EDIT_ACT_CURSOR_UP         = 104, // カーソルを1行上へ移す。
    EDIT_ACT_CURSOR_DOWN       = 105, // カーソルを1行下へ移す。
    EDIT_ACT_CURSOR_LEFT       = 106, // カーソルを1文字左へ移す。
    EDIT_ACT_CURSOR_RIGHT      = 107, // カーソルを1文字右へ移す。
    EDIT_ACT_APPLY_COMPLETION  = 108, // 選択中の補完候補を本文へ反映する。
    EDIT_ACT_RESTORE_CURSOR    = 109, // 非表示中に矢印を受けたとき、カーソル行を見える位置へ戻す。
    EDIT_ACT_SAVE              = 110, // 現在のバッファをファイルへ保存する。
    EDIT_ACT_ENTER_LINE_JUMP   = 111, // 行ジャンプ入力へ移る。
    EDIT_ACT_ENTER_FILE_BROWSE = 112, // ファイルブラウザへ移る。
    EDIT_ACT_ENTER_COMMAND     = 113, // コマンド入力へ移る。
    EDIT_ACT_SHOW_FILETREE     = 114, // ファイルツリーを表示してフォーカスを移す。
    EDIT_ACT_LSP_COMPLETION    = 115, // 補完要求を言語サーバーへ送る(デバッグ用)。
    EDIT_ACT_NUM               = 116, // 編集画面の操作の総数。操作としては使わない。
}edit_screen_action;

// ファイルツリー(file_tree_screen_mode)の操作(200〜)。
typedef enum{
    FT_ACT_SELECT_UP       = 200, // 選択行を1つ上へ移す。
    FT_ACT_SELECT_DOWN     = 201, // 選択行を1つ下へ移す。
    FT_ACT_OPEN_ITEM       = 202, // 選択項目を開く(ディレクトリは開閉、ファイルは読込)。
    FT_ACT_ENTER_SEARCH    = 203, // 検索モードへ入る。
    FT_ACT_LEAVE_SEARCH    = 204, // 検索モードを抜ける。
    FT_ACT_CLOSE           = 205, // ファイルツリーを閉じる。
    FT_ACT_WIDTH_SHRINK    = 206, // ツリー幅を1桁縮める。
    FT_ACT_WIDTH_GROW      = 207, // ツリー幅を1桁広げる。
    FT_ACT_SEARCH_INPUT_CHAR = 208, // 検索文字列へ1文字追加する(既定経路)。
    FT_ACT_SEARCH_BACKSPACE  = 209, // 検索文字列の末尾1文字を消す。
    FT_ACT_SEARCH_CONFIRM    = 210, // 検索文字列をパスとしてルートを変更する。
    FT_ACT_DIR_MEM_NAME_MOVE = 211, //ファイルツリーのディレクトリメンバの名前の表示位置を移動する
    FT_ACT_INPUT_CUR_MOVE    = 212,
    FT_ACT_NUM               = 213, // ファイルツリーの操作の総数。操作としては使わない
}filetree_action;

// ファイルブラウザ(file_browse_screen_mode)の操作(300〜)。
typedef enum{
    FB_ACT_ENTER_EDIT       = 300, // 編集画面へ戻る。
    FB_ACT_ENTER_PATH_INPUT = 301, // パス入力モードへ入る。
    FB_ACT_LEAVE            = 302, // 直前の画面(または起動元)へ戻る。
    FB_ACT_PARENT_DIR       = 303, // 親ディレクトリへ移動する。
    FB_ACT_OPEN             = 304, // 選択項目を開く(ディレクトリ移動またはファイル読込)。
    FB_ACT_SELECT_UP        = 305, // 一覧の選択行を上へ移す。
    FB_ACT_SELECT_DOWN      = 306, // 一覧の選択行を下へ移す。
    FB_ACT_PATH_CHAR        = 307, // パス入力欄へ1文字追加する(既定経路)。
    FB_ACT_PATH_BACKSPACE   = 308, // パス入力欄の末尾1文字を消す。
    FB_ACT_PATH_CONFIRM     = 309, // パス入力欄の内容を確定する。
    FB_ACT_NUM              = 310, // ファイルブラウザの操作の総数。操作としては使わない。
}file_browse_action;

// 行ジャンプ(line_jump_mode)の操作(400〜)。
typedef enum{
    JUMP_ACT_DIGIT     = 400, // 行番号の数字を1桁追加する(既定経路)。
    JUMP_ACT_BACKSPACE = 401, // 入力済みの数字を1桁消す。
    JUMP_ACT_CANCEL    = 402, // 行ジャンプを取り消して編集画面へ戻る。
    JUMP_ACT_CONFIRM   = 403, // 入力した行番号へ移動する。
    JUMP_ACT_NUM       = 404, // 行ジャンプの操作の総数。操作としては使わない。
}line_jump_action;

// 設定画面(setting_screen_mode)の操作(500〜)。
typedef enum{
    SET_ACT_BACK           = 500, // 直前の画面へ戻る。
    SET_ACT_UP             = 501, // 選択項目を1つ上へ移す。
    SET_ACT_DOWN           = 502, // 選択項目を1つ下へ移す。
    SET_ACT_EDIT_VALUE     = 503, // 選択項目の値を編集する。
    SET_ACT_VALUE_CHAR     = 504, // 値入力欄へ1文字追加する(既定経路)。
    SET_ACT_VALUE_BACKSPACE= 505, // 値入力欄の末尾1文字を消す。
    SET_ACT_VALUE_CONFIRM  = 506, // 値入力を終了する。
    SET_ACT_NUM            = 507, // 設定画面の操作の総数。操作としては使わない。
}settings_screen_action;

// コマンドモード(editor_command_mode)の操作(600〜)。
typedef enum{
    CMD_ACT_INPUT_CHAR = 600, // コマンド文字列へ1文字追加する(既定経路)。
    CMD_ACT_BACKSPACE  = 601, // コマンド文字列の末尾1文字を消す。
    CMD_ACT_EXECUTE    = 602, // 入力中のコマンドを実行する。
    CMD_ACT_NUM        = 603, // コマンドモードの操作の総数。操作としては使わない。
}command_mode_action;

// 新規ファイル作成(ask_make_file_mode)の操作(700〜)。
typedef enum{
    MKFILE_ACT_CHAR      = 700, // ファイル名へ1文字追加する(既定経路)。
    MKFILE_ACT_BACKSPACE = 701, // ファイル名の末尾1文字を消す。
    MKFILE_ACT_CONFIRM   = 702, // 入力したパスでファイルを開く。
    MKFILE_ACT_NUM       = 703, // 新規ファイル作成の操作の総数。操作としては使わない。
}make_file_action;

// 割り当てを有効にする追加条件。カーソル表示状態や検索モードで動作を変えるのに使う。
typedef enum{
    BIND_ANY          = 0, // 画面が一致すれば常に有効。
    BIND_CURSOR_SHOWN = 1, // カーソル表示中だけ有効。
    BIND_CURSOR_HIDDEN = 2, // カーソル非表示中だけ有効。
    BIND_FT_SEARCH_OFF = 3, // ファイルツリーの検索モードでないときだけ有効。
    BIND_FT_SEARCH_ON  = 4, // ファイルツリーの検索モード中だけ有効。
}key_binding_cond;

// 1件の割り当て。同じmode・cond・keyが複数ある場合は先頭を優先する。
typedef struct{
    screen_state mode;     // 有効にする画面。
    key_binding_cond cond; // 追加条件。
    wchar_t key;           // 対象のキー(get_wch()が返す値)。
    key_action_id action;  // 一致したときに実行する操作ID(画面ごとのenumのいずれか)。
}key_binding;

// 組み込みの既定割り当て。表に無い入力は各ハンドラの既定経路(文字入力など)が処理する。

// 編集画面(edit_screen_mode)
static const key_binding BUILTIN_EDIT_SCREEN_BINDINGS[] = {
    { edit_screen_mode, BIND_ANY, KEY_MOUSE, CMN_ACT_MOUSE },

    { edit_screen_mode, BIND_ANY,          BIND_KEY_CTRL_H,     EDIT_ACT_ENTER_LINE_JUMP   },
    { edit_screen_mode, BIND_ANY,          BIND_KEY_CTRL_F,     EDIT_ACT_ENTER_FILE_BROWSE },
    { edit_screen_mode, BIND_ANY,          BIND_KEY_CTRL_S,     EDIT_ACT_SAVE              },
    { edit_screen_mode, BIND_ANY,          BIND_KEY_CTRL_N,     EDIT_ACT_SHOW_FILETREE     },
    { edit_screen_mode, BIND_ANY,          BIND_KEY_CTRL_U,     EDIT_ACT_ENTER_COMMAND     },
    { edit_screen_mode, BIND_ANY,          BIND_KEY_CTRL_SPACE, EDIT_ACT_LSP_COMPLETION    },
    { edit_screen_mode, BIND_ANY,          BIND_KEY_Q,          CMN_ACT_QUIT               },

    { edit_screen_mode, BIND_CURSOR_SHOWN, KEY_BACKSPACE,  EDIT_ACT_BACKSPACE },
    { edit_screen_mode, BIND_CURSOR_SHOWN, KEY_ENTER,      EDIT_ACT_APPLY_COMPLETION },
    { edit_screen_mode, BIND_CURSOR_SHOWN, BIND_KEY_ENTER, EDIT_ACT_APPLY_COMPLETION },
    { edit_screen_mode, BIND_CURSOR_SHOWN, BIND_KEY_CR,    EDIT_ACT_APPLY_COMPLETION },
    { edit_screen_mode, BIND_CURSOR_SHOWN, BIND_KEY_TAB,   EDIT_ACT_TAB },
    { edit_screen_mode, BIND_CURSOR_SHOWN, KEY_UP,         EDIT_ACT_CURSOR_UP },
    { edit_screen_mode, BIND_CURSOR_SHOWN, KEY_DOWN,       EDIT_ACT_CURSOR_DOWN },
    { edit_screen_mode, BIND_CURSOR_SHOWN, KEY_LEFT,       EDIT_ACT_CURSOR_LEFT },
    { edit_screen_mode, BIND_CURSOR_SHOWN, KEY_RIGHT,      EDIT_ACT_CURSOR_RIGHT },

    // カーソル非表示中の矢印は、移動ではなく行の表示復帰として扱う。
    { edit_screen_mode, BIND_CURSOR_HIDDEN, KEY_UP,    EDIT_ACT_RESTORE_CURSOR },
    { edit_screen_mode, BIND_CURSOR_HIDDEN, KEY_DOWN,  EDIT_ACT_RESTORE_CURSOR },
    { edit_screen_mode, BIND_CURSOR_HIDDEN, KEY_LEFT,  EDIT_ACT_RESTORE_CURSOR },
    { edit_screen_mode, BIND_CURSOR_HIDDEN, KEY_RIGHT, EDIT_ACT_RESTORE_CURSOR },

};

// ファイルツリー(filetree_screen_mode)。通常モードと検索モードをcondで分ける。
static const key_binding BUILTIN_FILETREE_SCREEN_BINDINGS[] = {
    // 通常モード
    { filetree_screen_mode, BIND_FT_SEARCH_OFF, KEY_MOUSE,       CMN_ACT_MOUSE },
    { filetree_screen_mode, BIND_FT_SEARCH_OFF, BIND_KEY_J,      FT_ACT_SELECT_DOWN  },
    { filetree_screen_mode, BIND_FT_SEARCH_OFF, BIND_KEY_K,      FT_ACT_SELECT_UP    },
    { filetree_screen_mode, BIND_FT_SEARCH_OFF, KEY_ENTER,       FT_ACT_OPEN_ITEM    },
    { filetree_screen_mode, BIND_FT_SEARCH_OFF, BIND_KEY_ENTER,  FT_ACT_OPEN_ITEM    },
    { filetree_screen_mode, BIND_FT_SEARCH_OFF, BIND_KEY_I,      FT_ACT_ENTER_SEARCH },
    { filetree_screen_mode, BIND_FT_SEARCH_OFF, BIND_KEY_CTRL_N, FT_ACT_CLOSE        },
    { filetree_screen_mode, BIND_FT_SEARCH_OFF, BIND_KEY_CTRL_H, EDIT_ACT_ENTER_LINE_JUMP },
    { filetree_screen_mode, BIND_FT_SEARCH_OFF, BIND_KEY_Q,      CMN_ACT_QUIT        },
    { filetree_screen_mode, BIND_FT_SEARCH_OFF, BIND_KEY_LT,     FT_ACT_WIDTH_SHRINK },
    { filetree_screen_mode, BIND_FT_SEARCH_OFF, KEY_LEFT,       FT_ACT_WIDTH_SHRINK },
    { filetree_screen_mode, BIND_FT_SEARCH_OFF, BIND_KEY_GT,    FT_ACT_WIDTH_GROW   },
    { filetree_screen_mode, BIND_FT_SEARCH_OFF, KEY_RIGHT,      FT_ACT_WIDTH_GROW   },
    { filetree_screen_mode, BIND_FT_SEARCH_OFF, BIND_KEY_H,     FT_ACT_DIR_MEM_NAME_MOVE},
    { filetree_screen_mode, BIND_FT_SEARCH_OFF, BIND_KEY_L,     FT_ACT_DIR_MEM_NAME_MOVE},
    { filetree_screen_mode,  BIND_FT_SEARCH_OFF,BIND_KEY_UP,   FT_ACT_SELECT_UP},
    {filetree_screen_mode, BIND_FT_SEARCH_OFF,  BIND_KEY_DOWN,   FT_ACT_SELECT_DOWN,},
    // 検索モード
    { filetree_screen_mode, BIND_FT_SEARCH_ON, KEY_MOUSE,       CMN_ACT_MOUSE },
    { filetree_screen_mode, BIND_FT_SEARCH_ON, BIND_KEY_ESC,    FT_ACT_LEAVE_SEARCH     },
    { filetree_screen_mode, BIND_FT_SEARCH_ON, KEY_BACKSPACE,   FT_ACT_SEARCH_BACKSPACE },
    { filetree_screen_mode, BIND_FT_SEARCH_ON, KEY_ENTER,       FT_ACT_SEARCH_CONFIRM   },
    { filetree_screen_mode, BIND_FT_SEARCH_ON, BIND_KEY_ENTER,  FT_ACT_SEARCH_CONFIRM   },
    { filetree_screen_mode, BIND_FT_SEARCH_ON, BIND_KEY_CR,     FT_ACT_SEARCH_CONFIRM   },
    { filetree_screen_mode, BIND_FT_SEARCH_ON, BIND_KEY_CTRL_N, FT_ACT_CLOSE            },
    { filetree_screen_mode, BIND_FT_SEARCH_ON, BIND_KEY_LEFT,   FT_ACT_INPUT_CUR_MOVE   },
    {filetree_screen_mode,  BIND_FT_SEARCH_ON, BIND_KEY_RIGTH,  FT_ACT_INPUT_CUR_MOVE   },
};

// ファイルブラウザ(file_browse_screen_mode)
static const key_binding BUILTIN_FILE_BROWSE_SCREEN_BINDINGS[] = {
    { file_browse_screen_mode, BIND_ANY, BIND_KEY_CTRL_F, FB_ACT_ENTER_EDIT       },
    { file_browse_screen_mode, BIND_ANY, BIND_KEY_I,      FB_ACT_ENTER_PATH_INPUT },
    { file_browse_screen_mode, BIND_ANY, BIND_KEY_TAB,    FB_ACT_LEAVE            },
    { file_browse_screen_mode, BIND_ANY, KEY_MOUSE,       CMN_ACT_MOUSE           },
    { file_browse_screen_mode, BIND_ANY, BIND_KEY_H,      FB_ACT_PARENT_DIR       },
    { file_browse_screen_mode, BIND_ANY, KEY_ENTER,       FB_ACT_OPEN             },
    { file_browse_screen_mode, BIND_ANY, BIND_KEY_ENTER,  FB_ACT_OPEN             },
    { file_browse_screen_mode, BIND_ANY, BIND_KEY_CR,     FB_ACT_OPEN             },
    { file_browse_screen_mode, BIND_ANY, BIND_KEY_SPACE,  FB_ACT_OPEN             },
    { file_browse_screen_mode, BIND_ANY, KEY_UP,          FB_ACT_SELECT_UP        },
    { file_browse_screen_mode, BIND_ANY, BIND_KEY_K,      FB_ACT_SELECT_UP        },
    { file_browse_screen_mode, BIND_ANY, KEY_DOWN,        FB_ACT_SELECT_DOWN      },
    { file_browse_screen_mode, BIND_ANY, BIND_KEY_J,      FB_ACT_SELECT_DOWN      },
};

// 行ジャンプ(line_jump_mode)
static const key_binding BUILTIN_LINE_JUMP_BINDINGS[] = {
    { line_jump_mode, BIND_ANY, KEY_BACKSPACE,   JUMP_ACT_BACKSPACE },
    { line_jump_mode, BIND_ANY, BIND_KEY_CTRL_H, JUMP_ACT_CANCEL    },
    { line_jump_mode, BIND_ANY, KEY_ENTER,       JUMP_ACT_CONFIRM   },
    { line_jump_mode, BIND_ANY, BIND_KEY_ENTER,  JUMP_ACT_CONFIRM   },
    { line_jump_mode, BIND_ANY, BIND_KEY_CR,     JUMP_ACT_CONFIRM   },
    { line_jump_mode, BIND_ANY, BIND_KEY_SPACE,  JUMP_ACT_CONFIRM   },
};

// 設定画面(setting_screen_mode)
static const key_binding BUILTIN_SETTINGS_SCREEN_BINDINGS[] = {
    { setting_screen_mode, BIND_ANY, BIND_KEY_Q,     CMN_ACT_QUIT       },
    { setting_screen_mode, BIND_ANY, BIND_KEY_TAB,   SET_ACT_BACK       },
    { setting_screen_mode, BIND_ANY, KEY_UP,         SET_ACT_UP         },
    { setting_screen_mode, BIND_ANY, BIND_KEY_K,     SET_ACT_UP         },
    { setting_screen_mode, BIND_ANY, KEY_DOWN,       SET_ACT_DOWN       },
    { setting_screen_mode, BIND_ANY, BIND_KEY_J,     SET_ACT_DOWN       },
    { setting_screen_mode, BIND_ANY, KEY_ENTER,      SET_ACT_EDIT_VALUE },
    { setting_screen_mode, BIND_ANY, BIND_KEY_ENTER, SET_ACT_EDIT_VALUE },
    { setting_screen_mode, BIND_ANY, BIND_KEY_CR,    SET_ACT_EDIT_VALUE },
};

// コマンドモード(editor_command_mode)
static const key_binding BUILTIN_COMMAND_MODE_BINDINGS[] = {
    { editor_command_mode, BIND_ANY, BIND_KEY_Q,    CMN_ACT_QUIT      },
    { editor_command_mode, BIND_ANY, KEY_BACKSPACE, CMD_ACT_BACKSPACE },
    { editor_command_mode, BIND_ANY, KEY_ENTER,     CMD_ACT_EXECUTE   },
};

// 新規ファイル作成(ask_make_file_mode)
static const key_binding BUILTIN_MAKE_FILE_BINDINGS[] = {
    { ask_make_file_mode, BIND_ANY, KEY_BACKSPACE,  MKFILE_ACT_BACKSPACE },
    { ask_make_file_mode, BIND_ANY, KEY_ENTER,      MKFILE_ACT_CONFIRM   },
    { ask_make_file_mode, BIND_ANY, BIND_KEY_ENTER, MKFILE_ACT_CONFIRM   },
    { ask_make_file_mode, BIND_ANY, BIND_KEY_CR,    MKFILE_ACT_CONFIRM   },
    { ask_make_file_mode, BIND_ANY, BIND_KEY_SPACE, MKFILE_ACT_CONFIRM   },
};

// 画面1つ分の表と件数。
typedef struct{
    screen_state mode;          // この表が対象とする画面。
    const key_binding *bindings; // 表の先頭。
    int count;                  // 表の要素数。
}builtin_binding_table;

// 画面から表を引く一覧。添字をscreen_stateの値と一致させるため指定子で並べる。
// 表を持たない画面はbindings=NULL,count=0のままにする(指定子で書かない)。
// 画面を増やしたら1行足す。countはsizeofで求める。
#define BINDING_TABLE_ENTRY(screen, table) \
    { (screen), (table), (int)(sizeof(table) / sizeof((table)[0])) }

static const builtin_binding_table BUILTIN_BINDING_TABLES[] = {
    [edit_screen_mode]        = BINDING_TABLE_ENTRY(edit_screen_mode,        BUILTIN_EDIT_SCREEN_BINDINGS),
    [file_browse_screen_mode] = BINDING_TABLE_ENTRY(file_browse_screen_mode, BUILTIN_FILE_BROWSE_SCREEN_BINDINGS),
    [filetree_screen_mode]    = BINDING_TABLE_ENTRY(filetree_screen_mode,    BUILTIN_FILETREE_SCREEN_BINDINGS),
    [line_jump_mode]          = BINDING_TABLE_ENTRY(line_jump_mode,          BUILTIN_LINE_JUMP_BINDINGS),
    [ask_make_file_mode]      = BINDING_TABLE_ENTRY(ask_make_file_mode,      BUILTIN_MAKE_FILE_BINDINGS),
    [setting_screen_mode]     = BINDING_TABLE_ENTRY(setting_screen_mode,     BUILTIN_SETTINGS_SCREEN_BINDINGS),
    [editor_command_mode]     = BINDING_TABLE_ENTRY(editor_command_mode,     BUILTIN_COMMAND_MODE_BINDINGS),
};

// 上の一覧の要素数。
static const int BUILTIN_BINDING_TABLES_NUM =
    (int)(sizeof(BUILTIN_BINDING_TABLES) / sizeof(BUILTIN_BINDING_TABLES[0]));

// この表で表現できない入力。各ハンドラの既定経路として残す。
//   - 編集画面の印刷可能文字         → EDIT_ACT_INPUT_CHAR
//   - ツリー検索モードの印刷可能文字 → FT_ACT_SEARCH_INPUT_CHAR
//   - ブラウザのパス入力モード       → FB_ACT_PATH_CHAR / FB_ACT_PATH_BACKSPACE / FB_ACT_PATH_CONFIRM
//   - 行ジャンプの数字 '0'〜'9'      → JUMP_ACT_DIGIT
//   - 設定画面の項目キー(key_code)   → 項目ごとに動的に決まるため表に置けない
//   - 設定画面の値入力モード         → SET_ACT_VALUE_CHAR / SET_ACT_VALUE_BACKSPACE / SET_ACT_VALUE_CONFIRM
//   - コマンドモードの英数字         → CMD_ACT_INPUT_CHAR
//   - 新規ファイル名の印刷可能文字   → MKFILE_ACT_CHAR
//   - スタートメニュー               → プラグインが全て処理する

struct editor_input_context;
struct editor_state;

int key_input_event_handle(struct editor_input_context *ctx,screen_state state,wchar_t wchr);

int check_func_to_action_mapping_table(screen_state scr_state,key_action_id *action_offset,size_t *action_range);

int key_check_ivent_condition(const struct editor_state *state,screen_state scr_state,key_binding binding);

int key_action_dispatch_by_screen(struct editor_input_context *ctx,wchar_t wchr,screen_state scr_state,key_action_id action_id);
#endif
