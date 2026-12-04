// エラー画面(error_screen_mode)でキーが押されたときの処理を置く。
// キーと操作IDの対応は builtin_key_binding.h の表が持つ。

#include "editor_types.h"
#include "editor_screen.h"
#include "keyboard/builtin_key_binding.h"


// エラー画面でEnterが押されたとき、遷移元に応じた画面へ戻す。
void error_key_action_back(struct editor_state *state){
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
