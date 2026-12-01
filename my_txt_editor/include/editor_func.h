#ifndef TXT_EDITOR_FUNC_H_
#define TXT_EDITOR_FUNC_H_

#include <ncurses.h>
#include <stdbool.h>
#include "editor_types.h"
#include "editor_syntax.h"

struct editor_state;
struct editor_input_context;
struct file_browse_state;

// editor_func.c
void handle_resize(WINDOW *win, struct editor_input_context *ctx);
int remove_line_join_str_data(struct editor_state *state,long remove_line_num);
int make_new_line_space(struct editor_state *state,long make_space_line_num);
int init_input_context(struct editor_input_context *ctx,struct editor_state *state);
int init_settings_data(struct editor_state *state);
// 起動時の段階別初期化。main()の可読性のためにeditor_func.cが持つ。
int init_terminal(struct editor_state *state);
// status_barは呼び出し側が所有し、stateはそれを借用する。
void init_layout(struct editor_state *state, struct editor_input_context *ctx,
                 struct box *status_bar);
int editor_set_env_lang(syntax *syntax,struct editor_state *state,language lang);
int env_language_ctl(language *lang,enum flags flags);
language get_env_language();


int str_display_width(const char *str);

int ulitoa(char *str,size_t maxlen,unsigned long num);
long long editor_pow(long x,long y);
#endif
