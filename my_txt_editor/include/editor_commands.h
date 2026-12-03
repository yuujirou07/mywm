


#ifndef EDITOR_COMMANDS_H_
#define EDITOR_COMMANDS_H_


#include <stdbool.h>
#include <stddef.h>
#include <wchar.h>

/* editor.hと循環参照になるため、includeせず前方宣言だけ置く。 */
struct editor_state;
struct editor_input_context;




// コマンドモードで入力中の文字列(256要素の固定長)と文字数。
typedef struct{
    wchar_t command_str[256];
    size_t command_str_len;
}command_str_data;

// 登録済みのコマンド名1つ(256要素の固定長)。
typedef struct{
    wchar_t command[256];
}command_data;

// コマンド候補の可変長配列。command_numが使用数、command_allocate_numが確保数。
typedef struct{
    command_data *command_list;
    size_t command_num;
    size_t command_allocate_num;
}command_list_data;


// コマンドモード全体の状態(入力中の文字列と登録済みコマンド一覧)。
typedef struct{
    command_str_data command_str_data;
    command_list_data command_list_data;
}editor_command_mode_data;

int init_command_mode(struct editor_state *editor_state);

bool handle_command_mode(struct editor_state *state,wchar_t chr,int input_result);

int cursor_set_command_mode_position(struct editor_state *state);


int draw_command_str(struct editor_state *state);

int clear_command_str(struct editor_state *state);


int backspace_command_str(struct editor_state *state);

int destory_command_mode(struct editor_state *state);

#endif
