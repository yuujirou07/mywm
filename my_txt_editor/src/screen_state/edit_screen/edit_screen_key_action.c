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

// EDIT_ACT_BACKSPACE: カーソル左の1文字を行内・行跨ぎで削除する。
void edit_key_action_backspace(struct editor_input_context *ctx){
    struct editor_state *state = ctx->state;

    reduce_edit_comp_candidacy_part_data(state);
    handle_backspace(&ctx->syntax_data, state);
    if(SETTINGS_DATA[SETTINGS_ID_LSP_USE].ValueData.Value.bool_value){
        send_lsp_did_change(ctx);
    }
    if(SETTINGS_DATA[SETTINGS_ID_BUILT_IN_SYNTAX].ValueData.Value.bool_value){
        set_syntax_data(&ctx->syntax_data,state);
    }
}

// EDIT_ACT_APPLY_COMPLETION: 選択中の補完候補を本文へ反映する(カーソル表示中)。
void edit_key_action_apply_completion(struct editor_input_context *ctx){
    struct editor_state *state = ctx->state;

    if(SETTINGS_DATA[SETTINGS_ID_BUILT_IN_SYNTAX].ValueData.Value.bool_value){
        syntax *tmp_syntax = &ctx->syntax_data;
        apply_completion_to_editor(tmp_syntax,state);
    }
    if(SETTINGS_DATA[SETTINGS_ID_BUILT_IN_SYNTAX].ValueData.Value.bool_value){
        set_syntax_data(&ctx->syntax_data,state);
    }
    state->render_flags |= RENDER_LINE_STATUS;
}

// EDIT_ACT_TAB: インデントを挿入し補完候補を初期化する(カーソル表示中)。
void edit_key_action_tab(struct editor_input_context *ctx){
    struct editor_state *state = ctx->state;

    init_edit_comt_candidacy_part_data(state);
    handle_tab(ctx->win, state);
    if(SETTINGS_DATA[SETTINGS_ID_BUILT_IN_SYNTAX].ValueData.Value.bool_value){
        set_syntax_data(&ctx->syntax_data,state);
    }
    state->render_flags |= RENDER_LINE_STATUS;
}

// EDIT_ACT_CURSOR_UP/DOWN/LEFT/RIGHT: 矢印キーkeyの方向へカーソルを動かす(カーソル表示中)。
void edit_key_action_cursor_move(struct editor_input_context *ctx, wint_t key){
    struct editor_state *state = ctx->state;

    handle_input_allow(&ctx->syntax_data, state,key);
    if(SETTINGS_DATA[SETTINGS_ID_BUILT_IN_SYNTAX].ValueData.Value.bool_value){
        set_syntax_data(&ctx->syntax_data,state);
    }
    state->render_flags |= RENDER_LINE_STATUS;
}

// EDIT_ACT_INPUT_CHAR: 印刷可能文字chを現在位置へ挿入する。
// カーソル非表示中は、論理行を見える位置へ戻してから入力する。
void edit_key_action_input_char(struct editor_input_context *ctx, wint_t ch){
    struct editor_state *state = ctx->state;

    if(!state->cursor.is_cur_show){
        if(editor_line_limit(state) == 0){
            return;
        }
        move_view_to_line(state, state->cursor.file_pos.y, state->cursor.file_pos.x);
        my_cur_set(state,true);
    }

    handle_char_input(ctx->win, (wchar_t)ch, state);
    if(SETTINGS_DATA[SETTINGS_ID_LSP_USE].ValueData.Value.bool_value){
        send_lsp_did_change(ctx);
    }
    if(SETTINGS_DATA[SETTINGS_ID_BUILT_IN_SYNTAX].ValueData.Value.bool_value){
        set_syntax_data(&ctx->syntax_data,state);
    }
    state->render_flags |= RENDER_LINE_STATUS;
}

// EDIT_ACT_RESTORE_CURSOR: カーソル非表示中に矢印を受けたとき、カーソル行を見える位置へ戻す。
void edit_key_action_restore_cursor(struct editor_input_context *ctx){
    struct editor_state *state = ctx->state;

    // nは現在の論理行。move_view_to_line()がstateを書き換える前に保持する。
    int n = editor_cursor_logical_line_pos(state);
    my_cur_set(state,true);
    move_view_to_line(state, n - 1, 0);

    if(SETTINGS_DATA[SETTINGS_ID_BUILT_IN_SYNTAX].ValueData.Value.bool_value){
        set_syntax_data(&ctx->syntax_data,state);
    }

    if(SETTINGS_DATA[SETTINGS_ID_AUTO_COMPLETE_ENABLED].ValueData.Value.bool_value){
        state->edit_input_complete_data.show = true;
        state->render_flags |= RENDER_FILE_DATA;
    }
}

// CMN_ACT_MOUSE: マウスイベントを編集画面で処理する。
void edit_key_action_mouse(struct editor_input_context *ctx){
    struct editor_state *state = ctx->state;

    handle_mouse(ctx, 0);
    state->render_flags |= RENDER_LINE;
}

// action_idに対応した処理を実行する。
// 返り値: 実行したら0、終了要求(CMN_ACT_QUIT)なら1、未対応のIDなら-1。
int edit_key_action_dispatch(struct editor_input_context *ctx,key_action_id action,wint_t ch){
    switch(action){
        case EDIT_ACT_ENTER_LINE_JUMP:   edit_key_action_enter_line_jump(ctx); return 0;
        case EDIT_ACT_ENTER_FILE_BROWSE: edit_key_action_enter_file_browse(ctx); return 0;
        case EDIT_ACT_SAVE:              edit_key_action_save(ctx); return 0;
        case EDIT_ACT_SHOW_FILETREE:     edit_key_action_show_filetree(ctx); return 0;
        case EDIT_ACT_ENTER_COMMAND:     edit_key_action_enter_command(ctx); return 0;
        case EDIT_ACT_LSP_COMPLETION:    edit_key_action_lsp_completion(ctx); return 0;
        case EDIT_ACT_BACKSPACE:         edit_key_action_backspace(ctx); return 0;
        case EDIT_ACT_APPLY_COMPLETION:  edit_key_action_apply_completion(ctx); return 0;
        case EDIT_ACT_TAB:               edit_key_action_tab(ctx); return 0;
        // 矢印は押されたキーをそのまま渡す(方向で挙動が変わる)。
        case EDIT_ACT_CURSOR_UP:
        case EDIT_ACT_CURSOR_DOWN:
        case EDIT_ACT_CURSOR_LEFT:
        case EDIT_ACT_CURSOR_RIGHT:      edit_key_action_cursor_move(ctx,ch); return 0;
        case EDIT_ACT_INPUT_CHAR:        edit_key_action_input_char(ctx,ch); return 0;
        case EDIT_ACT_RESTORE_CURSOR:    edit_key_action_restore_cursor(ctx); return 0;
        case CMN_ACT_MOUSE:              edit_key_action_mouse(ctx); return 0;
        case CMN_ACT_QUIT:               return 1;
        default:                         return -1;
    }
}
