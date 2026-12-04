// 編集画面(edit_screen_mode)でキーが押されたときの処理を置く。
// キーと操作IDの対応は builtin_key_binding.h の表が持つ。

#include "editor_types.h"
#include "editor_screen.h"
#include "keyboard/builtin_key_binding.h"



#include "lsp_src/lsp_settings.h"

// EDIT_ACT_ENTER_LINE_JUMP: 行ジャンプ入力へ移る。
void edit_key_action_enter_line_jump(struct editor_input_context *ctx){
    struct editor_state *state = ctx->state;

    editor_set_screen_state(state, line_jump_mode);
    reset_jump_mode(state);
    state->render_flags |= RENDER_LINE_JUMP;
}

// EDIT_ACT_ENTER_FILE_BROWSE: カーソルを隠してファイルブラウザへ移る。
void edit_key_action_enter_file_browse(struct editor_input_context *ctx){
    struct editor_state *state = ctx->state;

    my_cur_set(state,false);
    editor_set_screen_state(state, file_browse_screen_mode);
    state->render_flags |= RENDER_FILE_BROWSE;
}

// EDIT_ACT_SAVE: 現在のバッファをファイルへ保存する。
void edit_key_action_save(struct editor_input_context *ctx){
    file_save_motion(ctx);
}

// EDIT_ACT_SHOW_FILETREE: ファイルツリーを表示してフォーカスを移す。
void edit_key_action_show_filetree(struct editor_input_context *ctx){
    struct editor_state *state = ctx->state;
    WINDOW *win = ctx->win;

    editor_set_screen_state(state,filetree_screen_mode);
    // 編集領域をツリーの幅だけ右へ寄せる。
    int x;
    int y;
    getmaxyx(win, y, x);
    struct box tmp_ft_box = 
        {(struct pos){0,0},x / FILETREE_WIDTH_DIV_,y};
    show_filetree(ctx,tmp_ft_box);
    my_cur_set(state,false);
}

// EDIT_ACT_ENTER_COMMAND: コマンド入力へ移る。
void edit_key_action_enter_command(struct editor_input_context *ctx){
    struct editor_state *state = ctx->state;

    editor_set_screen_state(state,editor_command_mode);
    cursor_set_command_mode_position(state);
}

// EDIT_ACT_LSP_COMPLETION: 補完要求を言語サーバーへ送る(デバッグ用)。
void edit_key_action_lsp_completion(struct editor_input_context *ctx){
    struct editor_state *state = ctx->state;

    struct lsp_process *lsp = lsp_get_active(ctx);
    if(lsp != NULL){
        lsp_send_completion(lsp->to_server_fd,state);
    }
}
