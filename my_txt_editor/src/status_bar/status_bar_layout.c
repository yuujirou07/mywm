#include "editor.h"
#include "status_bar/status_bar.h"

// state->status_barへboxを値コピーする。範囲検査・再描画要求はしない。返り値: 常に0。
int set_status_bar_size(struct editor_state *state,struct box box){
    *state->status_bar = box;
    return 0;
}

// ステータスバーへ文字を描く行(プロンプト行)のy座標を返す。
// 上端配置ならバーの1行上、下端配置ならバーの行そのもの。
int status_bar_prompt_y(const struct editor_state *state){
    if(state->settings_data.bar_side_state == top){
        return state->status_bar->pos.y - 1;
    }
    return state->status_bar->pos.y;
}
