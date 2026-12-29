#ifndef TXT_EDITOR_SCREEN_H_
#define TXT_EDITOR_SCREEN_H_

#include "editor_types.h"
#include "editor.h"
#include "editor_syntax.h"
#include "keyboard/builtin_key_binding.h"


// 画面別の入力ハンドラ。実体は行末のコメント先。
int handle_edit_screen_input(struct editor_input_context *ctx, int input_result, wint_t ch); // screen_state/editor_edit_screen.c
int fb_handle_screen_input(struct editor_input_context *ctx, int input_result, wint_t ch); // screen_state/editor_file_browse_screen.c
int handle_line_jump_mode_input(syntax *syntax,struct editor_state *state, wint_t ch); // screen_state/editor_line_jump_screen.c
int handle_error_screen_input(struct editor_state *state, wint_t ch); // screen_state/editor_error_screen.c
int handle_ask_make_file_mode_input(struct editor_state *state, int input_result, wint_t ch); // screen_state/editor_make_file_screen.c
int handle_start_menu_input(struct editor_input_context *ctx, wint_t ch); // screen_state/editor_start_menu_screen.c
int handle_settings_screen_input(struct editor_state *state,wint_t ch,int input_result); // screen_state/editor_settings_screen.c
int handle_filetree_screen_input(struct editor_input_context *ctx,wint_t ch,int input_result); // screen_state/file_tree_screen/filetree_screen.c

// screen_state/editor_line_jump_screen.c
void reset_jump_mode(struct editor_state *state);

// screen_state/editor_state.c
int editor_handle_screen_input(struct editor_input_context *ctx, int input_result, wint_t ch);
void move_view_to_line(struct editor_state *state, long target_line, int col);
int update_screen_ratio(struct editor_input_context *ctx);
void restore_edit_screen(struct editor_state *state);

// screen_state/editor_edit_screen.c
void handle_backspace(syntax *syntax,struct editor_state *state);
void handle_newline(syntax *syntax,struct editor_state *state);
void handle_tab(WINDOW *win, struct editor_state *state);
void handle_char_input(WINDOW *win, wchar_t ch, struct editor_state *state);
void handle_input_allow(syntax *syntax,struct editor_state *state,wchar_t ch);
void send_lsp_did_change(struct editor_input_context *ctx);

// screen_state/editor_file_browse_screen.c
void fb_resize(struct editor_state *state);
void fb_set_path_input_mode(struct file_browse_state *file_browse,bool flag);
int fb_get_path_input_mode(struct file_browse_state *file_browse);
int fb_input_handle(struct editor_state *state,int input_result,wchar_t wchr);
int fb_select_mode_handle(struct editor_state *state,int input_result,wchar_t wchr);
void fb_move_line(struct editor_state *state, wint_t ch, bool allow_kj);

// screen_state/editor_make_file_screen.c
void show_make_file_prompt(WINDOW *win, struct editor_state *state, struct box *file_box,
                           int screen_center_y, struct pos screen_center_pos);
int file_save_motion(struct editor_input_context *ctx);

// screen_state/editor_start_menu_screen.c
void *start_menu_plugin(struct editor_state *state, Start_Menu *out_plugin);

// 画面別の操作ID実行関数。action_idに対応した処理を呼ぶ。
// 返り値: 実行したら0、終了要求(CMN_ACT_QUIT)なら1、未対応のIDなら-1。
int edit_key_action_dispatch(struct editor_input_context *ctx,key_action_id action,wint_t ch); // screen_state/edit_screen/edit_screen_key_action.c
int ft_key_action_dispatch(struct editor_input_context *ctx,key_action_id action,wint_t ch); // screen_state/file_tree_screen/filetree_key_action.c
int fb_key_action_dispatch(struct editor_input_context *ctx,key_action_id action,wint_t ch); // screen_state/file_browse_screen/file_browse_screen_key_action.c
int jump_key_action_dispatch(struct editor_input_context *ctx,key_action_id action,wint_t ch); // screen_state/line_jump_screen/line_jump_screen_key_action.c
int set_key_action_dispatch(struct editor_input_context *ctx,key_action_id action,wint_t ch); // screen_state/settings_screen/settings_screen_key_action.c
int cmd_key_action_dispatch(struct editor_input_context *ctx,key_action_id action,wint_t ch); // screen_state/command_mode/command_mode_key_action.c
int mkfile_key_action_dispatch(struct editor_input_context *ctx,key_action_id action,wint_t ch); // screen_state/make_file_screen/make_file_screen_key_action.c

// screen_state/file_tree_screen/filetree_key_action.c
void ft_key_action_search_backspace(struct editor_state *state);


#endif
