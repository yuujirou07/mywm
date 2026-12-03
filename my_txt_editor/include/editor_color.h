#ifndef EDITOR_INIT_H_
#define EDITOR_INIT_H_



#include"editor.h"

// 256色端末用の色番号。256色未満では近い基本色に置き換える。
#define COLOR_LIGHT_GRAY_ 252 // 薄い白(明るい灰色)。

// 色ペア番号(init_curses_colorで登録済み)。0は端末の既定色なので使わない。
#define PAIR_TEXT_            1  // 本文・通常表示(白on黒)。
#define PAIR_ERROR_           2  // エラー表示(黒on赤)。
#define PAIR_SELECT_          3  // 選択行の反転表示(黒on白)。
#define PAIR_ACCENT_          4  // 設定画面などの強調(水色on黒)。
#define PAIR_FILETREE_SELECT_ 5  // ファイルツリーの選択行(黒on薄い白)。
#define PAIR_SYNTAX_BASE_     16 // 構文色の先頭。PAIR_SYNTAX_BASE_+syntax_typeが各分類のペア番号。


// 固定の色ペアを登録する。返り値: stateがNULLなら-1、それ以外は0。
int init_curses_color(struct editor_state *state);

// (x,y)から右へnセルの色ペアをpairに変える。文字と属性は保つ。
// 返り値: 成功0、nが0以下か読み取り失敗で-1。
int set_cell_color_pair(short pair,int x,int y,int n);

#endif