#include <stdlib.h>
#include "keyboard/key_event.h"
#include "/home/yuujirou07/vscode_proj/mywm/my_txt_editor/include/keyboard/builtin_key_binding.h"
#include "editor_log.h"
#include"editor.h"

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




int key_input_event_handle(struct editor_input_context *ctx,screen_state screen_state,wchar_t wchr){
    if(ctx == NULL){
        return -1;
    }
    if(screen_state >= screen_state_log_error_mode || BUILTIN_BINDING_TABLES_NUM <= screen_state){
        error_log_("screen state over flow");
        return -1;
    }


    builtin_binding_table binding_table = BUILTIN_BINDING_TABLES[screen_state]; 

    
    for(int i = 0;i < binding_table.count;i++){
        key_binding key_binding_idx = binding_table.bindings[i];      
        if(key_binding_idx.key == wchr && 
            key_check_ivent_condition(
                ctx->state,
                screen_state,
                key_binding_idx) == 0)
        {
            key_action_id action_id = {0};
            size_t action_range = 0;
            check_func_to_action_mapping_table(
                screen_state,
                &action_id,
                &action_range
            );


        }

    }


    
}

int key_check_ivent_condition(const struct editor_state *state,screen_state scr_state,key_binding binding){
    switch(binding.cond){
        case BIND_ANY:
            return (!(binding.mode == scr_state));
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

// scr_stateの画面が使う操作IDの開始値(*action_offset)と件数(*action_range)を返す。
// 件数は総数(_ACT_NUM)から開始値を引いたもの(例: 編集画面なら100〜115の16件)。
// 表の添字は action_id - *action_offset で求める。
// 返り値: 成功0、画面別の表を持たない画面・引数不正-1。
int check_func_to_action_mapping_table(screen_state scr_state,
                                       key_action_id *action_offset,
                                       size_t *action_range){
    if(action_offset == NULL || action_range == NULL){
        return -1;
    }

    // 各画面のenumの先頭値が、その画面の操作IDの開始番号(100,200,...)。
    key_action_id offset = 0;
    size_t range = 0;
    switch(scr_state){
        case edit_screen_mode:
            offset = EDIT_ACT_BACKSPACE;
            range  = (size_t)(EDIT_ACT_NUM - EDIT_ACT_BACKSPACE);
            break;
        case filetree_screen_mode:
            offset = FT_ACT_SELECT_UP;
            range  = (size_t)(FT_ACT_NUM - FT_ACT_SELECT_UP);
            break;
        case file_browse_screen_mode:
            offset = FB_ACT_ENTER_EDIT;
            range  = (size_t)(FB_ACT_NUM - FB_ACT_ENTER_EDIT);
            break;
        case line_jump_mode:
            offset = JUMP_ACT_DIGIT;
            range  = (size_t)(JUMP_ACT_NUM - JUMP_ACT_DIGIT);
            break;
        case setting_screen_mode:
            offset = SET_ACT_BACK;
            range  = (size_t)(SET_ACT_NUM - SET_ACT_BACK);
            break;
        case editor_command_mode:
            offset = CMD_ACT_INPUT_CHAR;
            range  = (size_t)(CMD_ACT_NUM - CMD_ACT_INPUT_CHAR);
            break;
        case ask_make_file_mode:
            offset = MKFILE_ACT_CHAR;
            range  = (size_t)(MKFILE_ACT_NUM - MKFILE_ACT_CHAR);
            break;
        default:
            // start_menu / error / log_error は画面別の表を持たない。
            return -1;
    }

    *action_offset = offset;
    *action_range = range;
    return 0;
}


int key_action_dispatch_by_screen(struct editor_input_context *ctx,wchar_t wchr,
                                    screen_state scr_state,key_action_id action_id){


    


}








