#!/bin/bash

set -e

echo argument is "$#"

MAIN_SRC="src/main.c src/screen_state/editor_state.c src/editor_func.c src/editor_draw.c src/editor_file.c src/editor_syntax.c src/editor_color.c src/editor_mouse.c src/json_read.c src/editor_log.c src/keyboard/kbd_input_log.c src/keyboard/key_map.c src/keyboard/key_event.c src/lsp_src/lsp_communication.c src/lsp_src/lsp_settings.c src/path_util.c src/settings_parse_src/editor_settings_parse.c src/settings_parse_src/settings_items_parse.c src/settings_parse_src/editor_icon_parse.c"
MAIN_SRC="$MAIN_SRC src/screen_state/edit_screen/editor_edit_screen.c src/screen_state/edit_screen/edit_screen_draw.c src/screen_state/file_browse_screen/editor_file_browse_screen.c src/screen_state/file_browse_screen/file_browse_screen_draw.c src/screen_state/line_jump_screen/editor_line_jump_screen.c src/screen_state/line_jump_screen/line_jump_screen_draw.c src/screen_state/error_screen/editor_error_screen.c src/screen_state/error_screen/error_screen_draw.c src/screen_state/make_file_screen/editor_make_file_screen.c src/screen_state/make_file_screen/make_file_screen_draw.c src/screen_state/start_menu_screen/editor_start_menu_screen.c src/screen_state/settings_screen/editor_settings_screen.c src/screen_state/settings_screen/settings_screen_draw.c src/screen_state/file_tree_screen/filetree_data.c src/screen_state/file_tree_screen/filetree_screen.c src/screen_state/file_tree_screen/filetree_draw.c src/screen_state/file_tree_screen/filetree_mouse.c src/screen_state/command_mode/command_mode_draw.c"
MAIN_SRC="$MAIN_SRC src/screen_state/edit_screen/edit_screen_key_action.c src/screen_state/command_mode/command_mode_key_action.c src/screen_state/error_screen/error_screen_key_action.c src/screen_state/file_browse_screen/file_browse_screen_key_action.c src/screen_state/line_jump_screen/line_jump_screen_key_action.c src/screen_state/make_file_screen/make_file_screen_key_action.c src/screen_state/settings_screen/settings_screen_key_action.c src/screen_state/start_menu_screen/start_menu_screen_key_action.c src/screen_state/file_tree_screen/filetree_key_action.c"
MAIN_SRC="$MAIN_SRC src/plugin_src/edit_input_complete.c"
MAIN_SRC="$MAIN_SRC src/public_settings_src/c_settings_src.c/c_settings_settings.c "
MAIN_SRC="$MAIN_SRC src/status_bar/status_bar_draw.c src/status_bar/status_bar_layout.c"
MAIN_SRC="$MAIN_SRC src/screen_state/command_mode/editor_command_mode.c"
MAIN_SRC="$MAIN_SRC src/editor_launch_argument.c"
FTJ_SRC="src/ftj.c"
PLUGIN_SRC="src/plugin_src/start_menu_plug.c src/plugin_src/ascii_art_comb.c src/editor_log.c src/path_util.c"
SETTINGS_SRC="editor_settings/src/settings.c editor_settings/settings_libs/src/sh.c"
FLAGS="-Wall -Wextra -Wno-unknown-pragmas -O3 -flto=auto -march=native -mtune=native -DNDEBUG -fomit-frame-pointer -fno-semantic-interposition -pipe -D_DEFAULT_SOURCE -D_XOPEN_SOURCE=600 -DEDITOR_DEV_MODE -I./include -I./include/lsp_src"
LINK_FLAGS="-flto=auto -Wl,-O3,--as-needed"

OUT="build/main"
if [[ "$#" -ge 1 ]];then
    if [[ "$1" == "out" ]];then
        OUT="build/main.out"
    fi
fi


PLUGIN_OUT="editor_settings/so_file/start_menu_plug.so"
SETTINGS_OUT="editor_settings/so_file/settings.so"

mkdir -p editor_settings/so_file

gcc $FLAGS -shared -fPIC $PLUGIN_SRC $LINK_FLAGS -lncursesw -o $PLUGIN_OUT
gcc $FLAGS -I./editor_settings/settings_libs/include -shared -fPIC $SETTINGS_SRC $LINK_FLAGS -o $SETTINGS_OUT
gcc $FLAGS $MAIN_SRC $FTJ_SRC $LINK_FLAGS -lcjson -lncursesw -ldl -lm -o $OUT
echo "Build OK: $OUT"
echo "Build OK: $PLUGIN_OUT"
echo "Build OK: $SETTINGS_OUT"
