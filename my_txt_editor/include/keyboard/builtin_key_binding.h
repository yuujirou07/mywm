
#ifndef BUILTIN_KEY_BINDING_H_
#define BUILTIN_KEY_BINDING_H_

#include <ncurses.h>
#include <wchar.h>
#include "editor_types.h"

// 組み込みキーバインドの定義。ここは「キー → 操作ID」のデータだけを持ち、
// 処理の実体は各画面の入力ハンドラが持つ。
// 外部(設定プログラム)が登録する割り当てはuser_key_settings側で別管理する。

// Ctrl+文字のキーコード。editor.hのCTRL_と同じ値だが、
// このヘッダを単体でインクルードできるよう別名で持つ。
#ifndef BIND_CTRL_
#define BIND_CTRL_(x) ((x) & 0x1f)
#endif

// 表で使うキー。
// get_wch()の戻り値と比較するため、印刷可能文字はwchar_t、制御キーはその値をそのまま持つ。
// ncursesのKEY_*は元からマクロなので、ここでは定義せずそのまま使う。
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

// Ctrl+文字。BIND_CTRL_と上の文字マクロを組み合わせて1つのキーとして扱う。
#define BIND_KEY_CTRL_H BIND_CTRL_(BIND_KEY_H) // 行ジャンプ/キャンセル。
#define BIND_KEY_CTRL_F BIND_CTRL_('f')        // ファイルブラウザ。
#define BIND_KEY_CTRL_N BIND_CTRL_('n')        // ファイルツリー表示/閉じる。
#define BIND_KEY_CTRL_S BIND_CTRL_('s')        // 保存。
#define BIND_KEY_CTRL_U BIND_CTRL_('u')        // コマンドモード。
#define BIND_KEY_CTRL_SPACE BIND_CTRL_(BIND_KEY_SPACE) // LSP補完要求(デバッグ用)。

// キーへ割り当てる操作ID。
// 画面ごとに同じキーでも意味が変わるため、画面を跨いで共有しない操作には接頭辞を付ける。
typedef enum{
    ACT_NONE = 0,

    // 全画面共通
    ACT_MOUSE,               // マウスイベントを現在の画面へ渡す。
    ACT_QUIT,                // 入力ループを終了する。

    // 編集画面(edit_screen_mode)
    ACT_BACKSPACE,           // カーソル左の1文字を行内・行跨ぎで削除する。
    ACT_INPUT_CHAR,          // 印刷可能文字を現在位置へ挿入する(既定経路)。
    ACT_ENTER,               // 行を分割して改行する。
    ACT_TAB,                 // インデントを挿入し補完候補を初期化する。
    ACT_CURSOR_UP,           // カーソルを1行上へ移す。
    ACT_CURSOR_DOWN,         // カーソルを1行下へ移す。
    ACT_CURSOR_LEFT,         // カーソルを1文字左へ移す。
    ACT_CURSOR_RIGHT,        // カーソルを1文字右へ移す。
    ACT_APPLY_COMPLETION,    // 選択中の補完候補を本文へ反映する。
    ACT_EDIT_RESTORE_CURSOR, // 非表示中に矢印を受けたとき、カーソル行を見える位置へ戻す。
    ACT_SAVE,                // 現在のバッファをファイルへ保存する。
    ACT_ENTER_LINE_JUMP,     // 行ジャンプ入力へ移る。
    ACT_ENTER_FILE_BROWSE,   // ファイルブラウザへ移る。
    ACT_ENTER_COMMAND_MODE,  // コマンド入力へ移る。
    ACT_SHOW_FILETREE,       // ファイルツリーを表示してフォーカスを移す。
    ACT_LSP_COMPLETION,      // 補完要求を言語サーバーへ送る(デバッグ用)。

    // ファイルツリー(file_tree_screen_mode)
    ACT_FT_SELECT_UP,        // 選択行を1つ上へ移す。
    ACT_FT_SELECT_DOWN,      // 選択行を1つ下へ移す。
    ACT_FT_OPEN_ITEM,        // 選択項目を開く(ディレクトリは開閉、ファイルは読込)。
    ACT_FT_ENTER_SEARCH,     // 検索モードへ入る。
    ACT_FT_LEAVE_SEARCH,     // 検索モードを抜ける。
    ACT_FT_CLOSE,            // ファイルツリーを閉じる。
    ACT_FT_WIDTH_SHRINK,     // ツリー幅を1桁縮める。
    ACT_FT_WIDTH_GROW,       // ツリー幅を1桁広げる。
    ACT_FT_SEARCH_INPUT_CHAR,// 検索文字列へ1文字追加する(既定経路)。
    ACT_FT_SEARCH_BACKSPACE, // 検索文字列の末尾1文字を消す。
    ACT_FT_SEARCH_CONFIRM,   // 検索文字列をパスとしてルートを変更する。

    // ファイルブラウザ(file_browse_screen_mode)
    ACT_FB_ENTER_EDIT,       // 編集画面へ戻る。
    ACT_FB_ENTER_PATH_INPUT, // パス入力モードへ入る。
    ACT_FB_LEAVE,            // 直前の画面(または起動元)へ戻る。
    ACT_FB_PARENT_DIR,       // 親ディレクトリへ移動する。
    ACT_FB_OPEN,             // 選択項目を開く(ディレクトリ移動またはファイル読込)。
    ACT_FB_SELECT_UP,        // 一覧の選択行を上へ移す。
    ACT_FB_SELECT_DOWN,      // 一覧の選択行を下へ移す。
    ACT_FB_PATH_CHAR,        // パス入力欄へ1文字追加する(既定経路)。
    ACT_FB_PATH_BACKSPACE,   // パス入力欄の末尾1文字を消す。
    ACT_FB_PATH_CONFIRM,     // パス入力欄の内容を確定する。

    // 行ジャンプ(line_jump_mode)
    ACT_JUMP_DIGIT,          // 行番号の数字を1桁追加する(既定経路)。
    ACT_JUMP_BACKSPACE,      // 入力済みの数字を1桁消す。
    ACT_JUMP_CANCEL,         // 行ジャンプを取り消して編集画面へ戻る。
    ACT_JUMP_CONFIRM,        // 入力した行番号へ移動する。

    // 設定画面(setting_screen_mode)
    ACT_SETTINGS_BACK,           // 直前の画面へ戻る。
    ACT_SETTINGS_UP,             // 選択項目を1つ上へ移す。
    ACT_SETTINGS_DOWN,           // 選択項目を1つ下へ移す。
    ACT_SETTINGS_EDIT_VALUE,     // 選択項目の値を編集する。
    ACT_SETTINGS_VALUE_CHAR,     // 値入力欄へ1文字追加する(既定経路)。
    ACT_SETTINGS_VALUE_BACKSPACE,// 値入力欄の末尾1文字を消す。
    ACT_SETTINGS_VALUE_CONFIRM,  // 値入力を終了する。

    // コマンドモード(editor_command_mode)
    ACT_CMD_INPUT_CHAR,      // コマンド文字列へ1文字追加する(既定経路)。
    ACT_CMD_BACKSPACE,       // コマンド文字列の末尾1文字を消す。
    ACT_CMD_EXECUTE,         // 入力中のコマンドを実行する。

    // 新規ファイル作成(ask_make_file_mode)
    ACT_MAKE_FILE_CHAR,      // ファイル名へ1文字追加する(既定経路)。
    ACT_MAKE_FILE_BACKSPACE, // ファイル名の末尾1文字を消す。
    ACT_MAKE_FILE_CONFIRM,   // 入力したパスでファイルを開く。

    ACT_NUM,
}key_action;

// 割り当てを有効にする追加条件。
// 同じ画面・同じキーでも、カーソル表示状態や検索モードの有無で動作が変わるため、
// 表の列として持つ。
typedef enum{
    BIND_ANY = 0,          // 画面が一致すれば常に有効。
    BIND_CURSOR_SHOWN,     // カーソル表示中だけ有効。
    BIND_CURSOR_HIDDEN,    // カーソル非表示中だけ有効。
    BIND_FT_SEARCH_OFF,    // ファイルツリーの検索モードでないときだけ有効。
    BIND_FT_SEARCH_ON,     // ファイルツリーの検索モード中だけ有効。
}key_binding_cond;

// 1件の割り当て。同じmode・cond・keyが複数ある場合は先頭を優先する。
typedef struct{
    screen_state mode;     // 有効にする画面。
    key_binding_cond cond; // 追加条件。
    wchar_t key;           // 対象のキー(get_wch()が返す値)。
    key_action action;     // 一致したときに実行する操作ID。
}key_binding;

// 組み込みの既定割り当て。
// 表に無い入力は各ハンドラの既定経路(文字入力など)が処理する。
static const key_binding BUILTIN_KEY_BINDINGS[] = {
    // ---- 全画面共通 ----
    { edit_screen_mode,        BIND_ANY, KEY_MOUSE, ACT_MOUSE },

    // ---- 編集画面 ----
    { edit_screen_mode, BIND_ANY,          BIND_KEY_CTRL_H,     ACT_ENTER_LINE_JUMP     },
    { edit_screen_mode, BIND_ANY,          BIND_KEY_CTRL_F,     ACT_ENTER_FILE_BROWSE   },
    { edit_screen_mode, BIND_ANY,          BIND_KEY_CTRL_S,     ACT_SAVE                },
    { edit_screen_mode, BIND_ANY,          BIND_KEY_CTRL_N,     ACT_SHOW_FILETREE       },
    { edit_screen_mode, BIND_ANY,          BIND_KEY_CTRL_U,     ACT_ENTER_COMMAND_MODE  },
    { edit_screen_mode, BIND_ANY,          BIND_KEY_CTRL_SPACE, ACT_LSP_COMPLETION      },
    { edit_screen_mode, BIND_ANY,          BIND_KEY_Q,          ACT_QUIT                },

    { edit_screen_mode, BIND_CURSOR_SHOWN, KEY_BACKSPACE, ACT_BACKSPACE },
    { edit_screen_mode, BIND_CURSOR_SHOWN, KEY_ENTER,     ACT_APPLY_COMPLETION },
    { edit_screen_mode, BIND_CURSOR_SHOWN, BIND_KEY_ENTER, ACT_APPLY_COMPLETION },
    { edit_screen_mode, BIND_CURSOR_SHOWN, BIND_KEY_CR,    ACT_APPLY_COMPLETION },
    { edit_screen_mode, BIND_CURSOR_SHOWN, BIND_KEY_TAB,   ACT_TAB },
    { edit_screen_mode, BIND_CURSOR_SHOWN, KEY_UP,        ACT_CURSOR_UP },
    { edit_screen_mode, BIND_CURSOR_SHOWN, KEY_DOWN,      ACT_CURSOR_DOWN },
    { edit_screen_mode, BIND_CURSOR_SHOWN, KEY_LEFT,      ACT_CURSOR_LEFT },
    { edit_screen_mode, BIND_CURSOR_SHOWN, KEY_RIGHT,     ACT_CURSOR_RIGHT },

    // カーソル非表示中の矢印は、移動ではなく行の表示復帰として扱う。
    { edit_screen_mode, BIND_CURSOR_HIDDEN, KEY_UP,    ACT_EDIT_RESTORE_CURSOR },
    { edit_screen_mode, BIND_CURSOR_HIDDEN, KEY_DOWN,  ACT_EDIT_RESTORE_CURSOR },
    { edit_screen_mode, BIND_CURSOR_HIDDEN, KEY_LEFT,  ACT_EDIT_RESTORE_CURSOR },
    { edit_screen_mode, BIND_CURSOR_HIDDEN, KEY_RIGHT, ACT_EDIT_RESTORE_CURSOR },

    // ---- ファイルツリー(通常モード) ----
    { filetree_screen_mode, BIND_FT_SEARCH_OFF, KEY_MOUSE,       ACT_MOUSE },
    { filetree_screen_mode, BIND_FT_SEARCH_OFF, BIND_KEY_J,      ACT_FT_SELECT_DOWN  },
    { filetree_screen_mode, BIND_FT_SEARCH_OFF, BIND_KEY_K,      ACT_FT_SELECT_UP    },
    { filetree_screen_mode, BIND_FT_SEARCH_OFF, KEY_ENTER,       ACT_FT_OPEN_ITEM    },
    { filetree_screen_mode, BIND_FT_SEARCH_OFF, BIND_KEY_ENTER,  ACT_FT_OPEN_ITEM    },
    { filetree_screen_mode, BIND_FT_SEARCH_OFF, BIND_KEY_I,      ACT_FT_ENTER_SEARCH },
    { filetree_screen_mode, BIND_FT_SEARCH_OFF, BIND_KEY_CTRL_N, ACT_FT_CLOSE        },
    { filetree_screen_mode, BIND_FT_SEARCH_OFF, BIND_KEY_CTRL_H, ACT_ENTER_LINE_JUMP },
    { filetree_screen_mode, BIND_FT_SEARCH_OFF, BIND_KEY_Q,      ACT_QUIT            },
    { filetree_screen_mode, BIND_FT_SEARCH_OFF, BIND_KEY_LT,     ACT_FT_WIDTH_SHRINK },
    { filetree_screen_mode, BIND_FT_SEARCH_OFF, KEY_LEFT,        ACT_FT_WIDTH_SHRINK },
    { filetree_screen_mode, BIND_FT_SEARCH_OFF, BIND_KEY_GT,     ACT_FT_WIDTH_GROW   },
    { filetree_screen_mode, BIND_FT_SEARCH_OFF, KEY_RIGHT,       ACT_FT_WIDTH_GROW   },

    // ---- ファイルツリー(検索モード) ----
    { filetree_screen_mode, BIND_FT_SEARCH_ON, KEY_MOUSE,       ACT_MOUSE },
    { filetree_screen_mode, BIND_FT_SEARCH_ON, BIND_KEY_ESC,    ACT_FT_LEAVE_SEARCH     },
    { filetree_screen_mode, BIND_FT_SEARCH_ON, KEY_BACKSPACE,   ACT_FT_SEARCH_BACKSPACE },
    { filetree_screen_mode, BIND_FT_SEARCH_ON, KEY_ENTER,       ACT_FT_SEARCH_CONFIRM   },
    { filetree_screen_mode, BIND_FT_SEARCH_ON, BIND_KEY_ENTER,  ACT_FT_SEARCH_CONFIRM   },
    { filetree_screen_mode, BIND_FT_SEARCH_ON, BIND_KEY_CR,     ACT_FT_SEARCH_CONFIRM   },
    { filetree_screen_mode, BIND_FT_SEARCH_ON, BIND_KEY_CTRL_N, ACT_FT_CLOSE            },

    // ---- ファイルブラウザ(選択モード) ----
    { file_browse_screen_mode, BIND_ANY, BIND_KEY_CTRL_F, ACT_FB_ENTER_EDIT       },
    { file_browse_screen_mode, BIND_ANY, BIND_KEY_I,      ACT_FB_ENTER_PATH_INPUT },
    { file_browse_screen_mode, BIND_ANY, BIND_KEY_TAB,    ACT_FB_LEAVE            },
    { file_browse_screen_mode, BIND_ANY, KEY_MOUSE,       ACT_MOUSE               },
    { file_browse_screen_mode, BIND_ANY, BIND_KEY_H,      ACT_FB_PARENT_DIR       },
    { file_browse_screen_mode, BIND_ANY, KEY_ENTER,       ACT_FB_OPEN             },
    { file_browse_screen_mode, BIND_ANY, BIND_KEY_ENTER,  ACT_FB_OPEN             },
    { file_browse_screen_mode, BIND_ANY, BIND_KEY_CR,     ACT_FB_OPEN             },
    { file_browse_screen_mode, BIND_ANY, BIND_KEY_SPACE,  ACT_FB_OPEN             },
    { file_browse_screen_mode, BIND_ANY, KEY_UP,          ACT_FB_SELECT_UP        },
    { file_browse_screen_mode, BIND_ANY, BIND_KEY_K,      ACT_FB_SELECT_UP        },
    { file_browse_screen_mode, BIND_ANY, KEY_DOWN,        ACT_FB_SELECT_DOWN      },
    { file_browse_screen_mode, BIND_ANY, BIND_KEY_J,      ACT_FB_SELECT_DOWN      },

    // ---- 行ジャンプ ----
    { line_jump_mode, BIND_ANY, KEY_BACKSPACE,   ACT_JUMP_BACKSPACE },
    { line_jump_mode, BIND_ANY, BIND_KEY_CTRL_H, ACT_JUMP_CANCEL    },
    { line_jump_mode, BIND_ANY, KEY_ENTER,       ACT_JUMP_CONFIRM   },
    { line_jump_mode, BIND_ANY, BIND_KEY_ENTER,  ACT_JUMP_CONFIRM   },
    { line_jump_mode, BIND_ANY, BIND_KEY_CR,     ACT_JUMP_CONFIRM   },
    { line_jump_mode, BIND_ANY, BIND_KEY_SPACE,  ACT_JUMP_CONFIRM   },

    // ---- 設定画面(選択モード) ----
    { setting_screen_mode, BIND_ANY, BIND_KEY_Q,     ACT_QUIT                },
    { setting_screen_mode, BIND_ANY, BIND_KEY_TAB,   ACT_SETTINGS_BACK       },
    { setting_screen_mode, BIND_ANY, KEY_UP,         ACT_SETTINGS_UP         },
    { setting_screen_mode, BIND_ANY, BIND_KEY_K,     ACT_SETTINGS_UP         },
    { setting_screen_mode, BIND_ANY, KEY_DOWN,       ACT_SETTINGS_DOWN       },
    { setting_screen_mode, BIND_ANY, BIND_KEY_J,     ACT_SETTINGS_DOWN       },
    { setting_screen_mode, BIND_ANY, KEY_ENTER,      ACT_SETTINGS_EDIT_VALUE },
    { setting_screen_mode, BIND_ANY, BIND_KEY_ENTER, ACT_SETTINGS_EDIT_VALUE },
    { setting_screen_mode, BIND_ANY, BIND_KEY_CR,    ACT_SETTINGS_EDIT_VALUE },

    // ---- コマンドモード ----
    { editor_command_mode, BIND_ANY, BIND_KEY_Q,        ACT_QUIT          },
    { editor_command_mode, BIND_ANY, KEY_BACKSPACE,     ACT_CMD_BACKSPACE },
    { editor_command_mode, BIND_ANY, KEY_ENTER,         ACT_CMD_EXECUTE   },

    // ---- 新規ファイル作成 ----
    { ask_make_file_mode, BIND_ANY, KEY_BACKSPACE,   ACT_MAKE_FILE_BACKSPACE },
    { ask_make_file_mode, BIND_ANY, KEY_ENTER,       ACT_MAKE_FILE_CONFIRM   },
    { ask_make_file_mode, BIND_ANY, BIND_KEY_ENTER,  ACT_MAKE_FILE_CONFIRM   },
    { ask_make_file_mode, BIND_ANY, BIND_KEY_CR,     ACT_MAKE_FILE_CONFIRM   },
    { ask_make_file_mode, BIND_ANY, BIND_KEY_SPACE,  ACT_MAKE_FILE_CONFIRM   },
};

// この表で表現できない入力。各ハンドラの既定経路として残す。
//   - 編集画面の印刷可能文字         → ACT_INPUT_CHAR
//   - ツリー検索モードの印刷可能文字 → ACT_FT_SEARCH_INPUT_CHAR
//   - ブラウザのパス入力モード       → ACT_FB_PATH_CHAR / ACT_FB_PATH_BACKSPACE / ACT_FB_PATH_CONFIRM
//   - 行ジャンプの数字 '0'〜'9'      → ACT_JUMP_DIGIT
//   - 設定画面の項目キー(key_code)   → 項目ごとに動的に決まるため表に置けない
//   - 設定画面の値入力モード         → ACT_SETTINGS_VALUE_CHAR / BACKSPACE / CONFIRM
//   - コマンドモードの英数字         → ACT_CMD_INPUT_CHAR
//   - 新規ファイル名の印刷可能文字   → ACT_MAKE_FILE_CHAR
//   - スタートメニュー               → プラグインが全て処理する

#endif
