#ifndef SETTINGS_SCREEN_H_
#define SETTINGS_SCREEN_H_

#include <ncurses.h>
#include <wchar.h>
#include "editor_types.h"

struct editor_state;

// "[q]"のように囲み括弧を含めたキー表示の桁数。
#define SETTINGS_ITEM_KEY_WIDTH_ 3
// 設定項目の1列あたりの最小幅。これ未満になるくらいなら列を増やさない。
#define SETTINGS_ITEM_COLUMN_MIN_WIDTH_ 24
// 設定項目1列の最大幅。余った幅は左右の余白に回して中央に寄せる。
#define SETTINGS_ITEM_COLUMN_MAX_WIDTH_ 32
// 画面サイズをこの値で割った分を、枠の外側の余白として残す。
#define SETTINGS_SCREEN_MARGIN_DIV_ 5
// 設定画面の枠の最小サイズ。項目数で見た目が極端に変わらないようにする。
#define SETTINGS_SCREEN_MIN_W_ 44
#define SETTINGS_SCREEN_MIN_H_ 10
#define SETTINGS_INPUT_MAX_ 64 // 設定値入力欄の要素数。終端WNULを含む。
// 設定説明欄へ確保する最小幅（端末セル数）。描画側でも使う。
#define SETTINGS_EXPLATAION_BOX_MIN_W_ 12

// 設定画面で受け付ける値の型。
typedef enum{
    VALUE_TYPE_BOOL, // trueまたはfalse。
    VALUE_TYPE_INT, // 整数。
    VALUE_TYPE_STR, // 文字列。
    VALUE_TYPE_UNKNOWN, // 未対応またはJSONで判別できなかった型。
}settinge_value_type;


// 設定画面へ表示する1項目。nameとexplanationは設定画面が所有する。
typedef struct{
    const char *name; // 画面に表示する設定項目名のNUL終端文字列。
    wint_t key_code; // この項目を選択する入力キー。
    settinge_value_type value_type; // 入力値の解釈方法。
    const char *explanation; // 選択時に表示する説明のNUL終端文字列。
}settings_items_data;

// 設定画面の形状、項目配列、選択位置、編集中の値。
typedef struct{
    struct box box; // 設定一覧を描く外枠。
    settings_items_data *item_data; // この構造体が所有する設定項目の動的配列。
    int settings_item_data_num; // item_dataに格納済みの有効要素数。
    int settings_item_data_allocate_num; // item_dataへ確保済みの要素数。
    int select_line; // 先頭を0とする現在の選択項目番号。
    bool value_input_mode; // 選択項目の値を入力中ならtrue。
    wchar_t input_value[SETTINGS_INPUT_MAX_]; // 入力中のNUL終端ワイド文字列。
    int input_value_len; // input_valueに入っている終端を除く文字数。
}settings_screen_data;


int add_settings_screen_item(settings_screen_data *settings_screen_data,settings_items_data item_data);
int load_settings_screen_items(settings_screen_data *settings_screen_data);
void move_settings_select_line(settings_screen_data *settings_screen_data,int delta);
// 項目名の表示セル数を返す(最大255文字まで)。失敗なら-1。枠の計算と描画の両方から使う。
int settings_item_name_width(const char *name);
struct editor_input_context;
void set_settings_screen_box(struct editor_state *state);
// 描画は screen_state/settings_screen/settings_screen_draw.c が持つ。
void draw_settings_screen(struct editor_state *state);
int draw_settings_search_box(struct editor_state *state);
void draw_settings_explanation_box(struct editor_input_context *ctx);

#endif
