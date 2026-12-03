

#include<stdlib.h>

#include"editor_color.h"

int init_curses_color(struct editor_state *state){

    if(state == NULL){
        return -1;
    }
    start_color();

    // カラー非対応か、色ペア数が足りなければ色を付けない
    if (!has_colors() || COLOR_PAIRS <= PAIR_SYNTAX_BASE_) {
        return 0;
    }

    // 薄い白は256色端末だけ。それ以外は基本色の白で代用する。
    const short light_gray = (COLORS >= 256) ? COLOR_LIGHT_GRAY_ : COLOR_WHITE;

    init_pair(PAIR_TEXT_,COLOR_WHITE,COLOR_BLACK);
    init_pair(PAIR_ERROR_,COLOR_BLACK,COLOR_RED);
    init_pair(PAIR_SELECT_,COLOR_BLACK,COLOR_WHITE);
    init_pair(PAIR_ACCENT_,COLOR_CYAN,COLOR_BLACK);
    init_pair(PAIR_FILETREE_SELECT_,COLOR_BLACK,light_gray);

    attrset(COLOR_PAIR(PAIR_TEXT_));
    return 0;
}

int set_cell_color_pair(short pair,int x,int y,int n){
    if(n <= 0)return -1;
    // mvinchnstrは読み取った末尾に終端の0を書くため、n+1個の領域が要る。
    chtype cht[n + 1];
    if(mvinchnstr(y,x,cht,n) == ERR)return -1;

    for(int i = 0;i < n;i++){
        // 元の色ペアのビットは外し、文字属性だけ残す。
        attr_t attr = cht[i] & A_ATTRIBUTES & ~A_COLOR;
        mvchgat(y,x + i,1,attr,pair,NULL);
    }
    return 0;
}
