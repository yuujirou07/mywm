#ifndef TXT_EDITOR_SCREEN_H_
#define TXT_EDITOR_SCREEN_H_

#include "editor_types.h"
#include "editor.h"
#include "editor_syntax.h"


// 画面別の入力ハンドラ。実体は行末のコメント先。
bool handle_edit_screen_input(struct editor_input_context *ctx, int input_result, wint_t ch); // screen_state/editor_edit_screen.c
bool fb_handle_screen_input(struct editor_input_context *ctx, int input_result, wint_t ch); // screen_state/editor_file_browse_screen.c
bool handle_line_jump_mode_input(syntax *syntax,struct editor_state *state, wint_t ch); // screen_state/editor_line_jump_screen.c
bool handle_error_screen_input(struct editor_state *state, wint_t ch); // screen_state/editor_error_screen.c
bool handle_ask_make_file_mode_input(struct editor_state *state, int input_result, wint_t ch); // screen_state/editor_make_file_screen.c
bool handle_start_menu_input(struct editor_input_context *ctx, wint_t ch); // screen_state/editor_start_menu_screen.c
bool handle_settings_screen_input(struct editor_state *state,wint_t ch,int input_result); // screen_state/editor_settings_screen.c
bool handle_filetree_screen_input(struct editor_input_context *ctx,wint_t ch,int input_result); // screen_state/file_tree_screen/filetree_screen.c

// screen_state/editor_line_jump_screen.c
void reset_jump_mode(struct editor_state *state);

// screen_state/editor_state.c
bool editor_handle_screen_input(struct editor_input_context *ctx, int input_result, wint_t ch);
void move_view_to_line(struct editor_state *state, long target_line, int col);
int update_screen_ratio(struct editor_input_context *ctx);
void restore_edit_screen(struct editor_state *state);

// screen_state/editor_edit_screen.c
void handle_backspace(syntax *syntax,struct editor_state *state);
void handle_newline(syntax *syntax,struct editor_state *state);
void handle_tab(WINDOW *win, struct editor_state *state);
void handle_char_input(WINDOW *win, wchar_t ch, struct editor_state *state);
void handle_input_allow(syntax *syntax,struct editor_state *state,wchar_t ch);
int set_status_bar_size(struct editor_state *state,struct box box);
void send_lsp_did_change(struct editor_input_context *ctx);

// screen_state/editor_file_browse_screen.c
void fb_resize(struct editor_state *state);
void fb_set_path_input_mode(struct file_browse_state *file_browse,bool flag);
bool fb_get_path_input_mode(struct file_browse_state *file_browse);
int fb_input_handle(struct editor_state *state,int input_result,wchar_t wchr);
int fb_select_mode_handle(struct editor_state *state,int input_result,wchar_t wchr);
void fb_move_line(struct editor_state *state, wint_t ch, bool allow_kj);

// screen_state/editor_make_file_screen.c
void show_make_file_prompt(WINDOW *win, struct editor_state *state, struct box *file_box,
                           int screen_center_y, struct pos screen_center_pos);
int file_save_motion(struct editor_input_context *ctx);

// screen_state/editor_start_menu_screen.c
void *start_menu_plugin(struct editor_state *state, Start_Menu *out_plugin);


#endif
