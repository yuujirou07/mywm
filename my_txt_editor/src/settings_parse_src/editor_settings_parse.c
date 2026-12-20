#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include "cjson/cJSON.h"
#include "editor_log.h"
#include "json_read.h"
#include "path_util.h"
#include "editor.h"
//Cjsonパース時の前結合時の名前
typedef struct{
	char *full_string;
	size_t full_strings_count;
	size_t full_strings_allocate_num;
}FullStringsData;


// 設定値の表。添字は_SETTINGS_ID。値は既定値の読み込みと設定JSONで更新される。
_SETTINGS_DATA SETTINGS_DATA[SETTINGS_ID_COUNT] = {
    [SETTINGS_ID_MAX_LINES]                          = {JSON_KEY_MAX_LINES,                          {JSON_VALUE_TYPE_UNKNOWN, {0}}},
    [SETTINGS_ID_MAX_LINE_SIZE]                      = {JSON_KEY_MAX_LINE_SIZE,                      {JSON_VALUE_TYPE_UNKNOWN, {0}}},
    [SETTINGS_ID_DEFAULT_LOAD_LINE_SIZE]             = {JSON_KEY_DEFAULT_LOAD_LINE_SIZE,             {JSON_VALUE_TYPE_UNKNOWN, {0}}},
    [SETTINGS_ID_LOAD_BUFFER_LINES]                  = {JSON_KEY_LOAD_BUFFER_LINES,                  {JSON_VALUE_TYPE_UNKNOWN, {0}}},
    [SETTINGS_ID_LINE_NUMBER_SPACE]                  = {JSON_KEY_LINE_NUMBER_SPACE,                  {JSON_VALUE_TYPE_UNKNOWN, {0}}},
    [SETTINGS_ID_STATUS_BAR_SIDE]                    = {JSON_KEY_STATUS_BAR_SIDE,                    {JSON_VALUE_TYPE_UNKNOWN, {0}}},
    [SETTINGS_ID_SHOW_STATUS_BAR]                    = {JSON_KEY_SHOW_STATUS_BAR,                    {JSON_VALUE_TYPE_UNKNOWN, {0}}},
    [SETTINGS_ID_DRAW_SPLIT_LINE]                    = {JSON_KEY_DRAW_SPLIT_LINE,                    {JSON_VALUE_TYPE_UNKNOWN, {0}}},
    [SETTINGS_ID_SHOW_START_MENU]                    = {JSON_KEY_SHOW_START_MENU,                    {JSON_VALUE_TYPE_UNKNOWN, {0}}},
    [SETTINGS_ID_USE_ICON]                           = {JSON_KEY_USE_ICON,                           {JSON_VALUE_TYPE_UNKNOWN, {0}}},
    [SETTINGS_ID_INDENT_RANGE]                       = {JSON_KEY_INDENT_RANGE,                       {JSON_VALUE_TYPE_UNKNOWN, {0}}},
    [SETTINGS_ID_JMP_SET_CUR_POS]                    = {JSON_KEY_JMP_SET_CUR_POS,                    {JSON_VALUE_TYPE_UNKNOWN, {0}}},
    [SETTINGS_ID_BUILT_IN_SYNTAX]                    = {JSON_KEY_BUILT_IN_SYNTAX,                    {JSON_VALUE_TYPE_UNKNOWN, {0}}},
    [SETTINGS_ID_EDITOR_SCROLL_SENSITIVITY]          = {JSON_KEY_EDITOR_SCROLL_SENSITIVITY,          {JSON_VALUE_TYPE_UNKNOWN, {0}}},
    [SETTINGS_ID_ASK_MAKE_FILE]                      = {JSON_KEY_NONE,                               {JSON_VALUE_TYPE_UNKNOWN, {0}}},
    [SETTINGS_ID_FILE_SELECT_SCENE_LIGHTING]         = {JSON_KEY_NONE,                               {JSON_VALUE_TYPE_UNKNOWN, {0}}},
    [SETTINGS_ID_AUTO_COMPLETE_ENABLED]              = {JSON_KEY_AUTO_COMPLETE_ENABLED,              {JSON_VALUE_TYPE_UNKNOWN, {0}}},
    [SETTINGS_ID_AUTO_COMPLETE_WINDOW_ENABLE]        = {JSON_KEY_SHOW,                               {JSON_VALUE_TYPE_UNKNOWN, {0}}},
    [SETTINGS_ID_AUTO_COMPLETE_WINDOW_WIDTH]         = {JSON_KEY_WIDTH,                              {JSON_VALUE_TYPE_UNKNOWN, {0}}},
    [SETTINGS_ID_AUTO_COMPLETE_WINDOW_HEIGHT]        = {JSON_KEY_HEIGHT,                             {JSON_VALUE_TYPE_UNKNOWN, {0}}},
    [SETTINGS_ID_AUTO_COMPLETE_POSITION_MODE]        = {JSON_KEY_POSITION_MODE,                      {JSON_VALUE_TYPE_UNKNOWN, {0}}},
    [SETTINGS_ID_USE_KEY_LOG]                        = {JSON_KEY_KEY_LOG_ENABLED,                    {JSON_VALUE_TYPE_UNKNOWN, {0}}},
    [SETTINGS_ID_KEY_LOG_BUFFER_SIZE]                = {JSON_KEY_BUFFER_SIZE,                        {JSON_VALUE_TYPE_UNKNOWN, {0}}},
    [SETTINGS_ID_LSP_USE]                            = {JSON_KEY_NONE,                               {JSON_VALUE_TYPE_UNKNOWN, {0}}},
    [SETTINGS_ID_LSP_LAUNCH_STARTUP_EDITOR]          = {JSON_KEY_LAUNCH_STARTUP_EDITOR,              {JSON_VALUE_TYPE_UNKNOWN, {0}}},
    [SETTINGS_ID_LSP_EPOLL_TIMEOUT_MS]               = {JSON_KEY_EPOLL_TIMEOUT_MS,                   {JSON_VALUE_TYPE_UNKNOWN, {0}}},
    [SETTINGS_ID_LSP_LANGUAGE]                       = {JSON_KEY_NONE,                               {JSON_VALUE_TYPE_UNKNOWN, {0}}},
    [SETTINGS_ID_SETTINGS_LANGUAGE]                  = {JSON_KEY_SETTINGS_LANGUAGE,                  {JSON_VALUE_TYPE_UNKNOWN, {0}}},
    [SETTINGS_ID_EDITOR_SETTINGS_PROGRAM_ENABLED]    = {JSON_KEY_EDITOR_SETTINGS_PROGRAM_ENABLED,    {JSON_VALUE_TYPE_UNKNOWN, {0}}},
    [SETTINGS_ID_EDITOR_SETTINGS_PROGRAM_LANGUAGE]   = {JSON_KEY_LANGUAGE,                           {JSON_VALUE_TYPE_UNKNOWN, {0}}},
};


static int parse_json_structure(cJSON *JsonData,const JSON_SCHEMA *JsonSchema,size_t JsonSchemaCount);

static int settings_data_set_value(cJSON *JsonData,JSON_SCHEMA JsonSchema);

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
void load_custom_editor_settings(void){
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

    parse_json_structure(json_data->child,SETTINGS_JSON_SCHEMA,JSON_SCHEMA_ROOT_COUNT);
    cJSON_Delete(json_data);
}

//Json設定データのパース処理
static int parse_json_structure(cJSON *JsonData,const JSON_SCHEMA *JsonSchema,size_t JsonSchemaCount){
	if(JsonData == NULL || JsonSchema == NULL){
		wrp_stderr_puts_("parse_json_structure argument NULL error");
		return -1;
	}			

	cJSON *TmpJsonData = JsonData;
	//JSON_SCHEMA配列をインクリメントしながら、
	// JsonDataのキー文字列とJSON_SCHEMAの文字列をstrcmpで比較し、
	//一致していたら、JSON_SCHEMAのKeyIDを持つSETTINGS_DATAをcJSONの値に更新する

	//Jsonのキーの更新
	while(TmpJsonData != NULL){
		//JSONスキーマ配列のインクリメント処理
		for(size_t i = 0;i < JsonSchemaCount;i++){
			
			if(TmpJsonData->string == NULL){continue;}
			if(strcmp(JsonSchema[i].KeyStr,TmpJsonData->string) == 0){

				if(cJSON_IsObject(TmpJsonData) && 
					JsonSchema[i].value_type_t == JSON_VALUE_TYPE_OBJECT){

					if(JsonSchema[i].ChildSchema == NULL ||
						JsonSchema[i].ChildNum <= 0){continue;}
					if(parse_json_structure(
						TmpJsonData->child,
						JsonSchema[i].ChildSchema,
						JsonSchema[i].ChildNum
						) != 0){
						return -1;
					}
				}
				else{
					settings_data_set_value(
						TmpJsonData,
						JsonSchema[i]
					);
				}
			}
		}
		TmpJsonData = TmpJsonData->next;
	}
	return 0;
}

static int settings_data_set_value(cJSON *JsonData,JSON_SCHEMA JsonSchema){
	for(size_t i = 0;i < SETTINGS_DATA_COUNT;i++){
		if(SETTINGS_DATA[i].SettingsID == JsonSchema.KeyID){
			_SETTINGS_VALUE *TmpValue = &SETTINGS_DATA[i].ValueData;
			if(cJSON_IsNumber(JsonData) && 
				JsonSchema.value_type_t == JSON_VALUE_TYPE_INT){

				TmpValue->ValueType = JSON_VALUE_TYPE_INT;
				TmpValue->Value.int_value = JsonData->valueint;
			}
			else if(cJSON_IsString(JsonData) && 
				JsonSchema.value_type_t == JSON_VALUE_TYPE_STR){

				TmpValue->ValueType = JSON_VALUE_TYPE_STR;
				TmpValue->Value.str_value = strdup(JsonData->valuestring);
			}
			else if(cJSON_IsBool(JsonData) && 
				JsonSchema.value_type_t == JSON_VALUE_TYPE_BOOL){

				TmpValue->ValueType = JSON_VALUE_TYPE_BOOL;
				TmpValue->Value.int_value = JsonData->valueint;
			}
			else if(cJSON_IsArray(JsonData) && 
				JsonSchema.value_type_t == JSON_VALUE_TYPE_ARRAY){

				TmpValue->ValueType = JSON_VALUE_TYPE_ARRAY;
				TmpValue->Value.str_value = NULL;
			}
			break;
		}
	}
	return 0;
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


