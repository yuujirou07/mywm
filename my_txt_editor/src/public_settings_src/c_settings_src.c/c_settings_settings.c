

#include <dlfcn.h>
#include<stdlib.h>
#include <sys/stat.h>
#include<unistd.h>


#include "c_settings.h"
#include "editor_log.h"
#include "path_util.h"
#include"string.h"
#include "editor_screen.h"
#include "editor_types.h"

static MY_TXT_EDITOR_RESULT api_save_file(void *userdata);
static void *load_current_settings_obj_c_file(struct editor_input_context *ctx,char **current_path);
static MY_TXT_EDITOR_RESULT api_key_mapping(void *userdata,wchar_t key1,wchar_t key2,MY_TXT_EDITOR_SCREEN_MODE mode,EDITOR_ACTION action);
static MY_TXT_EDITOR_RESULT add_key_input_event_handle(void *userdata,wchar_t chr,MY_TXT_EDITOR_SCREEN_MODE mode,EDITOR_ACTION action);
static int check_input_handle(struct editor_input_context *ctx,wchar_t chr);
static MY_TXT_EDITOR_RESULT get_editor_screen_mode(const MY_TXT_EDITOR_API *api,MY_TXT_EDITOR_SCREEN_MODE *mode);
static MY_TXT_EDITOR_RESULT set_text_cursor_row(const MY_TXT_EDITOR_API *api,int row);
static MY_TXT_EDITOR_RESULT input_char(const MY_TXT_EDITOR_API *api,wchar_t chr);
static MY_TXT_EDITOR_RESULT set_text_cursor_col(const MY_TXT_EDITOR_API *api,int col);
static MY_TXT_EDITOR_RESULT undo_text_input(const MY_TXT_EDITOR_API *api,size_t n);
static MY_TXT_EDITOR_RESULT request_change_edior_screen_mode(const MY_TXT_EDITOR_API *api,MY_TXT_EDITOR_SCREEN_MODE mode);
static MY_TXT_EDITOR_RESULT load_settings_src_file(const MY_TXT_EDITOR_API *api,const wchar_t *src_path);


static int is_user_event_key(wchar_t chr);

// apiへ借用したctxと、保存・キーマップ登録用の関数ポインタを接続する。
// 返り値: なし。apiとctxは非NULLで、API利用中はctxを有効に保つ。
void connect_api_mem_data(MY_TXT_EDITOR_API *const api,struct editor_input_context *ctx){
    api->userdata  = ctx; 
    api->save_file = api_save_file;
    api->key = api_key_mapping;
    api->input_event = add_key_input_event_handle;
    api->get_screen_mode = get_editor_screen_mode;
    api->set_text_cursor_row = set_text_cursor_row;
    api->input_char = input_char;
    api->set_text_cursor_col = set_text_cursor_col;
    api->undo_text_input = undo_text_input;
    api->request_change_screen_mode = request_change_edior_screen_mode;
    api->load_settings_src_file = load_settings_src_file;
    return;
}

// userdataをeditor_input_contextとして扱い、そのstateの本文を保存する。
// 返り値: 成功API_OK、userdata NULLはAPI_ERR_NULL、編集画面以外はAPI_ERR_WRONG_MODE。保存結果の画面遷移はsave_fileに従う。
static MY_TXT_EDITOR_RESULT api_save_file(void *userdata){
    struct editor_input_context *tmp_ctx = userdata;
    if(tmp_ctx == NULL){
        return API_ERR_NULL;
    }
    //編集画面しか機能しないようにする
    if(editor_get_screen_state(tmp_ctx->state) != edit_screen_mode){
        return API_ERR_WRONG_MODE;
    }
    file_save_motion(tmp_ctx);
    return API_OK;
}



// userdataのctxへkey1・key2の組とmode(有効にする画面)・actionを登録する。キーマップ配列は事前に確保しておく。
// 返り値: 成功API_OK、userdata・action NULLはAPI_ERR_NULL、上限到達・再確保失敗はログを残してAPI_ERR_NO_MEMORY(追加しない)。
static MY_TXT_EDITOR_RESULT api_key_mapping(void *userdata,wchar_t key1,wchar_t key2,MY_TXT_EDITOR_SCREEN_MODE mode,EDITOR_ACTION action){
    struct editor_input_context *ctx = (struct editor_input_context *)userdata;
    if(ctx == NULL || action == NULL){
        return API_ERR_NULL;
    }

    //ユーザーが指定できるキーのガード
    if(is_user_event_key(key1) != 0 || is_user_event_key(key2) != 0){
        return API_ERR_INVALID_ARG;
    }


    if(key_map_list_add(&ctx->input_manager.key_maps,key1,key2,mode,action) != 0){
        return API_ERR_NO_MEMORY;
    }
    return API_OK;
}


// apiへctxを接続し、editor_settings/so_file/settings_.soからST_INITを呼んで設定を登録する。
// 返り値: なし。読込失敗は登録せず戻り、成功したハンドルはctxが保持して終了時にdlcloseする。
void init_settings_src(MY_TXT_EDITOR_API *const api,struct editor_input_context *ctx){
    connect_api_mem_data(api,ctx);
   
    char *current_path = NULL;
    void *handle = load_current_settings_obj_c_file(ctx,&current_path);
    if(handle == NULL){
        //配列へ入れないパスはここで解放する
        free(current_path);
        error_log_write("handle null error");
        return;
    }

    void (*settings_init)(const MY_TXT_EDITOR_API *) = dlsym(handle,"ST_INIT");
    char *error = dlerror();
    if(error != NULL || settings_init == NULL){
        error_log_write("can not find ST_INIT\n");
        dlclose(handle);
        return;
    }
    //ハンドル配列が満杯ならパス配列と同じ確保数まで広げる
    DL_handle_data *handle_data = &ctx->dl_data.dl_handle_data;
    DL_load_path_data *path_data = &ctx->dl_data.dl_load_path_data;

    //パス配列を確保・拡張し、current_pathを追加する(解放はdestroy_dl_path)
    if(path_data->loading_dl_lib == NULL){
        path_data->now_loading_lib_allocate_num = 32;
        path_data->now_loading_lib_num = 0;
        path_data->loading_dl_lib =
            malloc(sizeof(char *) * path_data->now_loading_lib_allocate_num);
        if(path_data->loading_dl_lib == NULL){
            wrp_stderr_puts_("settings path list malloc error");
            free(current_path);
            dlclose(handle);
            return;
        }
    }
    else if(path_data->now_loading_lib_allocate_num <= path_data->now_loading_lib_num){
        size_t new_allocate_num = path_data->now_loading_lib_num * 2;
        char **tmp_paths =
            realloc(path_data->loading_dl_lib,sizeof(char *) * new_allocate_num);
        if(tmp_paths == NULL){
            wrp_stderr_puts_("settings path list realloc error");
            free(current_path);
            dlclose(handle);
            return;
        }
        path_data->loading_dl_lib = tmp_paths;
        path_data->now_loading_lib_allocate_num = new_allocate_num;
    }

    //ハンドル配列も確保・拡張し、パスと同じ添字で追加する
    if(handle_data->dl_handles_list == NULL){
        handle_data->dl_handles_list_allocate_num = 32;
        handle_data->dl_handles_list_num = 0;
        handle_data->dl_handles_list =
            malloc(sizeof(void *) * handle_data->dl_handles_list_allocate_num);
        if(handle_data->dl_handles_list == NULL){
            wrp_stderr_puts_("settings handle list malloc error");
            dlclose(handle);
            return;
        }
    }
    else if(handle_data->dl_handles_list_allocate_num <= handle_data->dl_handles_list_num){
        size_t new_allocate_num = handle_data->dl_handles_list_num * 2;
        void **tmp_handles =
            realloc(handle_data->dl_handles_list,sizeof(void *) * new_allocate_num);
        if(tmp_handles == NULL){
            wrp_stderr_puts_("settings handle list realloc error");
            dlclose(handle);
            return;
        }
        handle_data->dl_handles_list = tmp_handles;
        handle_data->dl_handles_list_allocate_num = new_allocate_num;
    }


    handle_data->dl_handles_list[handle_data->dl_handles_list_num++] = handle;
    path_data->loading_dl_lib[path_data->now_loading_lib_num++] = current_path;
    settings_init(api);
    return;
}

// ctxの登録一覧でchrの2文字と一致する全項目を探し、それぞれの処理へapiを渡して実行する。
// 返り値: なし。chrは2要素以上で、登録関数・ctx・apiは有効であること。不一致は何もしない。
void check_key_maps_entry(struct editor_input_context *ctx,wchar_t chr[2],MY_TXT_EDITOR_API *api){
    if(api == NULL || ctx == NULL)return;

    screen_state editor_screen_state = editor_get_screen_state(ctx->state);

    
    for(int i = 0;i < ctx->input_manager.key_maps.key_map_num;i++){
        //キーが押されているか
        if(ctx->input_manager.key_maps.key_map_list[i].ch[0] == chr[0] &&
            ctx->input_manager.key_maps.key_map_list[i].ch[1] == chr[1]){
                
            screen_state combed_screen_state = 
                comb_my_txt_editor_screen_mode_To_screen_state(
                    ctx->input_manager.key_maps.key_map_list[i].mode
                );
            //設定したスクリーンステートだったら実行する
            if(editor_screen_state == combed_screen_state){
                ctx->input_manager.key_maps.key_map_list[i].action_func(api);
            }
        }
    }
    return;
}

// userdataのctxへ、入力文字chrとmode(有効にする画面)・actionの入力イベントを登録する。
// 返り値: 成功API_OK、userdata・action NULLはAPI_ERR_NULL、再確保失敗はAPI_ERR_NO_MEMORY。

static MY_TXT_EDITOR_RESULT add_key_input_event_handle(void *userdata,wchar_t chr,MY_TXT_EDITOR_SCREEN_MODE mode,EDITOR_ACTION action){
    if(userdata== NULL || action == NULL){
        error_log_("argument error");
        return API_ERR_NULL;
    }

    struct editor_input_context *ctx = userdata;

    if(key_event_list_add(&ctx->input_manager.key_events,chr,mode,action) != 0){
        return API_ERR_NO_MEMORY;
    }
    return API_OK;
}

// ctxが持つキー入力イベント登録用の配列を解放する。
// 返り値: 成功時0、ctxがNULLなら-1。
int destroy_key_input_event_handle(struct editor_input_context *ctx){
    if(ctx == NULL){
        return -1;
    }

    key_event_list_destroy(&ctx->input_manager.key_events);
    return 0;
}


// add_dl_pathで登録したパスのうち、まだハンドルを持たない次の添字(=ハンドル件数)のものをdlopenする。
// current_pathには計算した最初にロードするパスを書き戻す(NULLはエラー時に戻る)。
// 返り値: 読込ハンドル、未登録・パス不正・読込失敗はNULL。*current_pathの所有権は呼び出し側にある。
static void *load_current_settings_obj_c_file(struct editor_input_context *ctx,char **current_path){
    if(ctx == NULL || current_path == NULL){
        error_log_("argument error");
        return NULL;
    }
    *current_path = NULL;
    
    char so_file_dir[PATH_MAX];
    if(editor_path_from_config_home(so_file_dir,sizeof(so_file_dir),SO_DIR_) != 0){
        error_log_("obj path error");
        return NULL;
    }
    
    if(get_path_type(so_file_dir) != PATH_TYPE_DIR){
        error_log_("caan not found settings directory");
        return NULL;
    }
    
    DIR *so_file_DIR = opendir(so_file_dir);
    if(so_file_DIR == NULL){
        error_log_("obj path error");
        return NULL;
    } 
    
    const struct dirent *obj_dirent = NULL;
    while((obj_dirent = readdir(so_file_DIR)) != NULL){

        if(strcmp(obj_dirent->d_name,FIRST_LOAD_SETTINGS_C_FILE_NAME) == 0){
            const size_t so_file_dir_len  = strlen(so_file_dir);
            const size_t dir_name_len     = strlen(obj_dirent->d_name);
            const size_t tmp_obj_path_size = so_file_dir_len + 1 + dir_name_len + 1;

            char *tmp_obj_path = malloc(tmp_obj_path_size);
            if(tmp_obj_path != NULL){
                memcpy(tmp_obj_path,so_file_dir,so_file_dir_len);
                tmp_obj_path[so_file_dir_len] = '/';
                memcpy(tmp_obj_path + so_file_dir_len + 1,
                    obj_dirent->d_name,dir_name_len);
                tmp_obj_path[so_file_dir_len + 1 + dir_name_len] = '\0';
                *current_path = tmp_obj_path;
            }
            break;
        }
    }
    closedir(so_file_DIR);

    if(*current_path == NULL || get_path_type(*current_path) != PATH_TYPE_FILE){
        error_log_("obj_path error");
        return NULL;
    }

    
    void *handle = dlopen(*current_path,RTLD_GLOBAL | RTLD_NOW);
    if(handle == NULL){
        error_log_("can not load settings library");
        char *dl_err_str = dlerror();
        error_log_write(dl_err_str);
        error_log_write(*current_path);
        return NULL;
    }
    return handle;
}



// ctxのキーマップ件数を参照するが、現実装ではイベント処理を行わない。
// 返り値: 常に0。ctxは非NULLとする。
int check_user_settings_event(struct editor_input_context *ctx){
    if(ctx == NULL){
        wrp_stderr_puts_("argument error");
        return -1;
    }

    //ショートカットキー処理
    size_t tmp_key_data_arry_num = 0;
    const key_data *tmp_key_data_arry = KL_GetLog(ctx->state,&tmp_key_data_arry_num);


    //ショートカットは2キー以上からなのでそれ以下は除外する
    if(tmp_key_data_arry_num > 0){
        if(tmp_key_data_arry_num > 1){
            //直近2入力がどちらも通常文字で、同じスクリーンステートのときだけショートカット判定する
            if(tmp_key_data_arry[tmp_key_data_arry_num - 1].input_result == OK &&
                tmp_key_data_arry[tmp_key_data_arry_num - 2].input_result == OK &&
                tmp_key_data_arry[tmp_key_data_arry_num - 1].screen_state ==
                tmp_key_data_arry[tmp_key_data_arry_num - 2].screen_state){
                wchar_t chr[2] =
                    {
                        tmp_key_data_arry[tmp_key_data_arry_num - 2].key,
                        tmp_key_data_arry[tmp_key_data_arry_num - 1].key
                    };
                check_key_maps_entry(ctx,chr,&ctx->editor_api);
            }
        }
        if(tmp_key_data_arry[tmp_key_data_arry_num - 1].input_result == OK){
            check_input_handle(ctx,tmp_key_data_arry[tmp_key_data_arry_num - 1].key);
        }
    }

    return 0;
}


// key_map_ptrの先頭キーを0へ書き換える。現実装では登録アクションを呼ばない。
// 返り値: 常に0。key_map_ptrは非NULLとする。
int call_user_key_mapping_event(key_map_data *key_map_ptr){
    *key_map_ptr->ch = 0;
    return 0;
}


// dl_pathをeditor_settings/直下からの相対パスとして絶対パスにし、ctxの読込パス配列へ追加する。
// 配列が未確保なら32件分を確保し、満杯なら2倍に広げる。追加した文字列はctxが所有し、destroy_dl_path()が解放する。
// 引数: ctx=読込状態を持つ入力context、dl_path=editor_settings/からの相対パス。 返り値: 成功0、引数不正・確保失敗・基準パス取得失敗は-1。
int add_dl_path(struct editor_input_context *ctx,char *dl_path){
    if(ctx == NULL || dl_path == NULL){
        wrp_stderr_puts_("argument error");
        return -1;
    }

    //初期化malloc
    if(ctx->dl_data.dl_load_path_data.loading_dl_lib == NULL){

        ctx->dl_data.dl_load_path_data.now_loading_lib_allocate_num = 32;
        ctx->dl_data.dl_load_path_data.now_loading_lib_num = 0;
        ctx->dl_data.dl_load_path_data.loading_dl_lib = malloc(sizeof(char *) * ctx->dl_data.dl_load_path_data.now_loading_lib_allocate_num);
        if(ctx->dl_data.dl_load_path_data.loading_dl_lib == NULL){
            wrp_stderr_puts_("malloc error");
            return -1;
        }
    }
    else if(ctx->dl_data.dl_load_path_data.now_loading_lib_allocate_num <= ctx->dl_data.dl_load_path_data.now_loading_lib_num){
        char **tmp_dl_path = realloc(ctx->dl_data.dl_load_path_data.loading_dl_lib,sizeof(char *) * ctx->dl_data.dl_load_path_data.now_loading_lib_num * 2);
        if(tmp_dl_path == NULL){
            wrp_stderr_puts_("realloc error");
            return -1;
        }
        ctx->dl_data.dl_load_path_data.loading_dl_lib = tmp_dl_path;
        ctx->dl_data.dl_load_path_data.now_loading_lib_allocate_num = ctx->dl_data.dl_load_path_data.now_loading_lib_num * 2;
    }


    //絶対パス判定
    //先頭が'/'なら絶対パスとして扱う
    if(dl_path[0] == '/'){
        if(access(dl_path,F_OK | R_OK) != 0){
            return -1;
        }

        struct stat dl_path_state;
        if(stat(dl_path,&dl_path_state) != 0){
            return -1;
        }

        if(!S_ISREG(dl_path_state.st_mode)){
            return -1;
        }
        ctx->dl_data.dl_load_path_data.loading_dl_lib[ctx->dl_data.dl_load_path_data.now_loading_lib_num] = strdup(dl_path);
        ctx->dl_data.dl_load_path_data.now_loading_lib_num++;
    }
    //相対パスの処理
    else{

        // 基準ディレクトリはPATH_MAXで必ず収まるので固定配列で取り、結合後の文字列だけ必要な長さで確保する
        char base_dir[PATH_MAX];
        if(editor_path_from_config_home(base_dir,sizeof(base_dir),EDITOR_SETTINGS_DIR_) != 0){
            wrp_stderr_puts_("can not get settings dir");
            return -1;
        }
        
        size_t full_path_size = strlen(base_dir) + strlen("/") + strlen(dl_path) + 1;
        char *full_path = malloc(full_path_size);
        if(full_path == NULL){
            wrp_stderr_puts_("malloc error");
            return -1;
        }
        snprintf(full_path,full_path_size,"%s/%s",base_dir,dl_path);
        editor_log(full_path,NULL,NULL,NULL,0);
        if(access(full_path,F_OK) != 0){
            free(full_path);
            error_log_("dl path cannot access");
            return -1;
        }

        //editor_log_msgメッセージ作成
        const char log_msg[] = "DL Path Add SUCCESS: ";
        size_t log_msg_len   = strlen(log_msg);
        size_t full_path_len = strlen(full_path);
        size_t jointed_msg_len = log_msg_len + full_path_len + 1;

        char editor_msg[jointed_msg_len];
        editor_msg[0] = NUL_;

        memcpy(editor_msg,log_msg,log_msg_len);
        memcpy(editor_msg + log_msg_len,full_path,full_path_len);

        editor_msg[log_msg_len + full_path_len] = NUL_;
        editor_log_msg_(editor_msg);

        //dl path追加
        ctx->dl_data.dl_load_path_data.loading_dl_lib[ctx->dl_data.dl_load_path_data.now_loading_lib_num] = full_path;
        ctx->dl_data.dl_load_path_data.now_loading_lib_num++;
    }
    return 0;
}

// add_dl_pathで保持したパス文字列と、それを指す配列を開放し、空の状態へ戻す。
// 返り値: 成功0、ctxがNULLなら-1。
int destroy_dl_path(struct editor_input_context *ctx){
    if(ctx == NULL){
        wrp_stderr_puts_("argument error");
        return -1;
    }

    for(size_t i = 0;i < ctx->dl_data.dl_load_path_data.now_loading_lib_num;i++){
        free(ctx->dl_data.dl_load_path_data.loading_dl_lib[i]);
    }
    free(ctx->dl_data.dl_load_path_data.loading_dl_lib);
    ctx->dl_data.dl_load_path_data.loading_dl_lib = NULL;
    ctx->dl_data.dl_load_path_data.now_loading_lib_num = 0;
    ctx->dl_data.dl_load_path_data.now_loading_lib_allocate_num = 0;

    for(size_t i = 0;i < ctx->dl_data.dl_handle_data.dl_handles_list_num;i++){
        dlclose(ctx->dl_data.dl_handle_data.dl_handles_list[i]);
    }
    free(ctx->dl_data.dl_handle_data.dl_handles_list);
    ctx->dl_data.dl_handle_data.dl_handles_list = NULL;
    ctx->dl_data.dl_handle_data.dl_handles_list_num = 0;
    ctx->dl_data.dl_handle_data.dl_handles_list_allocate_num = 0;

    return 0;
}

// 入力文字chrと現在の画面に一致する登録済みキーイベントのコールバックを実行する。
// 返り値: 成功時0、ctxがNULLなら-1。
static int check_input_handle(struct editor_input_context *ctx,wchar_t chr){
    if(ctx == NULL){
        error_log_("argument error");
        return -1;
    }

    screen_state editor_screen_state = editor_get_screen_state(ctx->state);

    for(int i = 0; i < ctx->input_manager.key_events.key_event_num;i++){
        if(ctx->input_manager.key_events.key_event_list[i].chr == chr &&
            editor_screen_state ==
                comb_my_txt_editor_screen_mode_To_screen_state(ctx->input_manager.key_events.key_event_list[i].mode)){
            ctx->input_manager.key_events.key_event_list[i].action_func(&ctx->editor_api);
        }
    }
    return 0;
}

// 現在の画面モードを*modeへ書く。返り値: 成功API_OK、NULL引数はAPI_ERR_NULL(modeが有効なら*modeはUNKNOWN_MODE)。
MY_TXT_EDITOR_RESULT get_editor_screen_mode(const MY_TXT_EDITOR_API *api,MY_TXT_EDITOR_SCREEN_MODE *mode){
    if(mode == NULL){
        return API_ERR_NULL;
    }
    *mode = UNKNOWN_MODE;

    if(api == NULL || api->userdata == NULL){
        return API_ERR_NULL;
    }

    struct editor_input_context *ctx = api->userdata;
    screen_state scr_state = editor_get_screen_state(ctx->state);
    *mode = comb_screen_state_To_my_txt_editor_screen_mode(scr_state);
    return API_OK;
}


// 公開API: 編集画面でテキストカーソルを指定行へ移動する。
// 返り値: 成功時API_OK、引数不正はAPI_ERR_INVALID_ARG、編集画面以外はAPI_ERR_WRONG_MODE。
static MY_TXT_EDITOR_RESULT set_text_cursor_row(const MY_TXT_EDITOR_API *api,int row){
    if(api == NULL || row < 0){
        return API_ERR_INVALID_ARG;
    }

    struct editor_input_context *ctx = api->userdata;
    struct editor_state *state = ctx->state; 

    if(ctx == NULL || state == NULL){
        return API_ERR_INVALID_ARG;
    }

    if(editor_get_screen_state(state) != edit_screen_mode){
        return API_ERR_WRONG_MODE;
    }

    if(row > state->settings_data->default_load_line_size){
        return API_ERR_INVALID_ARG;
    }      
    
    move_view_to_line(state,row,0);

    return API_OK;
}


// chrがユーザーがショートカット/入力イベントに指定できるキーかを判定する。現状は英数字(iswalnum)のみ許可する。
// 引数: chr=判定するキー文字。 返り値: 指定できる(英数字)なら0、できないなら-1。
static int is_user_event_key(wchar_t chr){
    if(iswalnum(chr)){
        return 0;
    }
    return -1;
}


// ユーザー設定用API。編集画面のカーソル位置へ文字chrを1文字入力する(キー判定やショートカットは通さず、通常の文字入力と同じ処理を行う)。
// 引数: api=ユーザー設定へ渡すAPI(userdataにeditor_input_contextを持つ)、chr=入力する文字。
// 返り値: 成功API_OK、api・ctx・state NULLまたは編集画面以外はAPI_ERR_INVALID_ARG。
static MY_TXT_EDITOR_RESULT input_char(const MY_TXT_EDITOR_API *api,wchar_t chr){
    if(api == NULL){
        return API_ERR_INVALID_ARG;
    }

    struct editor_input_context *ctx = api->userdata;
    struct editor_state *state = ctx->state;

    if(ctx == NULL || state == NULL){
        return API_ERR_INVALID_ARG;
    }

    if(editor_get_screen_state(state) != edit_screen_mode){
        return API_ERR_INVALID_ARG;
    }

    handle_char_input(ctx->win,chr,state);
    return API_OK;
}

// ユーザー設定用API。現在のカーソル行の桁位置をcolへ移動する。行のセル数を超える場合は行末に丸める。
// 引数: api=ユーザー設定へ渡すAPI、col=移動先の桁(0以上)。
// 返り値: 成功API_OK、api NULL・colが負・ctx/state NULL・現在行が空(セル数0以下)はAPI_ERR_INVALID_ARG。
static MY_TXT_EDITOR_RESULT set_text_cursor_col(const MY_TXT_EDITOR_API *api,int col){
    if(api == NULL || col < 0){
        return API_ERR_INVALID_ARG;
    }


    struct editor_input_context *ctx = api->userdata;
    struct editor_state *state = ctx->state;

    if(ctx == NULL || state == NULL){
        return API_ERR_INVALID_ARG;
    }

    int logical_line = editor_cursor_logical_line_pos(state);
    int line_cell_num = editor_line_len(state,logical_line);
    if(line_cell_num <= 0){
        return API_ERR_INVALID_ARG;
    }
    //行が持つセル数内に丸める
    col = (line_cell_num < col)?line_cell_num:col;

    state->cursor.file_pos.x = col;

    return API_OK;
}


// 公開API: 直近n件の入力を取り消す予定の関数。現在は引数検査のみで取り消しは行わない。
// 返り値: 成功時API_OK、引数不正はAPI_ERR_INVALID_ARG。
static MY_TXT_EDITOR_RESULT undo_text_input(const MY_TXT_EDITOR_API *api,size_t n){
    if(api == NULL || n == 0){
        return API_ERR_INVALID_ARG;
    }
    struct editor_input_context *ctx = api->userdata;
    struct editor_state *state = ctx->state;
    (void)state;

        

    
    return API_OK;
}



// 公開API: 指定した画面モードへの切り替えを要求し、画面状態の履歴へ追加する。
// 返り値: 成功時API_OK、引数不正やUNKNOWN_MODEはAPI_ERR_INVALID_ARG。
static MY_TXT_EDITOR_RESULT request_change_edior_screen_mode(
        const MY_TXT_EDITOR_API *api,MY_TXT_EDITOR_SCREEN_MODE mode){
    if(api == NULL || mode == UNKNOWN_MODE){
        return API_ERR_INVALID_ARG;
    }

    struct editor_input_context *ctx = api->userdata;
    if(ctx == NULL){
        return API_ERR_INVALID_ARG;
    }
    
    screen_state combed_state = 
        comb_my_txt_editor_screen_mode_To_screen_state(mode);
    editor_set_screen_state(ctx->state,combed_state);

    return API_OK;
}



// 公開API: ワイド文字列のパスを変換し、設定プログラムの読込パスとして登録する。
// 返り値: 成功時API_OK、変換に失敗したらAPI_ERR_INVALID_ARG。
static MY_TXT_EDITOR_RESULT load_settings_src_file(const MY_TXT_EDITOR_API *api,const wchar_t *src_path){

    struct editor_input_context *ctx = api->userdata;


    size_t wchr_len = wcslen(src_path);

    char combed_path[wchr_len + 1];

    size_t combed_len = wcstombs(combed_path,src_path,wchr_len + 1);
    if(combed_len == (size_t)(-1)){
        return API_ERR_INVALID_ARG;
    }
    
    if(add_dl_path(ctx,combed_path) != 0){
        return API_ERR_INVALID_ARG;
    }

    void *tmp_handle = 
        dlopen(combed_path,RTLD_GLOBAL | RTLD_GLOBAL);    
    
    if(tmp_handle == NULL){
        error_log_("dlopen NULL error");
        return API_ERR_INVALID_ARG;
    }

    if(add_dl_handle_ptr(
        tmp_handle,
            &ctx->dl_data.dl_handle_data) != 0){

        return API_ERR_INVALID_ARG;
    }

    return API_OK;
}



// dlopenで得たハンドルをhandle_dataの配列へ追加する。配列が満杯なら拡張する。
// 返り値: 成功時0、引数がNULLなら-1。
int add_dl_handle_ptr(void **dl_handle_ptr,DL_handle_data *handle_data){
    if(*dl_handle_ptr == NULL || handle_data == NULL){
        return -1;
    }

    //dl handle配列拡張処理
    if(handle_data->dl_handles_list_allocate_num <= 
                    handle_data->dl_handles_list_num){
        
        void **tmp_handle_list 
            = realloc(
                handle_data->dl_handles_list,
                handle_data->dl_handles_list_num * 2
                );

        if(tmp_handle_list == NULL){
            return -1;
        }

        handle_data->dl_handles_list_allocate_num = 
                    handle_data->dl_handles_list_num * 2;
                    
        handle_data->dl_handles_list = tmp_handle_list;

    }
    
    handle_data->
        dl_handles_list[handle_data->dl_handles_list_num] = *dl_handle_ptr;

    handle_data->dl_handles_list_num++;
    return 0;
}


// src_pathの設定プログラムを読込パスへ登録し、成功したら設定APIを初期化する。
// 返り値: 引数不正なら-1、それ以外は0(登録に失敗しても0を返す)。
int load_first_settings_program_file(struct editor_input_context *restrict ctx){
    if(ctx == NULL){
        return -1;
    }
    

    init_settings_src(&ctx->editor_api,ctx);
    
    return 0;
}


int dl_handle_path_add(DL_load_path_data *path_data,const char *path){
    
    if(path_data->loading_dl_lib == NULL){
        const int path_data_start_size = 16;
        path_data->loading_dl_lib = malloc(sizeof(char *) * path_data_start_size);
        if(path_data->loading_dl_lib == NULL){
            path_data->now_loading_lib_allocate_num = 0;
            path_data->now_loading_lib_num = 0;
            wrp_stderr_puts_("malloc error");
            return -1;
        }
        path_data->now_loading_lib_allocate_num = path_data_start_size;
        path_data->now_loading_lib_num = 0;
    }
    else if(path_data->now_loading_lib_allocate_num <= path_data->now_loading_lib_num){
        char **tmp_char = realloc(path_data->loading_dl_lib,path_data->now_loading_lib_num * 2);
        if(tmp_char == NULL){
            wrp_stderr_puts_("realloc error");
            return -1;
        }
        path_data->loading_dl_lib = tmp_char;
        path_data->now_loading_lib_allocate_num = path_data->now_loading_lib_num * 2;
    }  

    path_data->loading_dl_lib[path_data->now_loading_lib_num] = strdup(path);
    path_data->now_loading_lib_num++;
    return 0;
}

int dl_handle_data_add(DL_handle_data *handle_data,void *handle){

    if(handle_data->dl_handles_list == NULL){
        handle_data->dl_handles_list_allocate_num = 16;
        handle_data->dl_handles_list = malloc(sizeof(void *) * handle_data->dl_handles_list_allocate_num);
        if(handle_data->dl_handles_list == NULL){
            handle_data->dl_handles_list_allocate_num = 0;
            handle_data->dl_handles_list_num = 0;
            wrp_stderr_puts_("malloc error");
            return -1;
        }
        handle_data->dl_handles_list_num = 0;
    }
    else if(handle_data->dl_handles_list_allocate_num <= handle_data->dl_handles_list_num){
        void **tmp_handle_list = realloc(handle_data->dl_handles_list,handle_data->dl_handles_list_num * 2);
        if(tmp_handle_list == NULL){
            wrp_stderr_puts_("realloc error");
            return -1;
        }
        handle_data->dl_handles_list = tmp_handle_list;
        handle_data->dl_handles_list_allocate_num = handle_data->dl_handles_list_num * 2;
    }

    handle_data->dl_handles_list[handle_data->dl_handles_list_num] = handle;
    handle_data->dl_handles_list_num++;
    return 0;
}