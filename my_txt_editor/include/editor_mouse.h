#ifndef TXT_EDITOR_MOUSE_H_
#define TXT_EDITOR_MOUSE_H_

#include <ncurses.h>
#include <stdbool.h>
#include <time.h>
#include "editor_types.h"
#include "default_settings.h"


#define MOUSE_DOUBLE_CLICK_INTERVAL_ 290.0
#define MOUSE_SET_CURSOR_STYLE_FLAG "Ss"


struct editor_input_context;
struct editor_state;

void handle_mouse(struct editor_input_context *ctx,int dir_num);
void editor_screen_mouse_event(struct editor_input_context *ctx);
void fb_mouse_event(WINDOW *win, MEVENT *event, struct editor_state *state,int dir_num);
int ft_mouse_event(struct editor_input_context *ctx);
bool box_contains_point(struct box b,struct pos p);
struct pos editor_mouse_to_buffer_pos(struct editor_state *state,
                        struct pos mouse_pos);
struct pos editor_pos_to_buffer_pos(
                struct editor_state *state,
                struct pos editor_pos);
bool screen_pos_to_box_pos(struct box b1,struct pos p1,struct pos *rt1);
int SetCursorModeScreen(struct editor_state *state,screen_state screen_state);
int SetCursorMode(struct editor_state *state,CURSOR_MODE CurMode);
int SetCursorColor(struct editor_state *state,CURSOR_COLOR color);
int cur_pos_push(struct pos pos,struct editor_state *state);
int set_cur_pos(struct editor_state *state);
void my_cur_set(struct editor_state *state,bool set);
double comb_time_interval_ms(struct timespec t1,struct timespec t2);

#endif
