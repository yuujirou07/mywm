#include<string.h>
#include<stdlib.h>

#include"editor_syntax.h"
#include"editor_color.h"
#include "editor_mouse.h"

// Dark Modernの256色近似。
static const struct {
    short color_256; // 256色以上の端末で使う前景色番号。
    short color_8; // 256色未満の端末で使う基本色番号。
} syntax_colors[] = {
    [reserved_word] = {176,COLOR_MAGENTA},
    [literal]       = {173,COLOR_YELLOW},
    [comment]       = {65,COLOR_GREEN},
    [Method]        = {187,COLOR_YELLOW},
    [type]          = {68,COLOR_BLUE},
    [operator]      = {188,COLOR_WHITE},
    [variable]      = {153,COLOR_CYAN},
    [declaration_keyword] = {68,COLOR_BLUE},
    [character_literal] = {173,COLOR_YELLOW},
    [header_name] = {173,COLOR_YELLOW},
    [member_method] = {187,COLOR_YELLOW},
};

// 登録されたsyntax_dataへの借用ポインタを保持する。要素自体は所有・解放しない。
syntax_data **syntax_data_collection = NULL;
static int garbage_collection_allocate_num = 256;
static int collection_count = 0;
static void color_text_cells(struct editor_state *state,int y,int x,int width,short color);


// 構文色のペアをPAIR_SYNTAX_BASE以降へ登録する(start_color後に呼ぶ)。
// 256色未満なら基本色を使い、色非対応なら何もしない。
void init_syntax_colors(void){
    if(!has_colors())return;
    for(size_t i = 0;i < sizeof(syntax_colors) / sizeof(syntax_colors[0]);i++){
        short pair = (short)(PAIR_SYNTAX_BASE_ + i);
        if(pair >= COLOR_PAIRS)break; // 端末のペア上限を超える分は登録しない(syntax_color_pairが本文色へ退避)。
        short fg = (COLORS >= 256) ? syntax_colors[i].color_256 : syntax_colors[i].color_8;
        init_pair(pair,fg,COLOR_BLACK);
    }
}

// word_typeの構文色ペア番号を返す。色非対応は0、分類不正・ペア不足は本文色。
short syntax_color_pair(syntax_type word_type){
    if(!has_colors())return 0;
    if((unsigned int)word_type >= sizeof(syntax_colors) / sizeof(syntax_colors[0])){
        return PAIR_TEXT_;
    }
    short pair = (short)(PAIR_SYNTAX_BASE_ + word_type);
    if(pair < COLOR_PAIRS)return pair;
    return PAIR_TEXT_;
}

static const wchar_t *const reserved_words[] = {
    L"if",
    L"while",
    L"for",
    L"return",
    L"continue",
    L"else",
    L"#include",
    L"#define",
    L"#ifndef",
    L"#endif",
};

static const wchar_t *const declaration_words[] = {
    L"static",
    L"struct",
    L"union",
    L"enum",
    L"typedef",
    L"const",
    L"extern",
    L"volatile",
    L"inline",
};

static const wchar_t *const type_words[] = {
    L"void",
    L"char",
    L"short",
    L"int",
    L"long",
    L"float",
    L"double",
    L"signed",
    L"unsigned",
    L"bool",
    L"_Bool",
};

// set_syntax_language()が現在の言語に合わせて切り替える。文字列リテラルを借用する。
const wchar_t *comment_ev_str = L"//";



// chが英数字かアンダースコアなら0、それ以外は1を返す。
static int is_word_char(wint_t ch){
    return (iswalnum(ch) || ch == L'_') ? 0 : 1;
}

// line[pos]からkeywordが単語境界付きで一致するか調べる。一致なら0、不一致なら1。
static int keyword_at(const wint_t *line,int line_len,int pos,const wchar_t *keyword){
    int keyword_len = (int)wcslen(keyword);
    if(keyword_len == 0 || keyword_len > line_len - pos)return 1;
    if(pos > 0 && is_word_char(line[pos - 1]) == 0)return 1;
    if(pos + keyword_len < line_len && is_word_char(line[pos + keyword_len]) == 0)return 1;

    for(int i = 0;i < keyword_len;i++){
        if(line[pos + i] != (wint_t)keyword[i])return 1;
    }
    return 0;
}

// line[pos]からwordsを照合し、最初に単語境界まで一致した語の長さを返す。不一致は0。
int find_syntax_word(const wint_t *line,int line_len,int pos,
                     const wchar_t *const words[],size_t word_count){
    if(line == NULL || words == NULL || pos < 0 || pos >= line_len)return 0;

    for(size_t i = 0;i < word_count;i++){
        if(words[i] != NULL && keyword_at(line,line_len,pos,words[i]) == 0){
            return (int)wcslen(words[i]);
        }
    }
    return 0;
}

// (x,y)からword_lenセルをword_typeで登録する。同じ始点は上書きする。
// 返り値: 成功0、再確保失敗-1(既存要素へのポインタは無効になり得る)。
static int add_syntax_data(syntax *syntax,int x,int y,int word_len,syntax_type word_type){
    syntax_list_data *list = &syntax->syntax_list_data;
    int count = list->syntax_list_num;
    if(count >= list->syntax_list_allocate_num){
        syntax_data *data = realloc(list->syntax_data,((size_t)count + 1) * sizeof(*data));
        if(data == NULL)return -1;
        list->syntax_data = data;
        list->syntax_list_allocate_num = count + 1;
    }
    
    // 同じ始点の登録は後勝ちで上書きする。set_syntax_dataの呼び出し順が色の優先度になる。
    syntax_data *data = &list->syntax_data[count];
    bool use_new_arry = true; 
    for(int i = 0; i < count;i++){
        if(list->syntax_data[i].area.pos.x == x &&
            list->syntax_data[i].area.pos.y == y){
                data = &list->syntax_data[i];
                memset(data,0,sizeof(syntax_data));
                use_new_arry = false;
        }
    }
    data->area = (struct box){.pos = {x,y},.w = word_len,.h = 1};
    data->type = word_type;
    list->syntax_list_num = (use_new_arry)
        ?list->syntax_list_num+1:list->syntax_list_num;

    return 0;
}



// lineからwordsを探し、表示幅view_cols内をword_typeで登録する。
// 返り値: 成功0、追加失敗-1。
static int scan_syntax_words(syntax *syntax,const wint_t *line,int line_len,int view_cols,
                            int y,const wchar_t *const words[],size_t word_count,
                                syntax_type word_type){

    for(int x = 0;x < line_len && x < view_cols;x++){
        int word_len = find_syntax_word(line,line_len,x,words,word_count);
        if(word_len == 0)continue;

        // 単語の判定には行全体を使い、着色範囲だけ表示幅に収める。
        int draw_len = word_len;
        if(draw_len > view_cols - x)draw_len = view_cols - x;
        if(add_syntax_data(syntax,x,y,draw_len,word_type) < 0)return -1;
        x += word_len - 1;
    }
    return 0;
}

// 画面セル数分の配列を確保して件数を0にする(langは保持)。ncurses初期化後に呼ぶ。
// 返り値: 成功0、失敗-1。配列は呼び出し側でfreeする。
int init_syntax(syntax *syntax){
    if(syntax == NULL)return -1;
    int x;
    int y;
    getmaxyx(stdscr, y, x);
    if(x <= 0 || y <= 0)return -1;
    
    syntax->syntax_list_data.syntax_data = malloc((y * x) * sizeof(syntax_data));
    if(syntax->syntax_list_data.syntax_data == NULL)return -1;
    syntax->syntax_list_data.syntax_list_allocate_num = y * x;
    syntax->syntax_list_data.syntax_list_num = 0;
    return 0;
    
}

// langを保存し、行コメント記号をC/CPP/TSでは//、PYでは#にする。
// 返り値: 成功0、NULLか言語不正なら-1。
int set_syntax_language(language lang,syntax *syntax){
    if(syntax == NULL)return -1;
    switch(lang){
        case C:
        case CPP:
        case TS:
            comment_ev_str = L"//";
            break;
        case PY:
            comment_ev_str = L"#";
            break;
        case UNKNOWN:
            break;
        default:
            return -1;
    }
    syntax->lang = lang;
    return 0;
}



// 表示範囲を解析して着色情報を作り直す(複数行コメントは追跡しない)。
// 返り値: 登録件数、失敗-1(途中までの結果は残る)。
int set_syntax_data(syntax *syntax,struct editor_state *state){
    if(syntax == NULL || state == NULL)return -1;

    syntax->syntax_list_data.syntax_list_num = 0;
    if(syntax->syntax_list_data.syntax_data == NULL)return -1;

    // 見えている行だけ計算する。同じ始点は後のscanが上書きするので、
    // 優先したい種別(literal・コメント等)を後ろに置く。
    for(int h = 0;h < state->write_area.h;h++){
        int now_file_line_num = state->scr.scr_start_num + h;
        if(now_file_line_num < 0 || now_file_line_num >= editor_line_limit(state))break;
        int line_str_len    = editor_line_len(state,now_file_line_num);
        wint_t *line_st_ptr = editor_line_cells(state,now_file_line_num);
        if(line_st_ptr == NULL)continue;
        int view_cols = editor_view_cols(state);

        if(scan_syntax_words(syntax,line_st_ptr,line_str_len,view_cols,h,
            reserved_words,
            sizeof(reserved_words) / sizeof(reserved_words[0]),reserved_word) < 0)return -1;
        if(scan_syntax_words(syntax,line_st_ptr,line_str_len,view_cols,h,
            type_words,
            sizeof(type_words) / sizeof(type_words[0]),type) < 0)return -1;
        if(scan_syntax_words(syntax,line_st_ptr,line_str_len,view_cols,h,
            declaration_words,sizeof(declaration_words) / sizeof(declaration_words[0]),
            declaration_keyword) < 0)return -1;
        if(scan_syntax_method(syntax,line_st_ptr,
            line_str_len,view_cols,h,Method) < 0)return -1;
        if(scan_syntax_comment(syntax,line_st_ptr,
            line_str_len,view_cols,h,comment) < 0)return -1;
        if(scan_syntax_variable(syntax,line_st_ptr,
            line_str_len,view_cols,h,variable) < 0)return -1;
        if(scan_syntax_literal(syntax,line_st_ptr,
            line_str_len,view_cols,h,literal) < 0)return -1;
        if(scan_syntax_header_name(syntax,line_st_ptr,
            line_str_len,view_cols,h,header_name) < 0)return -1;
    }
    return syntax->syntax_list_data.syntax_list_num;
}

// 画面相対行lineの旧情報を削除し、その行だけ再解析する。
// 返り値: 全登録件数、失敗-1。
int update_line_syntax_data(syntax *syntax,struct editor_state *state,int line){
    if(syntax == NULL || state == NULL)return -1;
    if(syntax->syntax_list_data.syntax_data == NULL)return -1;

    // 編集のたびに全画面を再解析しないよう、対象行だけ詰め直して再計算する。
    int h = line;
    int now_file_line_num = state->scr.scr_start_num + h;
    if(now_file_line_num < 0 || now_file_line_num >= editor_line_limit(state))return -1;
    syntax_list_data *list = &syntax->syntax_list_data;
    int write_index = 0;
    for(int read_index = 0;read_index < list->syntax_list_num;read_index++){
        syntax_data *data = &list->syntax_data[read_index];
        if(data->area.pos.y == h)continue;
        if(write_index != read_index)list->syntax_data[write_index] = *data;
        write_index++;
    }
    list->syntax_list_num = write_index;

    int line_str_len = editor_line_len(state,now_file_line_num);
    wint_t *line_st_ptr = editor_line_cells(state,now_file_line_num);
    if(line_st_ptr == NULL)return list->syntax_list_num;
    int view_cols = editor_view_cols(state);
    if(scan_syntax_words(syntax,line_st_ptr,line_str_len,view_cols,h,
        reserved_words,sizeof(reserved_words) / sizeof(reserved_words[0]),reserved_word) < 0)return -1;
    if(scan_syntax_words(syntax,line_st_ptr,line_str_len,view_cols,h,
        type_words,sizeof(type_words) / sizeof(type_words[0]),type) < 0)return -1;
    if(scan_syntax_words(syntax,line_st_ptr,line_str_len,view_cols,h,
        declaration_words,sizeof(declaration_words) / sizeof(declaration_words[0]),declaration_keyword) < 0)return -1;
    if(scan_syntax_method(syntax,line_st_ptr,line_str_len,view_cols,h,Method) < 0)return -1;
    if(scan_syntax_comment(syntax,line_st_ptr,line_str_len,view_cols,h,comment) < 0)return -1;
    if(scan_syntax_variable(syntax,line_st_ptr,line_str_len,view_cols,h,variable) < 0)return -1;
    if(scan_syntax_literal(syntax,line_st_ptr,line_str_len,view_cols,h,literal) < 0)return -1;
    if(scan_syntax_header_name(syntax,line_st_ptr,line_str_len,view_cols,h,header_name) < 0)return -1;
    return syntax->syntax_list_data.syntax_list_num;
}



// line行からsize行分の構文色を、表示範囲に収めて描く。
void set_syntax_color_line(syntax *syntax,struct editor_state *state,uint16_t line,uint16_t size){

    for(int i = 0;i < syntax->syntax_list_data.syntax_list_num;i++){

        syntax_data tmp_syntax_data = syntax->syntax_list_data.syntax_data[i];
        struct box syntax_box = tmp_syntax_data.area;

        if(syntax_box.pos.y >= line && syntax_box.pos.y + syntax_box.h <= line + size){
            int view_cols = editor_view_cols(state);
            int col = syntax_box.pos.x;
            if(syntax_box.pos.y >= state->write_area.h ||
                col < 0 || col >= view_cols || syntax_box.w <= 0){
                    continue;
            }
            
            int end = col + (syntax_box.w < view_cols - col ? syntax_box.w : view_cols - col);
            int logical_line = state->scr.scr_start_num + syntax_box.pos.y;
            int len = editor_line_len(state,logical_line);
            wint_t *cells = editor_line_cells(state,logical_line);
            
            if(cells == NULL)continue;
            // 全角文字は2セル目が0で埋まっているため、着色範囲が文字の途中で切れないよう両端を広げる。
            while(col > 0 && col < len && cells[col] == 0)col--;
            while(end < len && end < view_cols && cells[end] == 0)end++;

            
            short syntax_color = syntax_color_pair(tmp_syntax_data.type);
            color_text_cells(state,
                syntax_box.pos.y + state->write_area.y_start,
                col + state->write_area.x_start,
                end - col,
                syntax_color
            );
        }
    }
    return;
}

// (x,y)からwidthセルへ色ペアcolorを適用する。ACS罫線の属性は保つ。
static void color_text_cells(struct editor_state *state,int y,int x,int width,short color){
    int start = -1;
    for(int i = 0;i < width;i++){

        // 補完ウィンドウ上のセルは補完側の色を使うので上書きしない。
        // start--は、startが未設定(-1)のとき末尾の着色を走らせないため。
        if(SETTINGS_DATA[SETTINGS_ID_AUTO_COMPLETE_ENABLED].ValueData.Value.bool_value &&
            state->edit_input_complete_data.show){
            struct box complete_box = complete_box_screen(state);
            if(box_contains_point(complete_box,(struct pos){x + i,y}) == 0){
                start--;
                break;
            }
        }
        // 枠線(ACS文字)は属性を変えると崩れるので、その手前までで着色を区切る。
        if(mvinch(y,x + i) & A_ALTCHARSET){
            if(start >= 0){
                mvchgat(y,x + start,i - start,A_NORMAL,color,NULL);
                start = -1;
            }
        }
        else if(start < 0){
            start = i;
        }
    }

    if(start >= 0){
        mvchgat(y,x + start,width - start,A_NORMAL,color,NULL);
    }
}

// 本文領域を通常色に戻し、syntaxの可視範囲へ構文色を適用する。
// 返り値: stateがNULLなら-1、それ以外0。
int apply_syntax_color(struct editor_state *state,syntax syntax){
    if(state == NULL)return -1;

    int syntax_num = syntax.syntax_list_data.syntax_list_num;
    
    // 本文描画の後に色だけを重ねる方式なので、まず通常色に戻して前回の着色を消す。
    short normal_color = PAIR_TEXT_;
    for(int h = 0;h < state->write_area.h;h++){
        if(state->write_area.w > 0){
            color_text_cells(state,state->write_area.y_start + h,state->write_area.x_start,
                state->write_area.w,normal_color);
            }
    }
    if(syntax.lang == UNKNOWN)return 0;

    for(int i = 0;i < syntax_num;i++){
        syntax_data *data = &syntax.syntax_list_data.syntax_data[i];
        struct box *area = &data->area;
        if(area->pos.y < 0 || area->pos.y + area->h - 1 < 0)continue;

        else if(area->pos.y >= state->write_area.h || area->pos.y + area->h - 1 >= state->write_area.h)continue;

        short syntax_color = syntax_color_pair(data->type); 
        color_text_cells(state,state->write_area.y_start + area->pos.y,
            state->write_area.x_start + area->pos.x,
            area->w,syntax_color);
    }

    
    return 0;
}


// 括弧が続く識別子をメソッド(.や->の後はmember_method)として登録する。
// 返り値: 成功0、追加失敗-1。
int scan_syntax_method(syntax *syntax,wint_t *line_st_ptr,
    int line_len,int view_cols,int h,syntax_type mthod){

    for(int x = 0;x < line_len && x < view_cols;x++){
        if(x > 0 && is_word_char(line_st_ptr[x - 1]) == 0)continue;
        if(!iswalpha(line_st_ptr[x]) && line_st_ptr[x] != L'_')continue;

        int start_x = x;
        while(x < line_len && is_word_char(line_st_ptr[x]) == 0)x++;
        int word_len = x - start_x;
        while(x < line_len && iswspace(line_st_ptr[x]))x++;
        int next_x = x;
        x--; // forのx++と合わせ、空白の次の文字から再走査する。
        if(next_x >= line_len || line_st_ptr[next_x] != L'(')continue;
        if(find_syntax_word(line_st_ptr,line_len,start_x,reserved_words,
            sizeof(reserved_words) / sizeof(reserved_words[0])) > 0)continue;
        if(find_syntax_word(line_st_ptr,line_len,start_x,type_words,
            sizeof(type_words) / sizeof(type_words[0])) > 0)continue;
        if(find_syntax_word(line_st_ptr,line_len,start_x,declaration_words,
            sizeof(declaration_words) / sizeof(declaration_words[0])) > 0)continue;

        if(word_len > view_cols - start_x)word_len = view_cols - start_x;
        int prev_x = start_x - 1;
        while(prev_x >= 0 && iswspace(line_st_ptr[prev_x]))prev_x--;
        syntax_type method_type = mthod;
        // 直前が「.」「->」なら関数ではなくメンバー呼び出しとして別色にする。
        if(prev_x >= 0 && (line_st_ptr[prev_x] == L'.' ||
            (prev_x > 0 && line_st_ptr[prev_x] == L'>' && line_st_ptr[prev_x - 1] == L'-'))){
            method_type = member_method;
        }
        if(add_syntax_data(syntax,start_x,h,word_len,method_type) < 0)return -1;

            
    }
    return 0;
}

// 行コメント記号からview_colsまでをcommentとして登録する(文字列内の記号も検出する)。
// 返り値: 成功0、追加失敗-1。
int scan_syntax_comment(syntax *syntax,wint_t *line_st_ptr,
        int line_len,int view_cols,int h,syntax_type comment){

    int limit = line_len < view_cols ? line_len : view_cols;
    int comment_ev_str_len = (int)wcslen(comment_ev_str);
    for(int i = 0;i + comment_ev_str_len <= limit;i++){
        bool is_comment_start = true;
        for(int j = 0;j < comment_ev_str_len;j++){
            if(line_st_ptr[i + j] != (wint_t)comment_ev_str[j]){
                is_comment_start = false;
                break;
            }
        }
        if(is_comment_start){
            return add_syntax_data(
                syntax,
                i,
                h,
                (view_cols - i),
                comment);
        }
    }
    return 0;
}


// 型名に続く識別子を登録する(関数形式は除く)。返り値: 成功0、追加失敗-1。
int scan_syntax_variable(syntax *syntax,wint_t *line_st_ptr,
        int line_len,int view_cols,int h,syntax_type comment){
    int limit = line_len < view_cols ? line_len : view_cols;
    for(int i = 0;i < limit;i++){
        int type_len = find_syntax_word(line_st_ptr,line_len,i,type_words,
            sizeof(type_words) / sizeof(type_words[0]));
        if(type_len == 0)continue;

        // 「int *p」「int a, b」の変数名を色付けするため、型名とポインタ記号・空白を読み飛ばす。
        i += type_len;
        while(i < limit && (iswspace(line_st_ptr[i]) || line_st_ptr[i] == L'*'))i++;
        if(i >= limit)break;
        if(find_syntax_word(line_st_ptr,line_len,i,type_words,
            sizeof(type_words) / sizeof(type_words[0])) > 0){
            i--; // 「unsigned int」のように型が続く場合は次ループで後ろの型から数え直す。
            continue;
        }
        if(!iswalpha(line_st_ptr[i]) && line_st_ptr[i] != L'_')continue;

        int st_pos_x = i;
        while(i < limit && is_word_char(line_st_ptr[i]) == 0)i++;
        int word_len = i - st_pos_x;
        while(i < limit && iswspace(line_st_ptr[i]))i++;
        if(i < limit && line_st_ptr[i] == L'(')continue; // 関数宣言は変数色にしない(Method側が着色する)。

        if(add_syntax_data(syntax,st_pos_x,h,word_len,comment) < 0)return -1;
        i--; // forのi++で名前の直後の文字(,など)を読み飛ばさないための補正。
    }
    return 0;
}

// 全着色範囲の行座標にyを加える(正で下)。画面外へ出た要素も残す。
// 返り値: 成功0、NULLなら-1。
int move_syntax_pos_data(syntax *syntax,int y){
    if(syntax == NULL)return -1;
    syntax_list_data *syntax_list = &syntax->syntax_list_data;
    for(int i = 0;i <syntax_list->syntax_list_num;i++){
        syntax_list->syntax_data[i].area.pos.y += y;
    }
    return 0;
}

// syntax_data_ptrを内部一覧へ借用で登録する。登録解除・解放の処理は無い。
// 返り値: 成功0、失敗-1。
int add_garbage_collection(syntax_data *syntax_data_ptr){
    if(syntax_data_ptr == NULL)return -1;
    if(syntax_data_collection == NULL){
        syntax_data_collection = 
            malloc(sizeof(struct syntax_data *) * garbage_collection_allocate_num);
        if(syntax_data_collection == NULL)return -1;
    }
    else if(garbage_collection_allocate_num <= collection_count){
        syntax_data **tmp_syntax_data_collection = 
            realloc(syntax_data_collection,
                sizeof(syntax_data *) * (collection_count * 2));
        if(tmp_syntax_data_collection == NULL)return -1;
        syntax_data_collection = tmp_syntax_data_collection;
        garbage_collection_allocate_num = collection_count * 2;
    }
    syntax_data_collection[collection_count] = syntax_data_ptr;
    collection_count++;
    return 0;
}


// 全着色範囲にy行を加え、view_rowsの外へ出た情報を削除する。
// 返り値: 成功0、NULLかview_rowsが0以下なら-1。
int scroll_syntax_pos_data(syntax *syntax_ptr,int y,int view_rows){
    if(syntax_ptr == NULL || view_rows <= 0)return -1;
    if(move_syntax_pos_data(syntax_ptr,y) < 0)return -1;

    syntax_list_data *list = &syntax_ptr->syntax_list_data;
    int write_index = 0;
    // スクロール後も再解析せず使い回し、画面外に出た分だけを前へ詰めて捨てる。
    for(int read_index = 0;read_index < list->syntax_list_num;read_index++){
        syntax_data *data = &list->syntax_data[read_index];
        if(data->area.pos.y + data->area.h - 1 < 0 || data->area.pos.y >= view_rows)continue;
        if(write_index != read_index)list->syntax_data[write_index] = *data;
        write_index++;
    }
    list->syntax_list_num = write_index;
    return 0;
}

// 行頭#includeのヘッダー名を囲み文字ごと登録する。返り値: 成功0、追加失敗-1。
int scan_syntax_header_name(syntax *syntax,wint_t *line_st_ptr,
        int line_len,int view_cols,int h,syntax_type str_type){
    const wchar_t *const words[] = {
        L"#include"
    };

    int include_len = find_syntax_word(
        line_st_ptr,
        line_len,
        0,
        words,
        sizeof(words) / sizeof(words[0])
    );
    if(include_len == 0)return 0;

    int limit = line_len < view_cols ? line_len : view_cols;
    int start_x = include_len;
    while(start_x < limit && iswspace(line_st_ptr[start_x]))start_x++;
    if(start_x >= limit)return 0;

    wint_t close_ch;
    if(line_st_ptr[start_x] == L'<')close_ch = L'>';
    else if(line_st_ptr[start_x] == L'"')close_ch = L'"';
    else return 0;

    int end_x = start_x + 1;
    while(end_x < limit && line_st_ptr[end_x] != close_ch)end_x++;
    if(end_x >= limit)return 0;

    return add_syntax_data(syntax,start_x,h,end_x - start_x + 1,str_type);
}

// 閉じたリテラルを登録する(文字列はliteral_type、文字はcharacter_literal)。
// 返り値: 成功0、追加失敗-1。
int scan_syntax_literal(syntax *syntax,wint_t *line_st_ptr,
        int line_len,int view_cols,int h,syntax_type literal_type){
    int limit = line_len < view_cols ? line_len : view_cols;

    for(int i = 0;i < limit;i++){
        wint_t quote = line_st_ptr[i];
        if(quote != L'"' && quote != L'\'')continue;

        int start_x = i;
        bool escaped = false;
        for(i++;i < limit;i++){
            if(escaped){
                escaped = false;
                continue;
            }
            if(line_st_ptr[i] == L'\\'){
                escaped = true;
                continue;
            }
            if(line_st_ptr[i] == quote){
                if(add_syntax_data(
                    syntax,
                    start_x,
                    h,
                    i - start_x + 1,
                    quote == L'\'' ? character_literal : literal_type
                ) < 0)return -1;
                break;
            }
        }
    }
    return 0;
}
