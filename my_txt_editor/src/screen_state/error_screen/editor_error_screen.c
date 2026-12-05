#include <string.h>
#include "editor_log.h"
#include "editor_color.h"

// Enterが押されたら遷移元に応じた画面へ戻す。返り値: 続けるなら0。
int handle_error_screen_input(struct editor_state *state, wint_t ch){

    if(ch == KEY_ENTER || ch == '\n' || ch == '\r'){
        clear();
        enum screen_state previous_state = editor_get_screen_state_log(state,1);
        // start menu由来のfile browserで発生したエラーでは、2つ前が戻り先になる。
        enum screen_state previous_previous_state =
            editor_get_screen_state_log(state,2);

        if(previous_state == start_menu_screen_mode ||
           (previous_state == file_browse_screen_mode &&
            previous_previous_state == start_menu_screen_mode)){
            my_cur_set(state,false);
            editor_set_screen_state(state, start_menu_screen_mode);
        }
        else{
            my_cur_set(state,true);
            editor_set_screen_state(state, edit_screen_mode);
            state->render_flags |= RENDER_EDIT_SCREEN_BASE;
            state->render_flags |= RENDER_FILETREE;
            state->render_flags |= RENDER_FILE_DATA;
        }
        
    }
    return 0;
}

// エラー画面の表示は error_screen_draw.c が持つ。

