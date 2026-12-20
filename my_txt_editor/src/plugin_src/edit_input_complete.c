

#include<stdlib.h>
#include "editor_log.h"
#include"editor.h"
#include "editor_screen.h"
#include "editor_types.h"


// 設定値で補完状態を初期化し、候補ポインタ配列と文字列領域を確保する。
// 返り値: 成功0、失敗-1(確保済み領域は残る)。
int init_edit_complete_data(struct editor_state *state){
    edit_input_complete_data *tmp_comp_data =
        &state->edit_input_complete_data;

    tmp_comp_data->show_data.size = (struct pos){
        SETTINGS_DATA[SETTINGS_ID_AUTO_COMPLETE_WINDOW_WIDTH].ValueData.Value.int_value,
        SETTINGS_DATA[SETTINGS_ID_AUTO_COMPLETE_WINDOW_HEIGHT].ValueData.Value.int_value};
    tmp_comp_data->show_data.pos_mode = settings_auto_complete_position_mode();
    tmp_comp_data->now_select_complete_world_num = 0;
    tmp_comp_data->word_data.world_num = 0;
    tmp_comp_data->comp_world_candidacy_part_data.comp_w_cand_part_d_count = 0;
    tmp_comp_data->comp_world_candidacy_part_data.complete_world_candidacy_part_str[0] = WNUL_;

    //念の為二倍に確保しておく
    tmp_comp_data->word_data.world_allocate_num = 
        SETTINGS_DATA[SETTINGS_ID_AUTO_COMPLETE_WINDOW_HEIGHT].ValueData.Value.int_value * 2;

    tmp_comp_data->show = false;
    tmp_comp_data->box = (struct box){(struct pos){0,0},0,0};

    tmp_comp_data->word_data.world = malloc(sizeof(wchar_t *) * tmp_comp_data->word_data.world_allocate_num);
    if(tmp_comp_data->word_data.world == NULL){
        wrp_stderr_puts_("auto complete malloc error");
        return -1;
    }

    for(int i = 0;i < tmp_comp_data->word_data.world_allocate_num;i++){
        tmp_comp_data->word_data.world[i] = malloc(sizeof(wchar_t) * COMPLETE_WORLD_MAX_COUNT_);
        if(tmp_comp_data->word_data.world[i] == NULL){
            wrp_stderr_puts_("auto complete word malloc error");
            return -1;
        }
        tmp_comp_data->word_data.world[i][0] = WNUL_;
    }

    tmp_comp_data->lang = get_env_language();
    return 0;
}

// 補完対象言語を更新し、入力途中の候補文字列を空にする。返り値: 0。
int change_edit_complete_lang(struct editor_state *state,language lang){
    state->edit_input_complete_data.lang = lang;
    return init_edit_comt_candidacy_part_data(state);
}

// 補完入力文字列へchを追加する。返り値: 成功0、上限以上なら-1。
int set_edit_comp_candidacy_part_data(struct editor_state *state,wint_t ch){
    if(COMPLETE_WORLD_CANDIDACY_PART_DATA_MAX_LEN_ <=
        (int)wcslen(state->edit_input_complete_data.
            comp_world_candidacy_part_data.
                complete_world_candidacy_part_str)){
        return -1;
    }
    // 入力済み文字数の位置を指し、文字と終端文字を書き込む。
    wchar_t *tmp_str =
        &state->edit_input_complete_data.
            comp_world_candidacy_part_data.
                complete_world_candidacy_part_str
                    [state->edit_input_complete_data.
                        comp_world_candidacy_part_data.
                            comp_w_cand_part_d_count];
    
    tmp_str[0] = ch;
    tmp_str[1] = WNUL_;

    state->edit_input_complete_data.
        comp_world_candidacy_part_data.
            comp_w_cand_part_d_count++;
    return 0;
}
// 補完入力文字列の末尾1文字を削除する。返り値: 成功0、空なら1。
int reduce_edit_comp_candidacy_part_data(struct editor_state *state){
    if(state->edit_input_complete_data.
        comp_world_candidacy_part_data.
            comp_w_cand_part_d_count <= 0)return 1;

    state->edit_input_complete_data.
        comp_world_candidacy_part_data.
            complete_world_candidacy_part_str
                [state->edit_input_complete_data.
                    comp_world_candidacy_part_data.
                    comp_w_cand_part_d_count - 1] = WNUL_;

    state->edit_input_complete_data.
        comp_world_candidacy_part_data.
            comp_w_cand_part_d_count--;
    return 0;
}

// 補完入力文字列を空にし、候補ウィンドウを非表示にする(候補配列はそのまま)。
int init_edit_comt_candidacy_part_data(struct editor_state *state){
    state->edit_input_complete_data.
        comp_world_candidacy_part_data.
            complete_world_candidacy_part_str[0] = NUL_;

    state->edit_input_complete_data.
        comp_world_candidacy_part_data.
            comp_w_cand_part_d_count = 0;
    
    state->edit_input_complete_data.show = false;
    return 0;
}



// 候補配列のline_num番目へwchrをコピーし、候補数を1増やす。範囲外・空文字なら何もしない。
int set_complete_str(struct editor_state *state,wchar_t *wchr,int line_num){
    if(state->edit_input_complete_data.word_data.world_allocate_num <= line_num || line_num < 0)return 0;
    wchar_t *tmp_comp_world = state->edit_input_complete_data.word_data.world[line_num];    
    int str_len = wcslen(wchr);
    if(str_len <= 0 || str_len >= COMPLETE_WORLD_MAX_COUNT_)return 0;
    wmemcpy(tmp_comp_world,wchr,str_len + 1);
    state->edit_input_complete_data.word_data.world_num++;
    return 0;
}


int apply_completion_to_editor(syntax *syntax,struct editor_state *state){
    bool is_new_line = true;
    if(state->edit_input_complete_data.
        comp_world_candidacy_part_data.
        comp_w_cand_part_d_count > 0 &&
        state->edit_input_complete_data.show){
        is_new_line = false;
        editor_input_str(
            state,
            state->edit_input_complete_data.
                word_data.world[state->edit_input_complete_data.
                    now_select_complete_world_num]
        );
    }
    init_edit_comt_candidacy_part_data(state);
           
    if(is_new_line){
        handle_newline(syntax, state);
    }
    return 0;
}



int check_comp_render_flags(struct editor_state *state){
    if(state->edit_input_complete_data.show &&
        editor_get_screen_state(state) == edit_screen_mode){
        // 表示フラグがあるのに候補が0ならバグとみなしてフラグを戻す。
        if(state->edit_input_complete_data.
            comp_world_candidacy_part_data.
                comp_w_cand_part_d_count <= 0){
            state->edit_input_complete_data.show = false;
            return 0;
        }
        else{
            state->render_flags |= RENDER_EDIT_COMPLETE_WINDOW;
            return 0;
        }
    }
    return 0;
}