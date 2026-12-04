#ifndef EDITOR_TYPES_H_
#define EDITOR_TYPES_H_

#ifndef NUL_
    #define NUL_ '\0'
#endif

#ifndef WNUL_
    #define WNUL_ L'\0'
#endif

// 解析対象の言語。現在はコメント開始文字列の切り替えに使用する。
typedef enum{
    C, // C。
    CPP, // C++。
    PY, // Python。
    TS, // TypeScript。
    UNKNOWN, // 未対応言語。構文着色を適用しない。
}language;


// 上下左右の方向・辺(ステータスバーの表示側などに使う)。
typedef enum{
    TOP,
    BOTTOM,
    LEFT,
    RIGHT,
}side;


// 呼び出し側が定める座標系上の2次元位置。
struct pos {
    int x; // 横方向の位置。基準は使う構造体のコメントに従う(画面座標なら左端が0)。
    int y; // 縦方向の位置。基準は使う構造体のコメントに従う(画面座標なら上端が0)。
};

// 左上位置と、そこから右・下へ広がる矩形の大きさ。
struct box {
    struct pos pos; // 矩形の左上座標。
    int w; // 横幅。枠付きUIでは枠線を含む端末セル数。
    int h; // 高さ。枠付きUIでは枠線を含む端末行数。
};


// 値を保存する操作と取得する操作の指定。
enum flags{
    set, // 値を保存する。
    get, // 保存済みの値を取得する。
};


// 現在表示している画面・入力モード。
// 値×100が、その画面のkey_action_idの開始番号になる(例: 編集画面=1 → 100番台)。
// キー割り当て表(BUILTIN_BINDING_TABLES)の添字にもこの値をそのまま使う。
// そのため0は使わず、1から始める。
enum screen_state{
    edit_screen_mode         = 1, // 通常の編集画面。操作は100番台。
    filetree_screen_mode     = 2, // ファイルツリー画面。操作は200番台。
    file_browse_screen_mode  = 3, // ファイルブラウザ画面。操作は300番台。
    line_jump_mode           = 4, // 行ジャンプ番号入力中。操作は400番台。
    setting_screen_mode      = 5, // 設定画面。操作は500番台。
    editor_command_mode      = 6, // コマンド入力モード。操作は600番台。
    ask_make_file_mode       = 7, // 新規ファイル作成確認中。操作は700番台。
    start_menu_screen_mode   = 8, // start menu pluginの画面。キー割り当て表なし。
    error_screen_mode        = 9, // エラー表示画面。キー割り当て表なし。
    screen_state_log_error_mode = 10, // 指定された履歴位置が範囲外。
};

typedef enum screen_state screen_state;

// ファイルブラウザで判定した項目種別。
enum path_type{
    PATH_TYPE_FILE,  // 通常ファイル。
    PATH_TYPE_DIR,// ディレクトリ。
    PATH_TYPE_CHR, // キャラクタデバイス(S_ISCHR)。
    PATH_TYPE_BLK, // ブロックデバイス(S_ISBLK)。
    PATH_TYPE_FIFO,// 名前付きパイプ(S_ISFIFO)。
    PATH_TYPE_LNK, // シンボリックリンク(S_ISLNK)。statはリンク先を見るため、判定にはlstatが必要。
    PATH_TYPE_SOCK,// ソケット(S_ISSOCK)。
    PATH_TYPE_UNKOWN,// 種別を判定できない項目。
    PATH_TYPE_ERROR, // stat等の判定処理に失敗した状態。
};


#endif
