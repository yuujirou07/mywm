#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include "cjson/cJSON.h"
#include "editor_log.h"
#include "json_read.h"
#include "path_util.h"
#include "editor.h"

// itemがmin以上max以下の整数のJSON数値なら0、それ以外は1を返す。
static int json_int_in_range(const cJSON *item, int min, int max){
    return (
        cJSON_IsNumber(item) && 
        item->valuedouble >= min &&
        item->valuedouble <= max && 
        item->valuedouble == item->valueint
    ) ? 0 : 1;
}

// settings_dataを設定JSONの有効な値で上書きする。読込失敗なら元の設定を保つ。
void load_custom_editor_settings(struct editor_settings *settings_data){
    char path[PATH_MAX];
    if(editor_path_from_config_home(path, sizeof(path), EDITOR_SETTINGS_PATH_) != 0){
        return;
    }

    char *buf = read_file_all(path);
    if(buf == NULL){
        return;
    }

    cJSON *json_data = cJSON_Parse(buf);
    free(buf);
    if(json_data == NULL){
        return;
    }

    

    





    cJSON_Delete(json_data);
}

// strに一致する言語の列挙値を返す。一致しなければunknown。
settings_lang comb_str_to_lang(char *str){
    if(str == NULL){
        error_log_("argument error");
        return settings_lang_UNKNOWN;
    }

    for(uint16_t i = 0;i < settings_lang_UNKNOWN;i++){
        if(strcmp(str,SETTINGS_LANGUAGE_JSON_KEY_STR[i]) == 0){
            return i;
        }
    }
    return settings_lang_UNKNOWN;
}

// comb_str_to_lang()のeditor_settings_program用。
editor_settings_program_lang comb_str_to_program_lang(char *str){
    if(str == NULL){
        error_log_("argument error");
        return editor_settings_program_lang_UNKNOWN;
    }

    for(uint16_t i = 0;i < editor_settings_program_lang_UNKNOWN;i++){
        if(strcmp(str,SETTINGS_LANGUAGE_JSON_KEY_STR[i]) == 0){
            return i;
        }
    }
    return editor_settings_program_lang_UNKNOWN;
}


