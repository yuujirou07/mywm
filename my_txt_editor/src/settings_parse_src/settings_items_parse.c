#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include "cjson/cJSON.h"
#include "json_read.h"
#include "path_util.h"
#include "settings_screen.h"
#include "editor_types.h"

// settings_items.jsonの"value"に書ける型名。並び順はsettinge_value_typeと対応する。
static const char *value_type_str_list[] =
    {
    "bool",
    "int",
    };

// 型名の文字列をsettinge_value_typeへ変換する。未対応ならVALUE_TYPE_UNKNOWN。
static settinge_value_type cmb_value_str_to_enum(cJSON *value_type_item){
    char *value_type_str = cJSON_GetStringValue(value_type_item);
    for(size_t i = 0;i < sizeof(value_type_str_list)/sizeof(value_type_str_list[0]);i++){
        if(strcmp(value_type_str,value_type_str_list[i]) == 0)return (settinge_value_type)i;
    }
    return VALUE_TYPE_UNKNOWN;
}

// settings_items.jsonを読み込み、設定画面の項目配列へ追加する(name・explanationは複製)。
// 返り値: 成功0、失敗-1。
int load_settings_screen_items(settings_screen_data *settings_screen_data){
    char path[PATH_MAX];
    if(editor_path_from_config_home(path,sizeof(path),SETTINGS_ITEMS_PATH_) != 0)return -1;

    char *buf = read_file_all(path);
    if(buf == NULL)return -1;

    cJSON *root = cJSON_Parse(buf);
    free(buf);
    if(!cJSON_IsArray(root)){
        cJSON_Delete(root);
        return -1;
    }

    cJSON *json_item = NULL;
    cJSON_ArrayForEach(json_item,root){
        cJSON *name = cJSON_GetObjectItemCaseSensitive(json_item,"name");
        cJSON *key  = cJSON_GetObjectItemCaseSensitive(json_item,"key");
        cJSON *explanation = cJSON_GetObjectItemCaseSensitive(json_item,"explanation");
        cJSON *value_type  = cJSON_GetObjectItemCaseSensitive(json_item,"value");
        if(!cJSON_IsString(name) || !cJSON_IsString(key) ||
            !cJSON_IsString(explanation) || key->valuestring[0] == NUL_ ||
            !cJSON_IsString(value_type) ||key->valuestring[1] != NUL_){
            cJSON_Delete(root);
            return -1;
        }



        settings_items_data item = {
            .name = strdup(name->valuestring),
            .key_code = (unsigned char)key->valuestring[0],
            .explanation = strdup(explanation->valuestring),
            .value_type = cmb_value_str_to_enum(value_type),
        };

        if(item.name == NULL || item.explanation == NULL ||
            add_settings_screen_item(settings_screen_data,item) < 0){
            free((char *)item.name);
            free((char *)item.explanation);
            cJSON_Delete(root);
            return -1;
        }
    }

    cJSON_Delete(root);
    return 0;
}
