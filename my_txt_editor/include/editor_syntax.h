
#ifndef TXT_EDITOR_SYNTAX_H_
#define TXT_EDITOR_SYNTAX_H_


#include <stddef.h>
#include <wchar.h>
#include<stdint.h>
#include "editor_types.h"

struct editor_state;
struct editor_input_context;

// 着色の分類(予約語・リテラル・ヘッダー名・コメント・メソッド・型・変数)。
typedef enum{
    reserved_word, // 制御構文などの予約語。
    literal, // 二重引用符で囲まれた文字列。
    comment, // 行コメント。
    Method, // 通常の関数・メソッド呼出し。
    type, // 組込み型または登録済みの型名。
    operator, // 演算子。
    variable, // 変数として検出した識別子。
    declaration_keyword, // 宣言を開始するキーワード。
    character_literal, // 単一引用符で囲まれた文字。
    header_name, // include対象のヘッダー名。
    member_method, // '.'または'->'に続くメソッド。
}syntax_type;


// 1つの着色範囲と、その分類。
typedef struct{
    struct box area; // 本文表示領域内の範囲。pos.xとwはwint_t配列の添字と要素数、pos.yとhは行単位。
    syntax_type type; // 使用する色ペアを決める分類。
}syntax_data;

// 動的配列の所有者。利用終了時に呼び出し側がsyntax_dataをfreeする。
typedef struct{
    syntax_data *syntax_data; // 確保済み配列。解析時のreallocでアドレスが変わり得る。
    int syntax_list_num; // 有効な要素数。全体解析では再構築し、行解析では既存要素を部分更新する。
    int syntax_list_allocate_num; // 確保済みの要素数（バイト数ではない）。
}syntax_list_data;

// 言語設定と、表示領域を基準にした着色情報を保持する。
typedef struct syntax{
    language lang; // set_syntax_languageで設定する言語。init_syntaxでは変更しない。
    syntax_list_data syntax_list_data; // この構造体が所有する着色情報の配列と件数。
}syntax;

// 現在の言語で使用する行コメント開始文字列。文字列リテラルを借用し、解放しない。
extern const wchar_t *comment_ev_str;


// 解析言語と行コメント開始文字列を切り替える。既存の解析結果は変えない。
// 返り値: 成功0、NULLか範囲外の言語なら-1。
int set_syntax_language(language lang,syntax *syntax);

// line[pos]から辞書wordsの単語を単語境界付きで照合する。
// 返り値: 一致した単語の文字数。不一致・引数不正なら0。
int find_syntax_word(const wint_t *line,int line_len,int pos,
                     const wchar_t *const words[],size_t word_count);

// 表示中の本文を再解析して着色情報を作り直す(init_syntax()成功済みであること)。
// 返り値: 登録件数。失敗なら-1(途中までの結果は残る)。
int set_syntax_data(syntax *syntax,struct editor_state *state);


// 画面寸法分の着色配列を確保する。ncurses初期化後に呼び、配列は呼び出し側がfreeする。
// 返り値: 成功0、失敗-1。
int init_syntax(syntax *syntax);

// 構文分類用の色ペアを登録する。start_color()後に呼ぶ。色非対応なら何もしない。
void init_syntax_colors(void);

// 構文分類の色ペア番号を返す。init_syntax_colors()後に使う。
// 色非対応なら0、分類不正・ペア不足なら本文色。
short syntax_color_pair(syntax_type word_type);

// 本文領域を通常色に戻し、構文色を画面へ適用する。
// 返り値: 成功0、stateがNULLなら-1。
int apply_syntax_color(struct editor_state *state,syntax syntax);


// 識別子+空白+'('をメソッドとして登録する(予約語・型名は除き、.や->の後はmember_method)。
// 返り値: 成功0、追加失敗なら-1。
int scan_syntax_method(syntax *syntax,wint_t *line_st_ptr,int line_len,int view_cols,int h,syntax_type ethod);

// 行コメント開始文字列から表示行末までを登録する。返り値: 成功0、追加失敗-1。
int scan_syntax_comment(syntax *syntax,wint_t *line_st_ptr,
        int line_len,int view_cols,int h,syntax_type comment);


// 型名の後ろの識別子を変数として登録する(関数形式は除く)。返り値: 成功0、失敗-1。
int scan_syntax_variable(syntax *syntax,wint_t *line_st_ptr,
        int line_len,int view_cols,int h,syntax_type comment);

// 行頭#includeのヘッダー名を囲み文字ごと登録する。返り値: 成功0、失敗-1。
int scan_syntax_header_name(syntax *syntax,wint_t *line_st_ptr,
        int line_len,int view_cols,int h,syntax_type str_type);

// 文字列・文字リテラルを囲み文字ごと登録する。閉じていないものは登録しない。
// 返り値: 成功0、追加失敗なら-1。
int scan_syntax_literal(syntax *syntax,wint_t *line_st_ptr,
        int line_len,int view_cols,int h,syntax_type literal_type);

// 全着色範囲の画面相対行をyだけ動かす(正なら下)。画面外の範囲も残す。
// 返り値: 成功0、syntaxがNULLなら-1。
int move_syntax_pos_data(syntax *syntax,int y);

// 着色範囲をy行スクロールし、画面外の範囲を削除する。
// 返り値: 成功0、NULLかview_rowsが0以下なら-1。
int scroll_syntax_pos_data(syntax *syntax,int y,int view_rows);

// 表示行lineの着色情報だけを再解析する。
// 返り値: 更新後の登録件数。失敗なら-1。
int update_line_syntax_data(syntax *syntax,struct editor_state *state,int line);


void set_syntax_color_line(syntax *syntax,struct editor_state *state,uint16_t line,uint16_t size);

#endif
