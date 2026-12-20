// ファイルブラウザ(file_browse_screen_mode)でキーが押されたときの処理を置く。
// キーと操作IDの対応は builtin_key_binding.h の表が持つ。

#include "editor_types.h"
#include "editor_screen.h"
#include "keyboard/builtin_key_binding.h"


#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "editor_log.h"
#include "path_util.h"
#include "lsp_src/lsp_settings.h"

// FB_ACT_ENTER_EDIT: 編集画面へ戻る。
void fb_key_action_enter_edit(struct editor_state *state){
    restore_edit_screen(state);
}

// FB_ACT_ENTER_PATH_INPUT: パス入力モードへ入る。
void fb_key_action_enter_path_input(struct editor_state *state){
    fb_enter_input_mode(state);
}

// FB_ACT_LEAVE: 起動元がスタートメニューならそこへ、それ以外は編集画面へ戻る。
void fb_key_action_leave(struct editor_state *state){
    struct file_browse_state *file_browse = &state->file_browse;

    if(editor_get_screen_state_log(state,1) == start_menu_screen_mode){
        editor_set_screen_state(state, start_menu_screen_mode);
        *state->input_ctx->start_menu_screen.open = true;

        fb_set_path_input_mode(
            file_browse,
            false
        );
    }
    else{
        editor_set_screen_state(state, edit_screen_mode);
        restore_edit_screen(state);
        fb_set_path_input_mode(file_browse,
            false);
    }
}

// CMN_ACT_MOUSE: マウスイベントをブラウザで処理する。
void fb_key_action_mouse(struct editor_state *state){
    handle_mouse(state->input_ctx,state->file_browse.dir_name_table_num);
}

// FB_ACT_PARENT_DIR: 親ディレクトリへ移動して一覧を読み直す。
void fb_key_action_parent_dir(struct editor_state *state){
    struct file_browse_state *file_browse = &state->file_browse;

    char *child_dir = NULL;
    if((child_dir = strrchr(file_browse->path_name,'/'))==NULL){
        return;
    }
    if(strchr(file_browse->path_name,'/') == child_dir){
        *(child_dir+1) = NUL_;
    }
    else{
        *(child_dir) = NUL_;
    }

    file_browse->select_line.now_logical_line = 0;
    fb_load_dir_table(state, &file_browse->dir_name_table,
        &file_browse->dir_name_table_rows,
        file_browse->path_name,
        0,
        &file_browse->dir_num,
        &file_browse->dir_name_table_num);
    state->render_flags |= RENDER_FILE_BROWSE;
}

// FB_ACT_OPEN: 選択項目を開く。ディレクトリなら移動し、ファイルなら読み込んで編集画面へ移る。
void fb_key_action_open(struct editor_state *state){
    struct file_browse_state *file_browse = &state->file_browse;

    // select_state.select_nameが空でなければディレクトリ選択、空ならファイル読み込み完了側を見る。
    struct file_browse_select_state select_state;
    fb_load_file(state, file_browse->dir_name_table,
            file_browse->dir_name_table_num,
            file_browse->path_name, &select_state);

    if(select_state.select_name[0] != NUL_ && select_state.select_state == PATH_TYPE_DIR){
        struct dir_table now_path = {
            .path_name = file_browse->path_name,
        };
        fb_now_open_path_name(&now_path,set);
        char now_path_name[PATH_MAX] = {0};
        const char *path_name = file_browse->path_name;
        const char *separator = strcmp(path_name, "/") == 0 ? "" : "/";
        int path_len = snprintf(now_path_name, sizeof(now_path_name), "%s%s%s",
                                path_name, separator, select_state.select_name);
        if(path_len < 0 || (size_t)path_len >= sizeof(now_path_name)){
            editor_error_screen(state, "path too long");
            return;
        }
        memcpy(file_browse->path_name, now_path_name, (size_t)path_len + 1);
        file_browse->select_line.now_logical_line = 0;
        fb_load_dir_table(state, &file_browse->dir_name_table,
            &file_browse->dir_name_table_rows,
                file_browse->path_name,
                0,
                &file_browse->dir_num,
                &file_browse->dir_name_table_num);

        state->render_flags |= RENDER_FILE_BROWSE;
        file_browse->path_input_mode = false;
    }
    if(state->file_data.now_open_file != NULL && select_state.select_state == PATH_TYPE_FILE){
        load_screen_size(state);
        char uri[(PATH_MAX * 3) + sizeof("file://")];
        struct lsp_process *lsp = lsp_get_active(state->input_ctx);

        if(SETTINGS_DATA[SETTINGS_ID_LSP_USE].ValueData.Value.bool_value && lsp != NULL &&
            lsp->initialized && lsp->to_server_fd >= 0 &&
            lsp_path_to_file_uri(uri, sizeof(uri), state->file_data.now_open_path_name) == 0 &&
            lsp_send_did_open(lsp->to_server_fd, uri,
                lsp->lsp_language_id,
                    state->str.chr_file_all_str_data) == 0){

            snprintf(lsp->update_data.path_name,
                    sizeof(lsp->update_data.path_name), "%s",
                    state->file_data.now_open_path_name);
            lsp->update_data.file_update_counter = 1;
        }
        //ここでディレクトリ移動
        chdir(file_browse->path_name);
        // 読み込み直後は先頭行の行頭から編集を始める。
        editor_set_cursor(state, 0, 0);
        restore_edit_screen(state);
        set_syntax_data(&state->input_ctx->syntax_data,state);
    }
}

// FB_ACT_SELECT_UP: 一覧の選択行を上へ移す。
void fb_key_action_select_up(struct editor_state *state){
    fb_move_line(state, KEY_UP, false);
}

// FB_ACT_SELECT_DOWN: 一覧の選択行を下へ移す。
void fb_key_action_select_down(struct editor_state *state){
    fb_move_line(state, KEY_DOWN, false);
}

// パス入力欄の内容から親ディレクトリ内の候補を引き直し、一覧と選択行を更新する。
static void fb_refresh_path_candidates(struct editor_state *state){
    struct file_browse_state *file_browse = &state->file_browse;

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

// FB_ACT_PATH_BACKSPACE: パス入力欄の末尾1文字を消し、候補を引き直す。
void fb_key_action_path_backspace(struct editor_state *state){
    const wchar_t *path = fb_now_open_path_name(NULL,get);
    size_t path_len = wcslen(path);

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
    fb_refresh_path_candidates(state);
}

// FB_ACT_PATH_CHAR: パス入力欄へ1文字chを追加し、候補を引き直す。
void fb_key_action_path_char(struct editor_state *state, wint_t ch){
    const wchar_t *path = fb_now_open_path_name(NULL,get);
    size_t path_len = wcslen(path);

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
    fb_refresh_path_candidates(state);
}

// FB_ACT_PATH_CONFIRM: 入力中のパスがファイルなら開き、それ以外は選択中の候補をパス欄へ補完する。
// chは押されたキー。'\n'と'\t'のときだけ、最後に候補を引き直す(元の処理と同じ)。
void fb_key_action_path_confirm(struct editor_state *state, wint_t ch){
    struct file_browse_state *file_browse = &state->file_browse;

    const wchar_t *path = fb_now_open_path_name(NULL,get);
    if(path == NULL)return;
    char char_old_path[PATH_MAX];
    size_t converted = wcstombs(char_old_path,path,sizeof(char_old_path) - 1);
    if(converted == (size_t)-1){
        error_log_("wcstombs argument error");
        char *err = strerror(errno);
        fputs(err,stderr);
        return;
    }
    char_old_path[converted] = NUL_;

    //現在入力されているパスが存在したら開く
    enum path_type path_state = get_path_type(char_old_path);
    if(path_state == PATH_TYPE_FILE){
        fb_input_path_open(state,&state->input_ctx->syntax_data);
        return;
    }

    int selected_line = file_browse->select_line.now_line;
    if(selected_line < 0 || selected_line >= file_browse->dir_name_table_num)return;

    int candidate_rows = selected_line + 1;
    struct dir_table candidates[candidate_rows];
    int candidate_count = fb_check_dir_mem(candidates,candidate_rows);
    //もし選択行よりメンバが少なかったらバグっているのでエラー画面を出す
    if(candidate_count <= selected_line){
        editor_error_screen(state,"directory error");
        return;
    }
    struct dir_table *candidate = &candidates[selected_line];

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
        return;
    }

    if(ch == '\n' || ch == '\t'){
        fb_refresh_path_candidates(state);
    }
}

// action_idに対応した処理を実行する。
// 返り値: 実行したら0、終了要求(CMN_ACT_QUIT)なら1、未対応のIDなら-1。
int fb_key_action_dispatch(struct editor_input_context *ctx,key_action_id action,wint_t ch){
    struct editor_state *state = ctx->state;

    switch(action){
        case FB_ACT_ENTER_EDIT:       fb_key_action_enter_edit(state); return 0;
        case FB_ACT_ENTER_PATH_INPUT: fb_key_action_enter_path_input(state); return 0;
        case FB_ACT_LEAVE:            fb_key_action_leave(state); return 0;
        case FB_ACT_PARENT_DIR:       fb_key_action_parent_dir(state); return 0;
        case FB_ACT_OPEN:             fb_key_action_open(state); return 0;
        case FB_ACT_SELECT_UP:        fb_key_action_select_up(state); return 0;
        case FB_ACT_SELECT_DOWN:      fb_key_action_select_down(state); return 0;
        case FB_ACT_PATH_CHAR:        fb_key_action_path_char(state,ch); return 0;
        case FB_ACT_PATH_BACKSPACE:   fb_key_action_path_backspace(state); return 0;
        case FB_ACT_PATH_CONFIRM:     fb_key_action_path_confirm(state,ch); return 0;
        case CMN_ACT_MOUSE:           fb_key_action_mouse(state); return 0;
        case CMN_ACT_QUIT:            return 1;
        default:                      return -1;
    }
}
