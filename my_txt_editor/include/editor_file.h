#ifndef TXT_EDITOR_FILE_H_
#define TXT_EDITOR_FILE_H_

#include <stdbool.h>
#include <wchar.h>
#include "editor_types.h"
#include "editor_syntax.h"

struct editor_state;
struct editor_input_context;
struct editor_settings;
struct dir_entry;
struct dir_table;
struct file_browse_select_state;
struct file_select_line;

// editor_file.c
// 起動時の段階別初期化。init_terminal()→init_layout()→本関数群の順で呼ぶ。
int init_text_buffer(struct editor_state *state);
int fb_init(struct editor_state *state);
int fb_load_dir_table(struct editor_state *state,struct dir_entry **table,int *table_rows,char *path_name,int start_num,int *dir_num,int *table_num);
void fb_load_file(struct editor_state *state,struct dir_entry *table,int table_num,char *path_name,struct file_browse_select_state *select_state);
bool editor_alloc_text_buffer(struct editor_state *state, int line_count, long total_capacity);
void editor_free_text_buffer(struct editor_state *state);
bool editor_ensure_line_cap(struct editor_state *state, int line, int need);
bool editor_ensure_row_capacity(struct editor_state *state, int need_rows);
void set_line_memory(struct editor_state *state);
void load_string_data(struct editor_state *state,long load_start_line,int load_size);
void load_all_lines(struct editor_state *state);
char *editor_buffer_to_utf8(struct editor_state *state);
void save_file(struct editor_state *state);
void load_screen_size(struct editor_state *state);
void load_default_editor_settings(struct editor_settings *settings_data);
// load_custom_editor_settings()の実体は settings_parse_src/editor_settings_parse.c。
void load_custom_editor_settings(struct editor_settings *settings_data);
void fb_select_line_update(struct file_select_line *file_select_line,int line);
void fb_input_mode_tmp_path(char *path,enum flags flags);
const wchar_t *fb_now_open_path_name(struct dir_table *path,enum flags flags);
int fb_check_dir_mem(struct dir_table *dir_table,int size);
int fb_input_path_open(struct editor_state *state,syntax *syntax);
int fb_show_mem_start_num(int start_num,enum flags flags);

void fb_enter_input_mode(struct editor_state *state);
#endif
