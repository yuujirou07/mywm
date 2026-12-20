#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <wchar.h>
#include "editor.h"
#include "editor_file.h"
#include "editor_log.h"
#include "editor_screen.h"
#include "editor_color.h"
#include "editor_types.h"
#include "path_util.h"
#include "lsp_src/lsp_settings.h"

// 画面寸法からブラウザの枠・入力欄・内側領域を作り直し、高さが変わったら一覧を再読込する。
// 一覧の再確保に失敗したら表示行数を既存容量へ制限する。
void fb_resize(struct editor_state *state){
    struct file_browse_state *browse = &state->file_browse;

    int old_h = browse->area.h;

    // main.cの初期化と同じ比率で作り直す
    struct box box;
    box.w     = state->scr.scr_size.x / FILE_BROWSE_WIDTH_DIV_;
    box.h     = state->scr.scr_size.y / FILE_BROWSE_HEIGHT_DIV_;
    box.pos.x = (state->scr.scr_size.x / 2) - box.w / 2;
    box.pos.y = state->scr.scr_size.y / FILE_BROWSE_TOP_DIV_;

    // 枠の実体はstateが持つので、ここを書き換えれば描画側にもそのまま反映される。
    browse->box = box;
    browse->search_box = (struct box){
        .pos = {box.pos.x, box.pos.y + box.h - 1},
        .w = box.w,
        .h = 3,
    };

    //内側は枠の分だけ1セット内へ寄せる
    browse->area.pos.x = box.pos.x + 1;
    browse->area.pos.y = box.pos.y + 1;
    browse->area.w     = (box.w - 2 > 0) ? box.w - 2 : 0;
    browse->area.h     = (box.h - 2 > 0) ? box.h - 2 : 0;

    if(browse->area.h > browse->dir_name_table_rows){
        struct dir_entry *table =
            realloc(browse->dir_name_table,
                    (size_t)browse->area.h * sizeof(*table));
        if(table != NULL){
            browse->dir_name_table      = table;
            browse->dir_name_table_rows = browse->area.h;
        }
        else{
            // 確保できないときは既存テーブルに収まる行数まで削って範囲外書き込みを防ぐ
            browse->area.h = browse->dir_name_table_rows;
        }
    }

    // 幅の変化では行の内容は変わらないので、高さが変わったときだけ走査し直す。
    if(browse->area.h != old_h){
        fb_load_dir_table(state, &browse->dir_name_table,
            &browse->dir_name_table_rows,
            browse->path_name,
            browse->select_line.now_logical_line,
            &browse->dir_num,
            &browse->dir_name_table_num);
    }
}

// パス入力モードの有効状態を設定する。NULLなら何もしない。
void fb_set_path_input_mode(struct file_browse_state *file_browse,bool flag){
    if(file_browse == NULL)return;
    file_browse->path_input_mode = flag;
}

// パス入力モードが有効なら0、無効なら1を返す。NULLなら1。
int fb_get_path_input_mode(struct file_browse_state *file_browse){
    if(file_browse == NULL)return 1;
    return file_browse->path_input_mode ? 0 : 1;
}

// 選択行を上下へ1行動かす。allow_kjならk/jも移動キーとして扱う。
void fb_move_line(struct editor_state *state, wint_t ch, bool allow_kj){
    struct file_browse_state *file_browse = &state->file_browse;

    // now_lineは画面内の位置、now_logical_lineは全件テーブルの開始位置として別に動かす。
    if(ch == KEY_UP || (ch == 'k' && allow_kj)){
        int visible_num = file_browse->dir_num -
            file_browse->select_line.now_logical_line;
        if(visible_num > file_browse->area.h){
            visible_num = file_browse->area.h;
        }
        int next_line = file_browse->select_line.now_line;
        if(next_line > 0){
            next_line--;
        }
        else if(file_browse->select_line.now_logical_line > 0){
            file_browse->select_line.now_logical_line--;
        }
        fb_set_select_line(state, visible_num, next_line);
        state->render_flags |= RENDER_FILE_BROWSE;
    }
    else if(ch == KEY_DOWN || (ch == 'j' && allow_kj)){
        int visible_num = file_browse->dir_num -
            file_browse->select_line.now_logical_line;
        if(visible_num > file_browse->area.h)visible_num = file_browse->area.h;
        int next_line = file_browse->select_line.now_line;
        if(next_line + 1 < visible_num){
            next_line++;
        }
        else if(file_browse->select_line.now_logical_line + visible_num <
                file_browse->dir_num){
            file_browse->select_line.now_logical_line++;
        }
        fb_set_select_line(state, visible_num, next_line);
        state->render_flags |= RENDER_FILE_BROWSE;
    }
}

// ファイルブラウザ画面の移動・選択・復帰を処理する。返り値: 続けるなら0。
int fb_handle_screen_input(struct editor_input_context *ctx, int input_result, wint_t ch){
    struct editor_state *state = ctx->state;
    struct file_browse_state *file_browse = &state->file_browse;


    if (ch == CTRL_('f')) {
        restore_edit_screen(state);
        return 0;
    }

    // 入力モード中はパス欄の編集だけを、それ以外は一覧の選択操作だけを処理する。
    if(fb_get_path_input_mode(file_browse) == 0){
        return fb_input_handle(state, input_result, ch);
    }
    return fb_select_mode_handle(state, input_result, ch);
}




// 選択モードの入力を処理する。返り値: 継続0、終了1。
int fb_select_mode_handle(struct editor_state *state, int input_result, wchar_t wchr){
    //選択モードでは使わない
    (void)input_result;

    // 選択モードのキーは組み込みの割り当て表がすべて持つ。
    int key_result = key_input_event_handle(state->input_ctx, file_browse_screen_mode, wchr);
    return (key_result >= 0) ? key_result : 0;
}

// パス入力欄を編集中の入力を処理する。返り値: 継続0、終了1。
int fb_input_handle(struct editor_state *state, int input_result, wchar_t wchr){
    struct file_browse_state *file_browse = &state->file_browse;
    wint_t ch = wchr;

        const wchar_t *path = fb_now_open_path_name(NULL,get);
        size_t path_len = wcslen(path);

        if(ch == KEY_BACKSPACE){
            
            wchar_t  tmp_path[path_len + 1];
            memcpy(tmp_path,path,sizeof(wchar_t) * (path_len+1));
            char mb_path[PATH_MAX];
            if(path_len > 0){
                tmp_path[path_len-1] = WNUL_;
                size_t char_path_len = 0;
                if((char_path_len = wcstombs(mb_path, tmp_path, sizeof(mb_path))) != (size_t)-1){
                    mb_path[char_path_len] = NUL_;
                    struct dir_table now_path = {.path_name = mb_path};
                    fb_now_open_path_name(&now_path,set);
                    state->render_flags |= RENDER_FILE_BROWSE;
                }
            }
        }
        else if(input_result == OK && iswprint(ch)){
            wchar_t tmp_path[path_len + 2];
            memcpy(tmp_path,path,sizeof(wchar_t) * (path_len+1));
            tmp_path[path_len] = ch;
            tmp_path[path_len + 1] = WNUL_;
            char mb_path[PATH_MAX];
            if(wcstombs(mb_path, tmp_path, sizeof(mb_path)) != (size_t)-1){
                struct dir_table now_path = {.path_name = mb_path};
                fb_now_open_path_name(&now_path,set);
                state->render_flags |= RENDER_FILE_BROWSE;
            }
        }
        else if(ch == '\t' || ch == NUL_ || ch == '\r' || ch == '\n' || ch == KEY_ENTER){
            
            const wchar_t *path = fb_now_open_path_name(NULL,get);
            if(path == NULL)return 0;
            char char_old_path[PATH_MAX];
            size_t converted = wcstombs(char_old_path,path,sizeof(char_old_path) - 1);
            if(converted == (size_t)-1){
                error_log_("wcstombs argument error");
                char *err = strerror(errno);
                fputs(err,stderr);
                return 0;
            }
            char_old_path[converted] = NUL_;

            //現在入力されているパスが存在したら開く
            enum path_type path_state = get_path_type(char_old_path);
            if(path_state == PATH_TYPE_FILE){
                fb_input_path_open(state,&state->input_ctx->syntax_data);
                return 0;
            }
            

            int selected_line = file_browse->select_line.now_line;
            if(selected_line < 0 || selected_line >= file_browse->dir_name_table_num)return 0;

            int candidate_rows = selected_line + 1;
            struct dir_table candidates[candidate_rows];
            int candidate_count = fb_check_dir_mem(candidates,candidate_rows);
            //もし選択行よりメンバが少なかったらバグっているのでエラー画面を出す
            if(candidate_count <= selected_line){
                editor_error_screen(state,"directory error");
                return 0;
            }
            struct dir_table *candidate = &candidates[selected_line];
            if(path == NULL){
                error_log_("can not get open path name");
                return 0;
            }
        
            char *last_slash = strrchr(char_old_path,'/');
            if(last_slash != NULL){
                *(last_slash+1) = NUL_;
            }

            char char_path[PATH_MAX];
            const char *separator = (candidate->d_type == DT_DIR) ? "/" : "";
            int path_size = snprintf(char_path,sizeof(char_path),"%s%s%s",
                char_old_path,candidate->d_name,separator);

            editor_log(char_path,NULL,NULL, NULL,0);

            if(path_size >= 0 && (size_t)path_size < sizeof(char_path)){
                struct dir_table now_path = {
                    .path_name = char_path,
                };
                fb_now_open_path_name(&now_path,set);
                if(candidate->d_type != DT_REG){
                    state->render_flags |= RENDER_FILE_BROWSE;
                }
            }
            if(candidate->d_type == DT_REG){
                fb_input_path_open(state,&state->input_ctx->syntax_data);
                return 0;
            }
        }


        if(ch == 'q'){
            return 1;
        }

        //親ディレクトリ内の候補の更新
        if(ch == KEY_BACKSPACE || (input_result == OK && iswprint(ch)) || ch == '\n' || ch == '\t'){
            int table_rows = file_browse->dir_name_table_rows;
            struct dir_table table[table_rows];
            int men_num = fb_check_dir_mem(table,table_rows);
            if(men_num > 0){
                file_browse->dir_num = men_num;
                file_browse->dir_name_table_num = men_num;
                file_browse->select_line.now_logical_line = 0;
                
                //入力文字列の更新時に、選択ラインを一番上に戻す
                if((file_browse->select_line.now_line < 0 ||
                    file_browse->select_line.now_line >= men_num)){
                    fb_set_select_line(state,file_browse->dir_name_table_num,0);
                }

                for(int i = 0; i < table_rows;i++){
                    if(i < men_num){
                        memcpy(file_browse->dir_name_table[i].name,
                            table[i].d_name,
                            sizeof(file_browse->dir_name_table[i].name));

                        file_browse->dir_name_table[i].d_type = table[i].d_type;
                    }
                    else{
                        file_browse->dir_name_table[i].name[0] = NUL_;
                        file_browse->dir_name_table[i].d_type = DT_UNKNOWN;
                    }
                }

                set_clear_box(&state->clear_box_data,file_browse->box);
                state->render_flags |= RENDER_FILE_BROWSE;
            }
        }
    //入力モードではk/jは文字入力なので上下キーだけで移動する
    fb_move_line(state, ch, false);
    return 0;
}



void fb_enter_input_mode(struct editor_state *state){
    struct file_browse_state *tmp_file_browse = &state->file_browse;
    fb_set_path_input_mode(tmp_file_browse,true);
        
    tmp_file_browse->select_line.now_logical_line = 0;

    size_t now_open_path_len = strlen(tmp_file_browse->path_name);
    char tmp_now_open_path[now_open_path_len + 2];
    strcpy(tmp_now_open_path,tmp_file_browse->path_name);
    const char joint_str[2] = {'/',NUL_};
    strcat(tmp_now_open_path,joint_str);
    struct dir_table now_path = {.path_name = tmp_now_open_path};
    fb_now_open_path_name(&now_path,set);
    fb_load_dir_table(
        state,&tmp_file_browse->dir_name_table,
        &tmp_file_browse->dir_name_table_rows,
        tmp_file_browse->path_name,
        0,
        &tmp_file_browse->dir_num,
        &tmp_file_browse->dir_name_table_num
    );
    state->render_flags |= RENDER_FILE_BROWSE;
    return;
}



// 選択行をlineへ更新(dir_num件の範囲へ丸める)し、強調表示の再描画を要求する。
// dir_numが0以下か強調表示が無効なら変更しない。
void fb_set_select_line(struct editor_state *state,int dir_num,int line){
    if(dir_num <= 0 || SETTINGS_DATA[SETTINGS_ID_FILE_SELECT_SCENE_LIGHTING].ValueData.Value.bool_value == false){
        return;
    }
    if(line < 0){
        line = 0;
    }
    if(line >= dir_num){
        line = dir_num - 1;
    }
    
    fb_select_line_update(&state->file_browse.select_line, line);
    state->render_flags |= RENDER_SELECT_DIR_SCENE_COLOR;
}

// ブラウザ画面の描画は file_browse_screen_draw.c が持つ。

// ホイール入力で選択行を循環移動する。winは未使用。強調表示が無効なら何もしない。
void fb_mouse_event(WINDOW *win, MEVENT *event, struct editor_state *state,int dir_num){
    //ホイールで選択行を動かすだけなので描画先ウィンドウは使わない
    (void)win;

    if(event->bstate & BUTTON1_DOUBLE_CLICKED){
        if(box_contains_point(state->file_browse.box,(struct pos){event->x,event->y}) == 0){

            
        

        }
    }

    if(SETTINGS_DATA[SETTINGS_ID_FILE_SELECT_SCENE_LIGHTING].ValueData.Value.bool_value){
        if(event->bstate & BUTTON4_PRESSED){
             // next_lineはハイライトを移す先。端では上下に循環させる。
            int next_line = (state->file_browse.select_line.now_line <= 0) 
                ? dir_num - 1:state->file_browse.select_line.now_line - 1;
            fb_set_select_line(state, dir_num, next_line);
            
        }  
        if(event->bstate & BUTTON5_PRESSED){
            int next_line = (state->file_browse.select_line.now_line  >= dir_num - 1)
                ?0:state->file_browse.select_line.now_line + 1;
            fb_set_select_line(state, dir_num, next_line);
        }      
    }
}