#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include<sys/stat.h>



#include "editor_log.h"
#include "editor_screen.h"
#include "json_read.h"
#include "editor_types.h"

// path_nameの全項目を*tableへ読み、可視件数を*table_num、全件数を*dir_numへ返す。
// 返り値: 成功0、失敗-1。*table_rowsは必要に応じて拡張する。
int fb_load_dir_table(struct editor_state *state,struct dir_entry **table,int *table_rows,char *path_name,int start_num,int *dir_num,int *table_num){
    if(table == NULL || table_rows == NULL || dir_num == NULL || table_num == NULL)return -1;
    *dir_num = 0;
    *table_num = 0;
    if(*table == NULL || *table_rows <= 0 || state->file_browse.area.h <= 0){
        return -1;
    }
    if(start_num < 0)start_num = 0;

    // 読み込む件数はテーブルの行数と表示できる行数の小さい方まで。
    DIR *dir = opendir(path_name);
    if(dir == NULL){
        perror("/");
        return -1;
    }
    struct dirent *ent;
    int entry_num = 0;
    // 件数を数えて一度で確保し、rewinddirで読み直す2パス方式。
    while(readdir(dir) != NULL){
        entry_num++;
    }

    if(entry_num > *table_rows){
        struct dir_entry *new_table = 
            realloc(
                *table,
                (size_t)entry_num * sizeof(*new_table)
            );

        if(new_table == NULL){
            closedir(dir);
            return -1;
        }
        *table = new_table;
        *table_rows = entry_num;
    }

    rewinddir(dir);

    memset(*table,0,(size_t)*table_rows * sizeof(**table));
    entry_num = 0;

    while ((ent = readdir(dir))) {
        snprintf(
            (*table)[entry_num].name,
            sizeof((*table)[entry_num].name),
            "%s", ent->d_name
        );
        
        (*table)[entry_num].d_type = ent->d_type;
        entry_num++;
    }

    closedir(dir);
    *dir_num = entry_num;
    *table_num = (start_num < entry_num) ? entry_num - start_num : 0;
    if(*table_num > state->file_browse.area.h)*table_num = state->file_browse.area.h;

    if(*table_num > 0 && state->file_browse.select_line.now_line >= *table_num){
        fb_select_line_update(&state->file_browse.select_line,*table_num - 1);
    }
    return 0;
}

// 選択行を開き、種類・名前をselect_stateへ返す。tableがNULLならpath_nameを直接使う。
// 成功時は旧FILEを閉じ、新しいFILEをstateが所有する。
void fb_load_file(struct editor_state *state,struct dir_entry *table,int table_num,
                    char *path_name,struct file_browse_select_state *select_state){
    select_state->select_name[0] = NUL_;
    select_state->select_state = PATH_TYPE_ERROR;
    if(path_name == NULL || path_name[0] == NUL_){
        return;
    }

    char path_name_buff[PATH_MAX];
    char *file_name;
    if(table == NULL){
        int path_len = snprintf(path_name_buff,sizeof(path_name_buff),"%s",path_name);
        if(path_len < 0 || (size_t)path_len >= sizeof(path_name_buff)){
            editor_error_screen(state,"path too long");
            select_state->select_state = PATH_TYPE_ERROR;
            return;
        }
        file_name = strrchr(path_name_buff,'/');
        file_name = (file_name != NULL) ? file_name + 1 : path_name_buff;
    }
    else{
        if(state->file_browse.select_line.now_line < 0 ||
           state->file_browse.select_line.now_line >= table_num){
            select_state->select_state = PATH_TYPE_ERROR;
            return;
        }

        int entry_index = state->file_browse.select_line.now_logical_line +
            state->file_browse.select_line.now_line;
        file_name = table[entry_index].name;

        const char *separator = strcmp(path_name, "/") == 0 ? "" : "/";
        int path_len = snprintf(path_name_buff, sizeof(path_name_buff), "%s%s%s",
                                path_name, separator, file_name);
        if(path_len < 0 || (size_t)path_len >= sizeof(path_name_buff)){
            editor_error_screen(state, "path too long");
            select_state->select_state = PATH_TYPE_ERROR;
            return;
        }
    }
    
    struct stat st;
    if(stat(path_name_buff,&st) != 0){
        editor_error_screen(state,"can not find file");
        return;
    }
    if(S_ISDIR(st.st_mode)){
        size_t file_name_size = strlen(file_name);
        if(file_name_size >= sizeof(select_state->select_name)){
            editor_error_screen(state,"file name too long");
            return;
        }
        select_state->select_state = PATH_TYPE_DIR;
        memcpy(select_state->select_name,file_name,file_name_size + 1);
        return;
    }
    if(!S_ISREG(st.st_mode)){
        editor_error_screen(state,"is not regular file");
        return;
    }

    FILE *now_file = fopen(path_name_buff,"r");
    if(now_file == NULL){
        editor_error_screen(state,"can not open file");
        return;
    }
    select_state->select_state = PATH_TYPE_FILE;
    // 開けなかったとき現在のファイルを失わないよう、開けた後で旧FILEを閉じる。
    if(state->file_data.now_open_file != NULL){
        fclose(state->file_data.now_open_file);
    }

    state->file_data.now_open_file = now_file;
    snprintf(state->file_data.now_open_path_name,
         sizeof(state->file_data.now_open_path_name), "%s",path_name_buff);
    
    
    return;
}

// 編集バッファと行情報配列を解放し、各ポインタをNULLに戻す。NULLなら何もしない。
void editor_free_text_buffer(struct editor_state *state){
    if(state == NULL){
        return;
    }
    free(state->str.wint_line_str_data);
    free(state->str.line);
    free(state->str.line_offset);
    free(state->str.line_cap);
    state->str.wint_line_str_data = NULL;
    state->str.line               = NULL;
    state->str.line_offset        = NULL;
    state->str.line_cap           = NULL;
    state->str.total_capacity     = 0;
    state->str.line_capacity      = 0;
}

// 旧バッファを解放し、line_count行分の情報とtotal_capacity個のセルをゼロ初期化で確保する。
// 返り値: 成功0、失敗1。行オフセット・容量は呼び出し側で設定する。
int editor_alloc_text_buffer(struct editor_state *state, int line_count, long total_capacity){
    if(state == NULL || line_count < 1 || total_capacity < 1){
        return 1;
    }
    // 要素数×sizeof(wint_t)がsize_tを超えないことを確認する
    if((size_t)total_capacity > SIZE_MAX / sizeof(wint_t)){
        return 1;
    }

    editor_free_text_buffer(state);

    state->str.wint_line_str_data = calloc((size_t)total_capacity, sizeof(wint_t));
    state->str.line               = calloc((size_t)line_count, sizeof(int));
    state->str.line_offset        = calloc((size_t)line_count, sizeof(long));
    state->str.line_cap           = calloc((size_t)line_count, sizeof(int));
    if(state->str.wint_line_str_data == NULL || state->str.line == NULL ||
       state->str.line_offset == NULL || state->str.line_cap == NULL){
        editor_free_text_buffer(state);
        return 1;
    }
    
    state->str.total_capacity = total_capacity;
    state->str.line_capacity  = line_count;
    return 0;
}

// line行にneedセル以上を確保し、後続行のデータとオフセットも更新する。
// 返り値: 成功0、失敗1。成功時は既存のセルポインタが無効になり得る。
int editor_ensure_line_cap(struct editor_state *state, int line, int need){
    if(state == NULL || state->str.wint_line_str_data == NULL ||
       state->str.line_offset == NULL || state->str.line_cap == NULL){
        return 1;
    }
    
    if(line < 0 || line >= state->str.line_capacity || need < 0){
        return 1;
    }
    if(need <= state->str.line_cap[line]){
        return 0;
    }
    if(need > EDITOR_LINE_COL_MAX_){
        return 1;
    }

    // 1行を伸ばすと後続行を丸ごとずらすため、倍々で伸ばして回数を減らす。
    int old_cap = state->str.line_cap[line];
    int new_cap = (old_cap > 0) ? old_cap : EDITOR_LINE_COL_SLACK_;

    while(new_cap < need){
        new_cap *= 2;
    }
    if(new_cap > EDITOR_LINE_COL_MAX_){
        new_cap = EDITOR_LINE_COL_MAX_;
    }

    long delta     = (long)new_cap - old_cap;//その行の拡張後と拡張前の要素数の差
    long new_total = state->str.total_capacity + delta;//拡張後の合計要素数

    if(new_total < 0 || (size_t)new_total > SIZE_MAX / sizeof(wint_t)){
        return 1;
    }

    wint_t *buf = 
        realloc(
            state->str.wint_line_str_data,
            (size_t)new_total * sizeof(wint_t)
        );

    if(buf == NULL){
        return 1;
    }

    // 対象行の直後から末尾までをdelta分後方へ動かし、空いた隙間を0で埋める
    long tail_start = state->str.line_offset[line] + old_cap;
    // lineが最終行ならtail_lenは0以下になる。
    long tail_len   = state->str.total_capacity - tail_start;
    if(tail_len > 0){
        // line+1行目以降をdeltaだけ後ろへずらし、line行に空きを作る。
        memmove(&buf[tail_start + delta], &buf[tail_start],
                (size_t)tail_len * sizeof(wint_t));
    }
    memset(&buf[tail_start], 0, (size_t)delta * sizeof(wint_t));
    //delta分ずらしたのでオフセットもずらす
    for(int i = line + 1; i < state->str.line_capacity; i++){
        state->str.line_offset[i] += delta;
    }

    state->str.wint_line_str_data = buf;
    state->str.line_cap[line]     = new_cap;
    state->str.total_capacity     = new_total;
    return 0;
}

// 行情報配列をneed_rows行以上へ拡張する(本文セルの容量は増やさない)。
// 返り値: 成功0、失敗1。
int editor_ensure_row_capacity(struct editor_state *state, int need_rows){
    if(state == NULL || state->str.line == NULL || state->str.line_offset == NULL ||
       state->str.line_cap == NULL || need_rows < 0){
        return 1;
    }
    if(need_rows <= state->str.line_capacity){
        return 0;
    }

    int old_cap = state->str.line_capacity;
    int new_cap = (old_cap > 0) ? old_cap : 1;
    while(new_cap < need_rows){
        if(new_cap > INT_MAX / 2){
            new_cap = need_rows;
            break;
        }
        new_cap *= 2;
    }

    int  *line        = realloc(state->str.line, (size_t)new_cap * sizeof(int));
    long *line_offset = realloc(state->str.line_offset, (size_t)new_cap * sizeof(long));
    int  *line_cap    = realloc(state->str.line_cap, (size_t)new_cap * sizeof(int));
    
    // reallocは失敗しても元を解放しないので、成功した分だけでもstateへ反映する。
    if(line != NULL)        state->str.line        = line;
    if(line_offset != NULL) state->str.line_offset = line_offset;
    if(line_cap != NULL)    state->str.line_cap    = line_cap;
    if(line == NULL || line_offset == NULL || line_cap == NULL){
        return 1;
    }

    // 新しく増えた行スロットは、総容量の末尾を指す空行として初期化しておく
    for(int i = old_cap; i < new_cap; i++){
        state->str.line[i]        = 0;
        state->str.line_cap[i]    = 0;
        state->str.line_offset[i] = state->str.total_capacity;
    }

    state->str.line_capacity = new_cap;
    return 0;
}

// buffのタブを展開した必要セル数の上限を返す(CR/LFは除く)。
// UTF-8のバイト数で数えるので、全角文字でも確保不足にならない。
static size_t count_line_cells(const char *buff, int indent_range){
    size_t cells = 0;
    for(const char *p = buff; *p != NUL_; p++){
        if(*p == '\n' || *p == '\r'){
            continue;
        }
        cells += (*p == '\t') ? (size_t)indent_range : 1;
    }
    return cells;
}

// 現在のFILE位置から行頭オフセットと必要セル数の上限を集める(最大default_load_line_size行)。
// 再走査時のFILE位置と行カウンタは呼び出し側で戻す。
void set_line_memory(struct editor_state *state){
    int max_line_size = SETTINGS_DATA[SETTINGS_ID_MAX_LINE_SIZE].ValueData.Value.int_value;
    // 危険: max_line_sizeは上限未検査のため、このVLAがスタックを使い切る可能性がある。
    char dummy_buff[max_line_size];
    int indent_range = SETTINGS_DATA[SETTINGS_ID_INDENT_RANGE].ValueData.Value.int_value;
    size_t file_data_total_str_size = 0;
    bool reached_eof = false;
    for(int i = 0; i < SETTINGS_DATA[SETTINGS_ID_DEFAULT_LOAD_LINE_SIZE].ValueData.Value.int_value; i++){
        size_t dummy_buff_size = 0;
        // 後でfseekして必要な行だけ読み直すため、行頭のファイル位置を控える。
        state->file_data.file_line_start_num[state->file_data.file_line_start_num_counter++]
            = ftell(state->file_data.now_open_file);
        if(fgets(dummy_buff, max_line_size, state->file_data.now_open_file) == NULL){
            //i行目自体が存在しないので、保存対象はi行まで
            state->file_data.description_line_end = i;
            break;
        }
        dummy_buff_size += count_line_cells(dummy_buff, indent_range);

        // 長い行はfgetsが途中で切れるため、改行まで読み継いでセル数を数える。
        while(strlen(dummy_buff) == (size_t)(max_line_size - 1) && dummy_buff[max_line_size - 2] != '\n'){
            if(fgets(dummy_buff, max_line_size, state->file_data.now_open_file) == NULL){
                //i行目の途中でEOFに達したので、i行目までが保存対象
                state->file_data.description_line_end = i + 1;
                reached_eof = true;
                break;
            }
            else{
                dummy_buff_size += count_line_cells(dummy_buff, indent_range);
            }
        }
        file_data_total_str_size += dummy_buff_size;
        //内側のbreakは外側のforを抜けないため、ここで明示的に打ち切る
        if(reached_eof){
            break;
        }
    }
    state->file_data.file_total_str_size = (long)file_data_total_str_size;
    return;
}

// load_start_lineへシークし、最大load_size行をfile_str_dataへ読み込む。
// 開始行が記録数以上ならexit(1)する。
void load_string_data(struct editor_state *state,long load_start_line,int load_size){
    if(load_start_line >= state->file_data.file_line_start_num_counter){
        exit(1);
    }
    fseek(state->file_data.now_open_file,state->file_data.file_line_start_num[load_start_line],SEEK_SET);
    char **file_line_data = state->file_data.file_str_data;
    for(int i = 0;i < load_size;i++){
        if(file_line_data[i] == NULL) break;
        char *result = fgets(file_line_data[i],state->write_area.w,state->file_data.now_open_file);
        if(result == NULL){
            break;
        }
    }
}

// ファイル全文と編集セル配列を読み直す。タブは空白、全角の後続セルは0にする。
// 読込失敗はエラー画面、バッファ確保失敗はexit(1)。
void load_all_lines(struct editor_state *state){
    long line_count = (state->file_data.file_line_start_num_counter < 1 )
        ?1:state->file_data.file_line_start_num_counter;

    char *file_all_str_data = read_file_all(state->file_data.now_open_path_name);
    if(file_all_str_data == NULL){
        editor_error_screen(state, "can not read file");
        return;
    }
    free(state->str.chr_file_all_str_data);
    state->str.chr_file_all_str_data = file_all_str_data;

    // UTF-8のバイト数は表示桁数以上なので、これに行ごとの余白を足して全体容量にする。
    long total_cells = state->file_data.file_total_str_size;
    if(total_cells < 0){
        total_cells = 0;
    }
    if(line_count > (LONG_MAX - total_cells) / EDITOR_LINE_COL_SLACK_){
        editor_error_screen(state, "file is too large");
        return;
    }
    long total_capacity = total_cells + line_count * EDITOR_LINE_COL_SLACK_;

    if(editor_alloc_text_buffer(state, (int)line_count, total_capacity) != 0){
        editor_error_screen(state, "can not allocate file buffer");
        exit(1);
    }

    int max_line_size = SETTINGS_DATA[SETTINGS_ID_MAX_LINE_SIZE].ValueData.Value.int_value;
    char buf[max_line_size];
    wchar_t wide_buf[max_line_size];

    long cur = 0;
    for(long i = 0; i < state->file_data.file_line_start_num_counter; i++){
        //この行が使える範囲は cur から total_capacity まで
        long room = state->str.total_capacity - cur;
        if(room <= 0){
            break;
        }
        state->str.line_offset[i] = cur;
        state->str.line[i]        = 0;
        state->str.line_cap[i]    = (room < EDITOR_LINE_COL_SLACK_)
            ? (int)room : EDITOR_LINE_COL_SLACK_;

        fseek(state->file_data.now_open_file, state->file_data.file_line_start_num[i], SEEK_SET);
        if(fgets(buf, max_line_size, state->file_data.now_open_file) == NULL){
            cur += state->str.line_cap[i];
            continue;
        }
        int len = strlen(buf);
        if(len > 0 && buf[len - 1] == '\n') buf[--len] = NUL_;
        if(len > 0 && buf[len - 1] == '\r') buf[--len] = NUL_;

        memset(wide_buf, 0, sizeof(wide_buf));
        size_t converted = mbstowcs(wide_buf, buf, max_line_size - 1);
        if (converted == (size_t)-1) {
            cur += state->str.line_cap[i];
            continue;
        }

        wint_t *cells = &state->str.wint_line_str_data[cur];
        //この行に書ける上限。余白分を引いた残りが実データの上限になる。
        long line_room = room - EDITOR_LINE_COL_SLACK_;
        if(line_room < 0){
            line_room = room;
        }

        int visible_width = 0;
        for(size_t j = 0; j < converted && visible_width < line_room; j++){
            if(wide_buf[j] == '\t'){
                for(int k = 0; k < SETTINGS_DATA[SETTINGS_ID_INDENT_RANGE].ValueData.Value.int_value && visible_width < line_room; k++){
                    cells[visible_width] = L' ';
                    visible_width++;
                }
                continue;
            }

            // lineは画面上の桁数として使うため、全角文字もvisible_widthの位置へ置く。
            int char_width = wcwidth(wide_buf[j]);
            if(char_width < 1){
                char_width = 1;
            }
            if(visible_width + char_width > line_room){
                break;
            }

            cells[visible_width] = wide_buf[j];
            visible_width += char_width;
        }

        state->str.line[i]     = visible_width;
        //実データ + 余白をこの行の容量とし、次の行の開始位置を決める
        state->str.line_cap[i] = visible_width + EDITOR_LINE_COL_SLACK_;
        if(state->str.line_cap[i] > room){
            state->str.line_cap[i] = (int)room;
        }
        cur += state->str.line_cap[i];
    }

    //読み込み対象外だった行にも開始位置と容量を割り当てておく
    for(long i = state->file_data.file_line_start_num_counter; i < line_count; i++){
        long room = state->str.total_capacity - cur;
        if(room <= 0){
            state->str.line_offset[i] = (cur > 0) ? cur - 1 : 0;
            state->str.line_cap[i]    = 0;
            continue;
        }
        state->str.line_offset[i] = cur;
        state->str.line_cap[i]    = (room < EDITOR_LINE_COL_SLACK_)
            ? (int)room : EDITOR_LINE_COL_SLACK_;
        cur += state->str.line_cap[i];
    }
}

// 編集セルを現在のロケールでマルチバイト化し、各行末に改行を付ける。
// 返り値: 呼び出し側がfreeする文字列、失敗ならNULL。値0のセルは出力しない。
char *editor_buffer_to_utf8(struct editor_state *state)
{
    int line_count;
    size_t capacity = 1;
    size_t pos = 0;
    char *text;

    if(state == NULL || state->str.wint_line_str_data == NULL ||
       state->str.line == NULL || state->str.line_offset == NULL ||
       state->str.line_cap == NULL){
        return NULL;
    }

    line_count = state->file_data.description_line_end;
    if(line_count < 0 || line_count > state->str.line_capacity){
        return NULL;
    }

    for(int line = 0; line < line_count; line++){
        int line_len = editor_line_len(state, line);
        if(line_len < 0 ||
           (size_t)line_len > (SIZE_MAX - capacity - 1) / MB_CUR_MAX){
            return NULL;
        }
        capacity += (size_t)line_len * MB_CUR_MAX + 1;
    }

    text = malloc(capacity);
    if(text == NULL){
        return NULL;
    }

    for(int line = 0; line < line_count; line++){
        int line_len = editor_line_len(state, line);
        wint_t *cells = editor_line_cells(state, line);
        mbstate_t conversion_state = {0};

        if(cells == NULL){
            text[pos++] = '\n';
            continue;
        }

        for(int col = 0; col < line_len; col++){
            wint_t cell = cells[col];
            if(cell == 0)continue;
            
            size_t bytes = wcrtomb(text + pos, (wchar_t)cell, &conversion_state);
            if(bytes == (size_t)-1){
                free(text);
                return NULL;
            }
            pos += bytes;
        }
        text[pos++] = '\n';
    }

    text[pos] = NUL_;
    return text;
}

// 本文を一時ファイルへ書き、成功時だけ保存先と置き換える。
// 保存先未指定なら作成確認かエラー画面、失敗ならエラー画面へ遷移する。
void save_file(struct editor_state *state){
    if(state == NULL)return;

    const char *now_open_path_name = state->file_data.now_open_path_name;
    if(now_open_path_name[0] == NUL_){
        if(SETTINGS_DATA[SETTINGS_ID_ASK_MAKE_FILE].ValueData.Value.bool_value){
            editor_set_screen_state(state, ask_make_file_mode);
            return;
        }
        else{
            editor_error_screen(state, "no file opened");
        }
        return;
    }

    char *text = editor_buffer_to_utf8(state);
    if(text == NULL){
        editor_error_screen(state, "can not convert file");
        return;
    }

    // 同じディレクトリの一時ファイルをrenameで置き換え、失敗しても元ファイルを壊さない。
    struct stat st;
    char resolved_path[PATH_MAX];
    const char *save_path = now_open_path_name;
    bool existed = (stat(now_open_path_name, &st) == 0);
    if(existed){
        if(!S_ISREG(st.st_mode) || realpath(now_open_path_name, resolved_path) == NULL){
            free(text);
            editor_error_screen(state, "can not save file");
            return;
        }
        // シンボリックリンクは実体へ解決する(そのままrenameするとリンクが置き換わる)。
        save_path = resolved_path;
    }
    else{
        // 新規作成時は、ENOENT以外の失敗や壊れたシンボリックリンクの上書きを避けて中止する。
        struct stat link_st;
        if(errno != ENOENT || lstat(now_open_path_name, &link_st) == 0 || errno != ENOENT){
            free(text);
            editor_error_screen(state, "can not save file");
            return;
        }
    }

    char tmp_path[PATH_MAX + sizeof("/.my_txt_editor_XXXXXX")];
    const char *last_slash = strrchr(save_path, '/');
    int path_len = last_slash == NULL
        ? snprintf(tmp_path, sizeof(tmp_path), "./.my_txt_editor_XXXXXX")
        : snprintf(tmp_path, sizeof(tmp_path), "%.*s/.my_txt_editor_XXXXXX",
                   (int)(last_slash - save_path), save_path);

    if(path_len < 0 || (size_t)path_len >= sizeof(tmp_path)){
        free(text);
        editor_error_screen(state, "path too long");
        return;
    }

    int fd = mkstemp(tmp_path);
    if(fd < 0){
        free(text);
        editor_error_screen(state, "can not save file");
        return;
    }
    FILE *file = fdopen(fd, "w");
    if(file == NULL){
        close(fd);
        unlink(tmp_path);
        free(text);
        editor_error_screen(state, "can not save file");
        return;
    }

    size_t text_len = strlen(text);
    bool write_ok = fwrite(text, 1, text_len, file) == text_len;
    free(text);
    // mkstempは0600で作るため、既存ファイルの権限(実行ビット等)を引き継ぐ。
    if(write_ok && existed && fchmod(fd, st.st_mode & 0777) != 0)write_ok = false;
    if(write_ok && fflush(file) != 0)write_ok = false;
    if(write_ok && fsync(fd) != 0)write_ok = false;
    if(fclose(file) != 0)write_ok = false;
    if(!write_ok){
        unlink(tmp_path);
        editor_error_screen(state, "can not write file");
        return;
    }

    FILE *replacement = fopen(tmp_path, "r");
    if(replacement == NULL || rename(tmp_path, save_path) != 0){
        if(replacement != NULL)fclose(replacement);
        unlink(tmp_path);
        editor_error_screen(state, "can not save file");
        return;
    }

    // renameで中身(inode)が入れ替わったため、開き直したFILEに差し替えて行頭位置も取り直す。
    if(state->file_data.now_open_file != NULL)fclose(state->file_data.now_open_file);
    state->file_data.now_open_file = replacement;
    state->file_data.file_line_start_num_counter = 0;
    set_line_memory(state);
}

// 読込後に行開始位置と編集バッファを作り直し、表示開始行とカーソルを先頭へ戻す。
void load_screen_size(struct editor_state *state){
    state->file_data.file_line_start_num_counter = 0;
    set_line_memory(state);
    load_all_lines(state);
    state->scr.scr_start_num = 0;
    state->cursor.file_pos = (struct pos){0,0};
}

// 設定へコンパイル時の既定値を入れる。
void load_default_editor_settings(struct editor_settings *settings_data){
    (void)settings_data;
    SETTINGS_DATA[SETTINGS_ID_MAX_LINES].ValueData =
        (_SETTINGS_VALUE){JSON_VALUE_TYPE_INT, {.int_value = MAX_LINES_}};
    SETTINGS_DATA[SETTINGS_ID_MAX_LINE_SIZE].ValueData =
        (_SETTINGS_VALUE){JSON_VALUE_TYPE_INT, {.int_value = MAX_LINE_SIZE_}};
    SETTINGS_DATA[SETTINGS_ID_DEFAULT_LOAD_LINE_SIZE].ValueData =
        (_SETTINGS_VALUE){JSON_VALUE_TYPE_INT, {.int_value = DEFAULT_LOAD_LINE_SIZE_}};
    SETTINGS_DATA[SETTINGS_ID_LOAD_BUFFER_LINES].ValueData =
        (_SETTINGS_VALUE){JSON_VALUE_TYPE_INT, {.int_value = LOAD_BUFFER_LINES_}};
    SETTINGS_DATA[SETTINGS_ID_LINE_NUMBER_SPACE].ValueData =
        (_SETTINGS_VALUE){JSON_VALUE_TYPE_INT, {.int_value = LINE_NUMBER_SPACE_}};
    SETTINGS_DATA[SETTINGS_ID_STATUS_BAR_SIDE].ValueData =
        (_SETTINGS_VALUE){JSON_VALUE_TYPE_STR, {.str_value = "top"}};
    SETTINGS_DATA[SETTINGS_ID_SHOW_STATUS_BAR].ValueData =
        (_SETTINGS_VALUE){JSON_VALUE_TYPE_BOOL, {.bool_value = SHOW_STATUS_BAR_}};
    SETTINGS_DATA[SETTINGS_ID_DRAW_SPLIT_LINE].ValueData =
        (_SETTINGS_VALUE){JSON_VALUE_TYPE_BOOL, {.bool_value = DEFAULT_DRAW_SPLIT_LINE_}};
    SETTINGS_DATA[SETTINGS_ID_SHOW_START_MENU].ValueData =
        (_SETTINGS_VALUE){JSON_VALUE_TYPE_BOOL, {.bool_value = DEFAULT_SHOW_START_MENU_}};
    SETTINGS_DATA[SETTINGS_ID_USE_ICON].ValueData =
        (_SETTINGS_VALUE){JSON_VALUE_TYPE_BOOL, {.bool_value = DEFAULT_USE_ICON_}};
    SETTINGS_DATA[SETTINGS_ID_INDENT_RANGE].ValueData =
        (_SETTINGS_VALUE){JSON_VALUE_TYPE_INT, {.int_value = INDENT_RANGE_}};
    SETTINGS_DATA[SETTINGS_ID_JMP_SET_CUR_POS].ValueData =
        (_SETTINGS_VALUE){JSON_VALUE_TYPE_INT, {.int_value = JMP_SET_CUR_POS_}};
    SETTINGS_DATA[SETTINGS_ID_BUILT_IN_SYNTAX].ValueData =
        (_SETTINGS_VALUE){JSON_VALUE_TYPE_BOOL, {.bool_value = DEFAULT_BUILT_IN_SYNTAX_}};
    SETTINGS_DATA[SETTINGS_ID_EDITOR_SCROLL_SENSITIVITY].ValueData =
        (_SETTINGS_VALUE){JSON_VALUE_TYPE_INT, {.int_value = DEFAULT_EDITOR_SCROLL_SENSITIVITY_}};
    SETTINGS_DATA[SETTINGS_ID_ASK_MAKE_FILE].ValueData =
        (_SETTINGS_VALUE){JSON_VALUE_TYPE_BOOL, {.bool_value = DEFAULT_ASK_MAKE_FILE_}};
    SETTINGS_DATA[SETTINGS_ID_FILE_SELECT_SCENE_LIGHTING].ValueData =
        (_SETTINGS_VALUE){JSON_VALUE_TYPE_BOOL, {.bool_value = DEFAULT_FILE_SELECT_SCENE_LIGHTING_}};
    SETTINGS_DATA[SETTINGS_ID_AUTO_COMPLETE_ENABLED].ValueData =
        (_SETTINGS_VALUE){JSON_VALUE_TYPE_BOOL, {.bool_value = DEFAULT_AUTO_COMPLETE_}};
    SETTINGS_DATA[SETTINGS_ID_AUTO_COMPLETE_WINDOW_ENABLE].ValueData =
        (_SETTINGS_VALUE){JSON_VALUE_TYPE_BOOL, {.bool_value = DEFAULT_AUTO_COMPLETE_WINDOW_}};
    SETTINGS_DATA[SETTINGS_ID_AUTO_COMPLETE_WINDOW_WIDTH].ValueData =
        (_SETTINGS_VALUE){JSON_VALUE_TYPE_INT, {.int_value = DEFAULT_AUTO_COMPLETE_WINDOW_WIDTH_}};
    SETTINGS_DATA[SETTINGS_ID_AUTO_COMPLETE_WINDOW_HEIGHT].ValueData =
        (_SETTINGS_VALUE){JSON_VALUE_TYPE_INT, {.int_value = DEFAULT_AUTO_COMPLETE_WINDOW_HEIGHT_}};
    SETTINGS_DATA[SETTINGS_ID_AUTO_COMPLETE_POSITION_MODE].ValueData =
        (_SETTINGS_VALUE){JSON_VALUE_TYPE_STR, {.str_value = get_edit_comp_pos_def_world(DEFAULT_AUTO_COMPLETE_POSITION_MODE_)}};
    SETTINGS_DATA[SETTINGS_ID_USE_KEY_LOG].ValueData =
        (_SETTINGS_VALUE){JSON_VALUE_TYPE_BOOL, {.bool_value = DEFAULT_USE_KEY_LOG_}};
    SETTINGS_DATA[SETTINGS_ID_KEY_LOG_BUFFER_SIZE].ValueData =
        (_SETTINGS_VALUE){JSON_VALUE_TYPE_INT, {.int_value = DEFAULT_KEY_LOG_BUFFER_SIZE_}};
    SETTINGS_DATA[SETTINGS_ID_LSP_USE].ValueData =
        (_SETTINGS_VALUE){JSON_VALUE_TYPE_BOOL, {.bool_value = DEFAULT_LSP_USE_}};
    SETTINGS_DATA[SETTINGS_ID_LSP_LAUNCH_STARTUP_EDITOR].ValueData =
        (_SETTINGS_VALUE){JSON_VALUE_TYPE_BOOL, {.bool_value = DEFAULT_LSP_PROCESS_LAUNCH_STARTUP_EDITOR_}};
    SETTINGS_DATA[SETTINGS_ID_LSP_EPOLL_TIMEOUT_MS].ValueData =
        (_SETTINGS_VALUE){JSON_VALUE_TYPE_INT, {.int_value = DEFAULT_EPOLL_TIME_OUT_MS_}};
    SETTINGS_DATA[SETTINGS_ID_LSP_LANGUAGE].ValueData =
        (_SETTINGS_VALUE){JSON_VALUE_TYPE_STR, {.str_value = DEFAULT_LSP_LANGUAGE_}};
    SETTINGS_DATA[SETTINGS_ID_SETTINGS_LANGUAGE].ValueData =
        (_SETTINGS_VALUE){JSON_VALUE_TYPE_STR, {.str_value = SETTINGS_LANGUAGE_JSON_KEY_STR[DEFAULT_SETTINGS_LANGUAGE_]}};
    SETTINGS_DATA[SETTINGS_ID_EDITOR_SETTINGS_PROGRAM_ENABLED].ValueData =
        (_SETTINGS_VALUE){JSON_VALUE_TYPE_BOOL, {.bool_value = DEFAULT_EDITOR_SETTINGS_PROGRAM_ENABLED_}};
    SETTINGS_DATA[SETTINGS_ID_EDITOR_SETTINGS_PROGRAM_LANGUAGE].ValueData =
        (_SETTINGS_VALUE){JSON_VALUE_TYPE_STR, {.str_value = SETTINGS_LANGUAGE_JSON_KEY_STR[DEFAULT_EDITOR_SETTINGS_PROGRAM_LANGUAGE_]}};
}

// 現在の選択行をprevious_lineへ退避し、選択行をlineにする。
void fb_select_line_update(struct file_select_line *file_select_line,int line){
    file_select_line->previous_line = file_select_line->now_line;
    file_select_line->now_line = line;
}


// flagsがsetならpathを借用して保持する。NULLなら何もしない。
// getは呼び出し側へパスを返さない(ローカル変数を書き換えるだけ)。
void fb_input_mode_tmp_path(char *path,enum flags flags){
    if(path == NULL)return;
    static char *tmp_path = NULL;

    if(flags == set){
        tmp_path = path;
    }
    else if(flags == get){
        path = tmp_path;
    }
}


// setでpathを内部に複製し、getで保持中のパス・名前・種類をpathへ書き戻す。
// 返り値: 次回呼出しまで有効なワイド文字列(解放不可)、失敗NULL。
const wchar_t *fb_now_open_path_name(struct dir_table *path,enum flags flags){
    if((path == NULL || path->path_name == NULL) && flags == set)return NULL;

    // ファイルブラウザで入力・移動中のパス(編集中ファイルのパスとは別)。
    static struct dir_table now_open_path;
    static wchar_t wide_path[PATH_MAX]; // now_open_path.path_nameを変換した返値用バッファ。
    if(flags == set){
        const size_t path_size = strlen(path->path_name);
        // 末尾の'/'を読み飛ばし、name_endを最後の名前の直後へ戻す(例: "/home/user///"→'r'の次)。
        // '/'だけの入力で消えすぎないよう、先頭1文字は残す。
        char *name_end = path->path_name + path_size;
        
        while(name_end > path->path_name + 1 && name_end[-1] == '/'){
            name_end--;
        }
        // name_endから手前へ、'/'かパス先頭に当たるまで戻す。ここが最後の名前の開始位置。
        char *name_start = name_end;
        while(name_start > path->path_name && name_start[-1] != '/'){
            name_start--;
        }
        // 長さ0は"//"のように'/'しか無いパス。ルート"/"だけは名前を"/"1文字として扱う。
        size_t name_size = (size_t)(name_end - name_start);
        if(name_size == 0 && path->path_name[0] == '/'){
            name_start = path->path_name;
            name_size = 1;
        }

        char *saved_path = malloc(path_size + 1);
        if(saved_path == NULL || name_size >= sizeof(now_open_path.d_name)){
            free(saved_path);
            return NULL;
        }

        memcpy(saved_path,path->path_name,path_size + 1);

        free(now_open_path.path_name);
        now_open_path.path_name = saved_path;
        memcpy(now_open_path.d_name,name_start,name_size);
        now_open_path.d_name[name_size] = NUL_;
        now_open_path.d_type = DT_UNKNOWN;

        struct stat st;
        if(stat(now_open_path.path_name,&st) == 0){
            if(S_ISDIR(st.st_mode)){
                now_open_path.d_type = DT_DIR;
            }
            else if(S_ISREG(st.st_mode)){
                now_open_path.d_type = DT_REG;
            }
        }
    }
    else if(flags == get && path != NULL){
        path->path_name = now_open_path.path_name;
        memcpy(path->d_name,now_open_path.d_name,sizeof(path->d_name));
        path->d_type = now_open_path.d_type;
    }

    const char *path_name = (now_open_path.path_name != NULL)
        ? now_open_path.path_name : "";
    size_t converted = mbstowcs(wide_path,path_name,PATH_MAX - 1);
    if(converted == (size_t)-1){
        wide_path[0] = WNUL_;
        return NULL;
    }
    wide_path[converted] = WNUL_;
    return wide_path;
}


// 現在パスの末尾名を含むディレクトリエントリを最大size件集める。
// 返り値: 格納した件数、失敗-1。
int fb_check_dir_mem(struct dir_table *dir_table,int size){
    if(dir_table == NULL || size <= 0)return -1;
    memset(dir_table,0,(size_t)size * sizeof(*dir_table));

    const wchar_t *path = fb_now_open_path_name(NULL,get);

    
    if(path == NULL){
        error_log_("can not get now open path name");
        return -1;
    }
    char char_path[PATH_MAX];
    size_t converted = wcstombs(char_path,path,sizeof(char_path) - 1);
    if(converted == (size_t)-1)return -1;
    char_path[converted] = NUL_;

    char dir_name[PATH_MAX] = ".";
    char *last_slash = strrchr(char_path,'/');
    
    const char *now_dir_mem_name = NULL;
    if(last_slash != NULL){
        now_dir_mem_name = last_slash + 1;
        //パスが(ルートディレクトリだったら)('/')
        if(last_slash == char_path){
            dir_name[0] = '/';
            dir_name[1] = NUL_;
        }
        else{
            size_t dir_name_size = (size_t)(last_slash - char_path);
            //最後の'/'までコピーする
            memcpy(dir_name,char_path,dir_name_size);
            dir_name[dir_name_size] = NUL_;
        }
    }
    else{
        return -1;
    }

    DIR *dir = opendir(dir_name);
    if(dir == NULL)return -1;

    struct dirent dirent_dir[size];
    size_t dir_mem_pos[size]; // 各候補で入力文字が見つかった位置(先頭からの文字数)。

    int dir_mem_counter = 0;
    struct dirent *tmp_dir = NULL;
    //最後の'/'以降の入力文字列がディレクトリ内のテーブルにあるものを抽出する
    while((tmp_dir = readdir(dir)) != NULL){
        size_t dirent_name_size = strlen(tmp_dir->d_name);

        if(dir_mem_counter >= size){
            break;
        }
    
        char *hit_ptr = strstr(tmp_dir->d_name,now_dir_mem_name);
        if(hit_ptr != NULL){
            if(dirent_name_size >= sizeof(dir_table[dir_mem_counter].d_name))continue;
            memcpy(dirent_dir[dir_mem_counter].d_name,tmp_dir->d_name,sizeof(tmp_dir->d_name));
            dirent_dir[dir_mem_counter].d_type = tmp_dir->d_type;
            // readdirのバッファ内の位置なので、コピー前の名前からの差を整数で保存する。
            dir_mem_pos[dir_mem_counter] = (size_t)(hit_ptr - tmp_dir->d_name);
            dir_mem_counter++;
        }

    }  
    // 入力文字が見つかった位置が前の候補ほど上に並べる(同位置なら元の順)。
    struct dirent sorted_dirent[size];
    for(int i = 0;i < dir_mem_counter;i++){
        size_t dir_mem_len_i = dir_mem_pos[i];
        int sorted_idx = 0;
        for(int j = 0;j < dir_mem_counter;j++){
            if(i == j)continue;
            size_t dir_mem_len_j = dir_mem_pos[j];
            if(dir_mem_len_j < dir_mem_len_i ||
                (dir_mem_len_j == dir_mem_len_i && j < i)){
                sorted_idx++;
            }
        }
        sorted_dirent[sorted_idx] = dirent_dir[i];
    }

    for(int i = 0; i < dir_mem_counter;i++){
        memcpy(
            dir_table[i].d_name,
            sorted_dirent[i].d_name,
            sizeof(sorted_dirent[i].d_name)
        );
        dir_table[i].d_type = sorted_dirent[i].d_type;
        dir_table[i].path_name = NULL;
    }

    closedir(dir);
    return dir_mem_counter;
}

// 入力欄の完成済みパスを開き、種類に応じて画面状態を変える。
// 返り値: 成功0、失敗-1、完成パスが無ければtrue。
int fb_input_path_open(struct editor_state *state,syntax *syntax){
    if(state == NULL || syntax == NULL)return -1;
    struct dir_table dir_info = {0};
    fb_now_open_path_name(&dir_info,get);

    if(dir_info.path_name == NULL)return true;

    struct file_browse_select_state select_state;
    fb_load_file(state,NULL,0,dir_info.path_name,&select_state);
    if(select_state.select_state == PATH_TYPE_UNKOWN || select_state.select_state == PATH_TYPE_ERROR)return -1;
    if(select_state.select_state == PATH_TYPE_DIR){
        char *last_slash_ptr = strrchr(dir_info.path_name,'/');
        if(last_slash_ptr == NULL){

        }
        else{
            *(last_slash_ptr + 1) = NUL_;
            fb_load_dir_table(
                state,
                &state->file_browse.dir_name_table,
                &state->file_browse.dir_name_table_rows,
                dir_info.path_name,
                0,
                &state->file_browse.dir_num,
                &state->file_browse.dir_name_table_num
            );
            memcpy(
                state->file_browse.path_name,
                dir_info.path_name,
                sizeof(char) * ((last_slash_ptr+2) - &dir_info.path_name[0]));
        }
    }
    else if(select_state.select_state == PATH_TYPE_FILE){
        load_screen_size(state);
        editor_set_cursor(state,0,0);
        restore_edit_screen(state);
        fb_set_path_input_mode(&state->file_browse,false);
        if(SETTINGS_DATA[SETTINGS_ID_BUILT_IN_SYNTAX].ValueData.Value.bool_value){
            set_syntax_data(syntax,state);
        }
    }
    return 0;
}



// 編集バッファを画面幅分の容量で確保し、各行のオフセットと容量を設定する。
// 返り値: 成功0、失敗1。init_terminal()の後に呼ぶ。
int init_text_buffer(struct editor_state *state){
    int line_cap = SETTINGS_DATA[SETTINGS_ID_DEFAULT_LOAD_LINE_SIZE].ValueData.Value.int_value;
    // ファイルを開くまでは各行に画面幅分を割り当て、不足分はeditor_ensure_line_cap()で伸ばす。
    int default_line_cols = (state->scr.scr_size.x > 0)
        ? state->scr.scr_size.x : EDITOR_LINE_COL_SLACK_;
    if(line_cap < 1 || default_line_cols > LONG_MAX / line_cap){
        printf("line buffer size is too large");
        return 1;
    }
    if(editor_alloc_text_buffer(state, line_cap, (long)line_cap * default_line_cols) != 0){
        printf("state.str.wint_line_str_data calloc error");
        return 1;
    }

    for(int i = 0; i < line_cap; i++){
        state->str.line_offset[i] = (long)i * default_line_cols;
        state->str.line_cap[i]    = default_line_cols;
    }

    state->str.input_data_list.input_data_allocate_num = 64;
    return 0;
}

// カレントディレクトリを起点に一覧・本文バッファ・設定項目を確保する。
// 返り値: 成功0、失敗1。init_layout()の後に呼ぶ。
int fb_init(struct editor_state *state){
    // ファイルブラウザ初期ディレクトリの絶対パスを取得する。
    if(getcwd(state->file_browse.path_name, sizeof(state->file_browse.path_name)) == NULL){
        perror("getcwd");
        return 1;
    }
    struct dir_table now_path = {.path_name = state->file_browse.path_name};
    if(fb_now_open_path_name(&now_path,set) == NULL){
        return 1;
    }

    state->file_data.file_line_start_num =
        calloc(SETTINGS_DATA[SETTINGS_ID_DEFAULT_LOAD_LINE_SIZE].ValueData.Value.int_value, sizeof(long));
    if(state->file_data.file_line_start_num == NULL){
        return 1;
    }

    state->settings_screen_data.box = (struct box){(struct pos){0,0},0,0};
    if(load_settings_screen_items(&state->settings_screen_data) < 0){
        error_log_write("settings item load error\n");
        return 1;
    }

    editor_set_screen_state(state,
        SETTINGS_DATA[SETTINGS_ID_SHOW_START_MENU].ValueData.Value.bool_value ? start_menu_screen_mode : edit_screen_mode);

    // 一覧テーブルは表示できる件数分だけ確保し、幅の変化では作り直さない。
    state->file_browse.dir_name_table_rows =
        (state->file_browse.area.h > 0)? state->file_browse.area.h : 1;
    state->file_browse.dir_name_table =
        calloc((size_t)state->file_browse.dir_name_table_rows,
               sizeof(*state->file_browse.dir_name_table));

    int allocate_total_str_size    = SETTINGS_DATA[SETTINGS_ID_LOAD_BUFFER_LINES].ValueData.Value.int_value;
    state->file_data.file_str_data = calloc(allocate_total_str_size,sizeof(char*));
    if(state->file_browse.dir_name_table == NULL ||
       state->file_data.file_str_data == NULL){
        free(state->file_browse.dir_name_table);
        state->file_browse.dir_name_table = NULL;
        return 1;
    }

    fb_load_dir_table(state,
        &state->file_browse.dir_name_table,
        &state->file_browse.dir_name_table_rows,
        state->file_browse.path_name,
        0,
        &state->file_browse.dir_num,
        &state->file_browse.dir_name_table_num);

    return 0;
}


int editor_line_limit(struct editor_state *state){
    int limit = state->str.line_capacity;
    if(state->file_data.now_open_file != NULL &&
       state->file_data.file_line_start_num_counter < limit){
        limit = (int)state->file_data.file_line_start_num_counter;
    }

    return (limit > 0) ? limit : 0;
}

int editor_line_cap(struct editor_state *state, int line){
    if(state->str.line_cap == NULL || line < 0 || line >= state->str.line_capacity){
        return 0;
    }
    return (state->str.line_cap[line] > 0) ? state->str.line_cap[line] : 0;
}

wint_t *editor_line_cells(struct editor_state *state, int line){
    if(state->str.wint_line_str_data == NULL || state->str.line_offset == NULL ||
       line < 0 || line >= state->str.line_capacity){
        return NULL;
    }
    long offset = state->str.line_offset[line];
    if(offset < 0 || offset >= state->str.total_capacity){
        return NULL;
    }
    return &state->str.wint_line_str_data[offset];
}

int editor_col_limit(struct editor_state *state, int line){
    int limit = editor_view_cols(state);
    int cap   = editor_line_cap(state, line);
    if(cap < limit){
        limit = cap;
    }

    return (limit > 0) ? limit : 0;
}

int editor_line_len(struct editor_state *state, int line){
    if(line < 0 || line >= editor_line_limit(state)){
        return 0;
    }
    return editor_clamp_int(state->str.line[line], 0, editor_line_cap(state, line));
}

int editor_clamp_col(struct editor_state *state, int line, int col){
    int len = editor_line_len(state, line);
    int view = editor_view_cols(state);
    if(len > view){
        len = view;
    }
    return editor_clamp_int(col, 0, len);
}

int editor_cursor_col_boundary(struct editor_state *state, int line, int col){
    col = editor_clamp_col(state, line, col);
    int len = editor_line_len(state, line);
    wint_t *cells = editor_line_cells(state, line);
    if(cells == NULL){
        return col;
    }
    while(col > 0 && col < len && cells[col] == 0){
        col--;
    }
    return col;
}

int editor_previous_char_col(struct editor_state *state, int line, int col){
    if(col <= 0){
        return 0;
    }
    wint_t *cells = editor_line_cells(state, line);
    if(cells == NULL){
        return col - 1;
    }
    int start = col - 1;
    while(start > 0 && cells[start] == 0){
        start--;
    }
    return start;
}

int editor_next_char_col(struct editor_state *state, int line, int col){
    int len = editor_line_len(state, line);
    if(col >= len){
        return len;
    }
    wint_t *cells = editor_line_cells(state, line);
    int width = (cells != NULL && cells[col] != 0)
        ?wcwidth((wchar_t)(cells[col])): 1;
    if(width < 1){
        width = 1;
    }
    return (col + width < len) ? col + width : len;
}

// ファイルブラウザの表示開始位置をsetで保存、getで取得する。
// 返り値: getなら保存値、setなら-1。
int fb_show_mem_start_num(int start_num,enum flags flags){
    static int static_start_num = 0;
    if(flags == get)return static_start_num;
    else if(flags == set)static_start_num = start_num;
    return -1;
}
