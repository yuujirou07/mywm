#ifndef TXT_EDITOR_DRAW_H_
#define TXT_EDITOR_DRAW_H_

#include <ncurses.h>
#include <stdint.h>
#include "editor_types.h"
#include "editor_syntax.h"

struct editor_state;
struct editor_input_context;
struct dir_entry;
struct clear_box_data;

// 罫線を全体描画するか、スクロールで欠けた部分だけ補修するかを指定する。
enum line_mode {
    all_draw_mode, // 始点から終点まで罫線を描き直す。
    fix_scr_line_damage, // スクロールで破損した罫線だけを補修する。
};

// update_screen()で再描画する領域を指定するビットフラグ。
enum render_flags:uint32_t{
    RENDER_NONE            = 0,     // 再描画要求なし。
    RENDER_LINE_STATUS     = 1 << 0,// 現在行表示を更新する。
    RENDER_STATUS_BAR_LINE = 1 << 1,// ステータスバーの区切り線を更新する。
    RENDER_LINE  = 1 << 2,          // 編集領域左の縦線を更新する。
    RENDER_STATUS_BAR = 1 << 3,     // ステータスバーの内容を更新する。
    RENDER_SELECT_DIR_SCENE_COLOR = 1 << 4, // ファイル選択行の反転表示を更新する。
    RENDER_EDIT_SCREEN_BASE = 1<<5, // 編集画面の枠や基本線を更新する。
    RENDER_FILE_DATA   = 1<<6,      // 編集バッファの表示内容を更新する。
    RENDER_FILE_BROWSE = 1 << 7,    // ファイルブラウザ全体を更新する。
    RENDER_BOX         = 1 << 8,    // draw_box_queueに積まれた枠を描画する。
    RENDER_CLEAR_BOX   = 1 << 9,    // clear_box_dataに積まれた範囲を消す。
    RENDER_ALL         = 1 << 10,   // 画面全体更新用の予約フラグ。
    RENDER_LINE_JUMP   = 1 << 11,   // 行ジャンプ入力欄を更新する。
    RENDER_MAKE_FILE   = 1 << 12,   // 新規ファイル作成ダイアログを更新する。
    RENDER_SETTINGS    = 1 << 13,   //設定ファイルを描画する
    RENDER_EDIT_COMPLETE_WINDOW = 1 << 14,//入力補完ウィンドウの描画
    RENDER_COMMAND_MODE = 1 << 15,  //コマンドモード
    RENDER_FILETREE     = 1 << 16,  // ファイルツリー(表示中のみ)を再描画する。
    RENDER_NUM          = 1 << 17
};

static inline uint32_t RENDER_FLAGS_INDEX_COUNT(enum render_flags flags){   
    if(RENDER_NONE == flags){
        return 0;
    }
    enum render_flags TmpFlags = 1;
    int i = 0;
    while(TmpFlags <= RENDER_NUM){
        if(TmpFlags == flags){
            return i;
        }
        TmpFlags <<= 1;
        i++;
    }

    return (uint32_t)-1;
}

#define RENDER_FLAGS_INDEX(FLAGS) RENDER_FLAGS_INDEX_COUNT(FLAGS)
#define RENDER_FLAGS_NUM RENDER_FLAGS_INDEX(RENDER_NUM)



// editor_draw.c
void draw_editor_buffer_line(struct editor_state *state, int line, int write_y);
void draw_line_numbers(struct editor_state *state);
void draw_line(struct pos start_pos,struct pos end_pos,enum line_mode mode);
void draw_box(struct box box);
void request_draw_box(struct editor_state *state,struct box box);
void editor_screen_move_line(syntax *syntax,struct editor_state *state,int num);
// ステータスバーの描画はstatus_bar/status_bar.hへ移した。
void clear_box(struct clear_box_data *clear_box);
void update_screen(struct editor_input_context *ctx);
void request_clear_box(struct editor_state *state, struct box box);
int set_clear_box(struct clear_box_data *clear_box_data,struct box box);
int clear_box_area(struct box b);
struct box complete_box_screen(struct editor_state *state);
int draw_editor_complete_word_box(syntax *syntax,struct editor_state *state);
int draw_edit_complete_world(struct editor_state *state);
int redraw_write_area_line_str(struct editor_state *state,uint16_t line,uint16_t size);
int set_editor_background_color(short color);

// screen_state/edit_screen/edit_screen_draw.c
void draw_edit_screen_base(struct editor_state *state,WINDOW *win,struct pos start_pos,struct pos end_pos);
void draw_file_data(struct editor_state *state);

// screen_state/file_browse_screen/file_browse_screen_draw.c
void fb_draw_now_path_name(struct box file_browse_box,char *path_name);
void fb_draw_box_inside_dir(struct editor_state *state,struct dir_entry *table);
void fb_draw_select_scene_color(struct editor_state *state,int dir_num,int num);
void fb_show(struct editor_state *state);
void fb_set_select_line(struct editor_state *state,int dir_num,int line);
void fb_draw(struct editor_input_context *ctx);

// screen_state/error_screen/error_screen_draw.c
void editor_error_screen(struct editor_state *state,char *error_comment);

// screen_state/line_jump_screen/line_jump_screen_draw.c
void draw_line_jump(struct editor_state *state);

// screen_state/make_file_screen/make_file_screen_draw.c
void draw_make_file_dialog(struct editor_input_context *ctx);

#endif
