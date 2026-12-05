#include <stdlib.h>
#include "keyboard/key_event.h"
#include "/home/yuujirou07/vscode_proj/mywm/my_txt_editor/include/keyboard/builtin_key_binding.h"
#include "editor_log.h"
#include"editor.h"
#include "editor_screen.h"

#define KEY_EVENT_INIT_ALLOCATE_NUM_ 32 // 入力イベント配列の初期確保数。

int key_event_list_add(key_event_list_data *list,wchar_t chr,
                       MY_TXT_EDITOR_SCREEN_MODE mode,EDITOR_ACTION action){
    if(list == NULL || action == NULL){
        error_log_("argument error");
        return -1;
    }

    if(list->key_event_allocate_num <= list->key_event_num){
        int new_num = (list->key_event_allocate_num == 0) ?
            KEY_EVENT_INIT_ALLOCATE_NUM_ : list->key_event_allocate_num * 2;
        key_event_data *tmp_list = realloc(list->key_event_list,sizeof(key_event_data) * new_num);
        if(tmp_list == NULL){
            wrp_stderr_puts_("key event realloc error");
            return -1;
        }
        list->key_event_list = tmp_list;
        list->key_event_allocate_num = new_num;
    }

    key_event_data *tmp_key_event = &list->key_event_list[list->key_event_num];
    tmp_key_event->chr = chr;
    tmp_key_event->mode = mode;
    tmp_key_event->action_func = action;
    list->key_event_num++;
    return 0;
}

void key_event_list_destroy(key_event_list_data *list){
    if(list == NULL){
        return;
    }
    free(list->key_event_list);
    list->key_event_list = NULL;
    list->key_event_num = 0;
    list->key_event_allocate_num = 0;
}




// screen_stateに対応する組み込み表を返す。表の並びはenumの値と一致しないため、
// 配列の添字ではなく各要素のmodeで探す。見つからなければNULL。
static const builtin_binding_table *find_builtin_binding_table(screen_state state){
    for(int i = 0;i < BUILTIN_BINDING_TABLES_NUM;i++){
        if(BUILTIN_BINDING_TABLES[i].mode == state){
            return &BUILTIN_BINDING_TABLES[i];
        }
    }
    return NULL;
}

int key_input_event_handle(struct editor_input_context *ctx,screen_state screen_state,wchar_t wchr){
    if(ctx == NULL){
        return -1;
    }
    if(screen_state >= screen_state_log_error_mode){
        error_log_("screen state over flow");
        return -1;
    }


    const builtin_binding_table *binding_table = find_builtin_binding_table(screen_state);
    if(binding_table == NULL){
        // start_menu / error は画面別の表を持たない。
        return -1;
    }

    
    for(int i = 0;i < binding_table->count;i++){
        key_binding key_binding_idx = binding_table->bindings[i];      
        // key_check_ivent_conditionは「条件成立=0」を返す。
        if(key_binding_idx.key == wchr && 
            key_check_ivent_condition(
                ctx->state,
                screen_state,
                key_binding_idx) == 0)
        {
            return key_action_dispatch_by_screen(ctx,wchr,screen_state,key_binding_idx.action);
        }

    }
    
    // 表に一致するキーが無かった。
    return -1;
}

// 条件condが成立するなら0、成立しないなら非0を返す(一致=0の慣習に合わせる)。
int key_check_ivent_condition(const struct editor_state *state,screen_state scr_state,key_binding binding){
    switch(binding.cond){
        case BIND_ANY:
            return !(binding.mode == scr_state);
        case BIND_CURSOR_SHOWN:
            return (int)!state->cursor.is_cur_show;
        case BIND_CURSOR_HIDDEN:
            return (int)state->cursor.is_cur_show;
        case BIND_FT_SEARCH_ON:
            return (int)!state->file_tree_data.ft_search_data.is_search_mode;
        case BIND_FT_SEARCH_OFF:
            return (int)state->file_tree_data.ft_search_data.is_search_mode;
        default:
            return 1;
    }
}


int key_action_dispatch_by_screen(struct editor_input_context *ctx,wchar_t wchr,
                                    screen_state scr_state,key_action_id action_id){
    if(ctx == NULL){
        return -1;
    }

    // 画面ごとの実行関数へ振り分ける。各画面側がaction_idのswitchを持つ。
    switch(scr_state){
        case edit_screen_mode:
            return edit_key_action_dispatch(ctx,action_id,(wint_t)wchr);
        case filetree_screen_mode:
            return ft_key_action_dispatch(ctx,action_id,(wint_t)wchr);
        case file_browse_screen_mode:
            return fb_key_action_dispatch(ctx,action_id,(wint_t)wchr);
        case line_jump_mode:
            return jump_key_action_dispatch(ctx,action_id,(wint_t)wchr);
        case setting_screen_mode:
            return set_key_action_dispatch(ctx,action_id,(wint_t)wchr);
        case editor_command_mode:
            return cmd_key_action_dispatch(ctx,action_id,(wint_t)wchr);
        case ask_make_file_mode:
            return mkfile_key_action_dispatch(ctx,action_id,(wint_t)wchr);
        default:
            // start_menu / error / log_error は操作IDの表を持たない。
            return -1;
    }
}








