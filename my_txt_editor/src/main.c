#include <locale.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>
#include <unistd.h>
#include <sys/epoll.h>


#include "c_settings.h"
#include "ftj.h"
#include "editor_screen.h"
#include"editor_log.h"
#include"path_util.h"
#include"editor_color.h"
#include"lsp_settings.h"

static void end_process(struct editor_state *state);
static int parse_argument(struct editor_input_context *ctx,int argc,char *argv[]);

// parse_argument()が解決した起動時間ログのパス。借用されるだけなので寿命のある静的領域に置く。
static char startuptime_log_file_path_name[PATH_MAX];


// argc/argvの起動指定を読み、ncursesと編集状態を初期化して入力・描画ループを実行する。
// 返り値: 正常終了0、初期化・確保失敗1。終了時に保持資源を解放する。
int main(int argc, char *argv[])
{


    

    struct timespec startup_start_time;
    clock_gettime(CLOCK_MONOTONIC, &startup_start_time);


    //エラーログ履歴ファイルのパス設定(my_txt_editor/直下からの相対パス)
    //エラーログが作れない場合終了する
    int rt = 0;
    if((rt = open_log_file()) != 0){
        return rt;
    }
    
   
    struct editor_state state      = {0};
    struct ascii_data   ascii_data = {0};

    struct editor_input_context input_context;
    struct box status_bar;
    WINDOW *win = NULL;

    // 設定読み込みがctx->stateを参照するため、呼び出し前に借用先を設定する。
    if(init_input_context(&input_context,&state) != 0){
        return 1;
    }

    // 起動引数の解析は、ctx->stateの借用先が決まってから行う。
    bool startup_timer = parse_argument(&input_context, argc, argv);

   //カスタム設定のバグになる値を検出する関数の設置
    init_settings_data(&state);
    
    if(init_terminal(&state) != 0){
        return 1;
    }
    win = input_context.win;

    if(init_text_buffer(&state) != 0) goto fail;
    init_layout(&state, &input_context, &status_bar);
    if(init_file_browse(&state) != 0) goto fail;

    bkgd(COLOR_PAIR(PAIR_TEXT_));
    editor_sync_cursor(&state);
    set_cur_pos(&state);
    refresh();


    void *handle = NULL;
    
    //スタートメニュー表示判定
    Start_Menu start_menu = NULL;
    bool open_start_menu = state.settings_data.show_start_menu;
    // スタートメニューは共有ライブラリ(プラグイン)として実行時に読み込む。
    if(state.settings_data.show_start_menu){
        handle = start_menu_plugin(&state,&start_menu);
    }
    
    input_context.win = win;

    // 起動時にLSPを起動する設定なら、カレントディレクトリをルートとして起動する。
    if(is_lsp_enabled(&state) && state.settings_data.lsp.lsp_launch_startup_editor){
        struct lsp_process *lsp = lsp_run(state.file_browse.path_name,state.settings_data.lsp.lsp_language);
        if(lsp != NULL && lsp_server_data_add(&input_context.lsp_server_data,lsp) != 0){
            lsp_close_server(lsp);
            free(lsp->lsp_root_uri);
            free(lsp);
        }
    }
    
    editor_set_env_lang(&input_context.syntax_data, input_context.state,C);
    input_context.edit_screen.line_start_pos.x = state.write_area.x_start - 1;
    input_context.edit_screen.line_start_pos.y = state.write_area.y_start;
    input_context.edit_screen.line_end_pos.x = state.write_area.x_start - 1;
    input_context.edit_screen.line_end_pos.y = state.write_area.y_end;

    state.file_browse.search_box.pos.x = state.file_browse.box.pos.x;
    state.file_browse.search_box.pos.y = state.file_browse.box.pos.y + state.file_browse.box.h - 1;
    state.file_browse.search_box.w = state.file_browse.box.w;
    state.file_browse.search_box.h = 3;
    state.file_browse.path_input_mode = false;

    state.cursor.CurMode = CURSOR_INPUT_MODE;
    state.cursor.Color   = CURSOR_COLOR_WHITE;

    input_context.start_menu_screen.open = &open_start_menu;
    input_context.start_menu_screen.has_plugin = (start_menu != NULL);
    input_context.start_menu_screen.plugin = start_menu;
    input_context.start_menu_screen.ascii_data = &ascii_data;

    // 起動時間ログのパスはparse_argument()がctxへ設定済み。
    input_context.start_menu_screen.startup_start_time = startup_timer ? &startup_start_time : NULL;

    if(init_command_mode(&state) != 0){
        error_log_("command mode init error");
        wrp_stderr_puts_("command mode init error");
        return 0;
    }

    KL_open_key_log_file(KEY_EVENT_LOG_PATH_);
    

    //設定プログラムファイルロード　
    if(state.settings_data.editor_settings_program.enabled){
        load_first_settings_program_file(&input_context);
    } 
    
    int load_icon_rt = 
        load_icon_data(
            ICON_SETTINGS_PATH_,
            &state.settings_data.icon_data
        );

    if(load_icon_rt != 0){
        error_log_("can not load icon data");
    }


    char *now_dir = getcwd(NULL,0);
    get_root_file_tree_data(&state.file_tree_data,now_dir);
    free(now_dir);

    // メインループ: LSP受信 → 補完枠の表示判定 → 描画 → 構文色の重ね塗り → キー入力待ち。
    int running = true;
    
    wint_t ch = 0;
    int input_result = 0;
        
    while (running) {
        
        //もしlspを使用する設定だったら
        if(is_lsp_enabled(&state) && is_lsp_running(&input_context)){
            lsp_poll_all(&input_context.lsp_server_data,state.settings_data.lsp.lsp_epoll_timeout_ms);
        }

        //スタートメニュー実行判定
        if(open_start_menu && start_menu != NULL){
            editor_set_screen_state(&state, start_menu_screen_mode);
            running = editor_handle_screen_input(&input_context, OK, 0);
            if(running == false)break;
            continue;
        }
        
        //補完候補があるか確認し、あれば補完ウィンドウを有効にする
        //補完機能が有効か
        if(state.settings_data.auto_complete_settings_data.auto_complete_enabled){
            //補完ウィンドウの表示フラグがたっているか
            if(state.edit_input_complete_data.show &&
                editor_get_screen_state(&state) == edit_screen_mode){
                //補完ウィンドウ表示フラグがたっているのに補完候補が0ならバグとして認識し、補完ウィンドウ表示フラグをfalseに戻す
                if(state.edit_input_complete_data.
                    comp_world_candidacy_part_data.
                        comp_w_cand_part_d_count <= 0){
                    state.edit_input_complete_data.show = false;
                }
                else{
                    state.render_flags |= RENDER_EDIT_COMPLETE_WINDOW;
                }
            }
        }
    
        //デバッグ用
        set_complete_str(&state,state.edit_input_complete_data.
                comp_world_candidacy_part_data.complete_world_candidacy_part_str,1);

        // refresh中に端末カーソルが途中位置で点滅しないよう、一度隠してから戻す。
        bool is_cur_hide = false;
        if(input_context.state->cursor.is_cur_show){
            my_cur_set(&state,false);
            is_cur_hide = true;
            refresh();
        }
    
        //画面更新元(この関数外では画面を更新しない)
        update_screen(&input_context);
        
        if(editor_get_screen_state(&state) == edit_screen_mode){ 
            if(state.settings_data.built_in_syntax){
                apply_syntax_color(&state,input_context.syntax_data);
            }
            editor_sync_cursor(&state);
            set_cur_pos(&state);
        }

        refresh();


        if(is_cur_hide){
            my_cur_set(&state,true);
        }


        input_result = get_wch(&ch);
        
        //キーログスタックに追加する
        if(state.settings_data.key_log_settings.use_key_log){
            KL_add(
                &state,
                ch,
                input_result,
                editor_get_screen_state(&state)
            );
        }

        //ユーザイベント確認
        if(state.settings_data.editor_settings_program.enabled){
            check_user_settings_event(&input_context);
        }
        
        if (input_result == ERR)continue;

        //リサイズイベント
        if (input_result == KEY_CODE_YES && ch == KEY_RESIZE) {
            handle_resize(win, &input_context);
            // 画面寸法が変わると表示範囲が変わるため、構文情報を全再計算する。
            set_syntax_data(&input_context.syntax_data,&state);
            continue;
        }

        running = editor_handle_screen_input(&input_context, input_result, ch);
        continue;
    }
    // 終了処理。確保した順の逆に解放し、最後にend_processでncursesを終了する。
    // resize_file_browser()がreallocした場合、最新のポインタはstate側にある。
    free(state.file_browse.dir_name_table);
    free(input_context.syntax_data.syntax_list_data.syntax_data);
    if(state.file_tree_data.root_node != NULL){
        close_tree(state.file_tree_data.root_node);
        state.file_tree_data.root_node = NULL;
    }


    if(state.file_tree_data.item_view_data != NULL){
        free(state.file_tree_data.item_view_data);
        state.file_tree_data.item_view_data = NULL;
    }
    if(state.edit_input_complete_data.word_data.world_allocate_num > 0){
        for(int i = 0;i < state.edit_input_complete_data.word_data.world_allocate_num;i++){
            free(state.edit_input_complete_data.word_data.world[i]);
        }
    }

    if(state.edit_input_complete_data.word_data.world != NULL){
        free(state.edit_input_complete_data.word_data.world);
        state.edit_input_complete_data.word_data.world_allocate_num = 0;
        state.edit_input_complete_data.word_data.world_num = 0;
    }
    if(handle != NULL){
        dlclose(handle);
    }


    key_map_list_destroy(&input_context.input_manager.key_maps);
    destroy_dl_path(&input_context);
    destroy_key_input_event_handle(&input_context);
    destory_command_mode(&state);

    lsp_server_data_destroy(&input_context.lsp_server_data);
    end_process(&state);

    fputs(CURSOR_SHAPE[CURSOR_DEFAULT_MODE],stdout);
    fflush(stdout);


    return 0;

fail:
    end_process(&state);
    return 1;
}

// stateの行・本文・設定項目・アイコン用メモリとログを解放し、端末表示を終了する。
// 返り値: なし。stateとその参照先は初期化済みであること。
static void end_process(struct editor_state *state){
    free(state->file_data.file_str_data);
    free(state->file_data.file_line_start_num);
    free(state->str.chr_file_all_str_data);

    //キーログ解放
    if(state->settings_data.key_log_settings.use_key_log){
        if(state->key_board_data.key_log_data.key_allocate_num > 0){
            free(state->key_board_data.key_log_data.key_log);
        }
    }
    
    for(int i = 0;i < state->settings_screen_data.settings_item_data_num;i++){
        free((char *)state->settings_screen_data.item_data[i].name);
        free((char *)state->settings_screen_data.item_data[i].explanation);
    }
    free(state->settings_screen_data.item_data);
    destroy_icon_data(&state->settings_data.icon_data);
    editor_free_text_buffer(state);

    close_error_log_file();
    clear();
    refresh();
    endwin();
}


// argc/argvの起動指定をctxへ反映する。返り値: 起動時間ログを記録するなら1、それ以外0。
// 副作用: mylspでctx->state->mylsp_useをtrueに、sttimeでstart_menu_screen.startup_log_pathを設定する。
static int parse_argument(struct editor_input_context *ctx,int argc,char *argv[]){
    if(ctx == NULL || ctx->state == NULL || argv == NULL ||
       argc <= startuptime_log_file_argument_num_){
        return 0;
    }

    const char *mode = argv[startuptime_log_file_argument_num_];

    // mylspはLSPを有効にして起動する指定。ログは出さない。
    if(strcmp(mode,"mylsp") == 0){
        ctx->state->mylsp_use = true;
        return 0;
    }

    if(strcmp(mode,"sttime") != 0){
        return 0;
    }

    // スタートメニューはこのパスを借用するだけなので、寿命のある静的領域へ格納する。
    if(editor_path_from_config_home(
        startuptime_log_file_path_name,
        sizeof(startuptime_log_file_path_name),
        EDITOR_LOG_DIR_ "/startuptime_log.log") != 0){
        error_log_write("path to long");
        return 0;
    }

    ctx->start_menu_screen.startup_log_path = startuptime_log_file_path_name;
    return 1;
}



// 指定した画面座標へNUL終端文字列を描画する。
// 引数: pos=描画開始座標、str=描画する文字列。 返り値: なし。ncursesの描画失敗は呼び出し元へ通知しない。
void my_mvaddstr(struct pos pos,char * str){
    mvaddstr(pos.y,pos.x,str);
}

