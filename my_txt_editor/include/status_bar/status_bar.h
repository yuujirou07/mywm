#ifndef TXT_EDITOR_STATUS_BAR_H_
#define TXT_EDITOR_STATUS_BAR_H_

#include <ncurses.h>
#include "editor_types.h"

// ステータスバー関連の処理。描画はstatus_bar_draw.c、配置と共通座標はstatus_bar_layout.c。
// state->status_barが指す実体はmain()が所有し、ここでは読み書きするだけで解放しない。

struct editor_state;

// --- status_bar_draw.c ---
// 横線と区切りの接続部を描く。
void draw_status_bar_line(struct editor_state *state,struct box status_bar);
// 中央に開いているファイル名を描く。
void draw_status_bar_path(struct editor_state *state);
// 右端に現在行と総行数を描く。winは現在未使用。
void draw_line_status(struct editor_state *state,WINDOW *win);
// 上辺と左右端を空白で消す(下辺は消さない)。返り値: 常に0。
int clear_status_bar_outline(struct editor_state *state);

// --- status_bar_layout.c ---
// state->status_barへboxを値コピーする。範囲検査・再描画要求はしない。返り値: 常に0。
int set_status_bar_size(struct editor_state *state,struct box box);
// バーへ文字を描く行(プロンプト行)のy座標を返す。
// 上端配置ならバーの1行上、下端配置ならバーの行そのもの。
int status_bar_prompt_y(const struct editor_state *state);

#endif
