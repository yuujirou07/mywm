#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include<cjson/cJSON.h>
#include "lsp_src/lsp_communication.h"
#include "editor.h"
#include "editor_log.h"
#include "editor_types.h"

#define LSP_INVALID_FD_ (-1) // 言語サーバーとのパイプが未接続であることを表す値。
#define LSP_HEADER_MAX_ 8192 // 受信するLSPヘッダーの最大バイト数。
#define LSP_CONTENT_MAX_ ((size_t)32 * 1024 * 1024) // fdへdataのlenバイトを全て書く。短い書込みは続行し、EINTRは再試行する。

// 返り値: 完了0、書込失敗・0バイト書込みは-1。blocking fdでは完了まで待機する。
static int lsp_write_all(int fd, const char *data, size_t len)
{
    size_t written = 0;

    while(written < len){
        ssize_t result = write(fd, data + written, len - written);
        if(result == -1){
            if(errno == EINTR){
                continue;
            }
            return -1;
        }
        if(result == 0){
            return -1;
        }
        written += (size_t)result;
    }

    return 0;
}

// fdからlenバイトを読む(EINTRは再試行)。data[len]にNULを書くのでlen+1バイト必要。
// 返り値: 完了0、失敗・途中EOFは-1。
static int lsp_read_all(int fd, char *data, size_t len)
{
    size_t read_size = 0;

    while(read_size < len){
        ssize_t result = read(fd, data + read_size, len - read_size);
        if(result == -1){
            if(errno == EINTR){
                continue;
            }
            return -1;
        }
        if(result == 0){
            return -1;
        }
        read_size += (size_t)result;
    }
    data[len] = NUL_;
    return 0;
}

// headerからContent-Length(上限32MiB)を探して返す。
// 返り値: 未検出・変換失敗・上限超過はSIZE_MAX。
static size_t lsp_parse_content_length(const char *header)
{
    const char *line = header;

    while(*line != NUL_){
        const char *line_end = strstr(line, "\r\n");
        size_t line_len = line_end != NULL ? (size_t)(line_end - line) : strlen(line);

        if(line_len >= 15 && strncasecmp(line, "Content-Length:", 15) == 0){
            const char *value = line + 15;
            char *end = NULL;
            unsigned long long length;

            while(*value == ' ' || *value == '\t'){
                value++;
            }
            errno = 0;
            length = strtoull(value, &end, 10);
            if(errno != 0 || end == value || 
                *value == '-' || length > (unsigned long long)LSP_CONTENT_MAX_){
                return SIZE_MAX;
            }
            return (size_t)length;
        }

        if(line_end == NULL){
            break;
        }
        line = line_end + 2;
    }

    return SIZE_MAX;
}

// chが英数字か/-._~ならURIへそのままコピーできるので0、それ以外は1を返す。
static int lsp_is_uri_safe(unsigned char ch)
{
    return (isalnum(ch) || ch == '/' || ch == '-' || ch == '.' || ch == '_' || ch == '~') ? 0 : 1;
}

// lspを未接続の値で初期化する(既存の接続は閉じない)。NULLなら何もしない。
void lsp_process_init(struct lsp_process *lsp)
{
    if(lsp == NULL){
        return;
    }

    lsp->pid = -1;
    lsp->to_server_fd = LSP_INVALID_FD_;
    lsp->from_server_fd = LSP_INVALID_FD_;
    lsp->initialized = false;
    lsp->epfd = -1;
    lsp->lsp_root_uri = NULL;
    memset(&lsp->ev, 0, sizeof(lsp->ev));
    lsp->update_data.file_update_counter = 0;
    lsp->update_data.path_name[0] = NUL_;
    lsp->lsp_language_id[0] = NUL_;
}

// commandをfork/execし、pidと標準入出力のパイプをlspへ保存する。
// 返り値: 成功0、失敗-1(子のexec成功は保証しない)。終了時はlsp_close_serverを呼ぶ。
int lsp_start_server(struct lsp_process *lsp, const char *command, char *const argv[])
{
    int to_server[2] = {LSP_INVALID_FD_, LSP_INVALID_FD_};
    int from_server[2] = {LSP_INVALID_FD_, LSP_INVALID_FD_};
    char *default_argv[2];
    pid_t pid;

    if(lsp == NULL || command == NULL){
        return -1;
    }

    lsp_process_init(lsp);

    default_argv[0] = (char *)command;
    default_argv[1] = NULL;
    if(argv == NULL){
        argv = default_argv;
    }

    if(pipe(to_server) == -1){
        return -1;
    }
    if(pipe(from_server) == -1){
        close(to_server[0]);
        close(to_server[1]);
        return -1;
    }

    pid = fork();
    if(pid == -1){
        close(to_server[0]);
        close(to_server[1]);
        close(from_server[0]);
        close(from_server[1]);
        return -1;
    }

    if(pid == 0){
        int null_fd;

        if(dup2(to_server[0], STDIN_FILENO) == -1 ||
           dup2(from_server[1], STDOUT_FILENO) == -1){
            _exit(1);
        }

        null_fd = open("/dev/null", O_WRONLY);
        if(null_fd != -1){
            dup2(null_fd, STDERR_FILENO);
            close(null_fd);
        }

        close(to_server[0]);
        close(to_server[1]);
        close(from_server[0]);
        close(from_server[1]);

        execvp(command, argv);
        _exit(127);
    }

    close(to_server[0]);
    close(from_server[1]);

    lsp->pid = pid;
    lsp->to_server_fd = to_server[1];
    lsp->from_server_fd = from_server[0];

    return 0;
}

// 通信fdを閉じ、子をWNOHANGで一度だけ回収確認してpidを-1にする。NULLなら何もしない。
void lsp_close_server(struct lsp_process *lsp)
{
    if(lsp == NULL){
        return;
    }

    if(lsp->epfd >= 0){
        close(lsp->epfd);
        lsp->epfd = -1;
    }
    if(lsp->to_server_fd != LSP_INVALID_FD_){
        close(lsp->to_server_fd);
        lsp->to_server_fd = LSP_INVALID_FD_;
    }
    if(lsp->from_server_fd != LSP_INVALID_FD_){
        close(lsp->from_server_fd);
        lsp->from_server_fd = LSP_INVALID_FD_;
    }
    if(lsp->pid > 0){
        // 危険: 未終了でもpidを捨てるので、子プロセスやゾンビを回収できなくなる可能性がある。
        waitpid(lsp->pid, NULL, WNOHANG);
        lsp->pid = -1;
    }
}

// pathにfile://を付けてエンコードし、uriへ書く(絶対パス化はしない)。
// 返り値: 成功0、引数不正・容量不足-1。
int lsp_path_to_file_uri(char *uri, size_t uri_size, const char *path)
{
    static const char prefix[] = "file://";
    static const char hex[] = "0123456789ABCDEF";
    size_t pos = 0;

    if(uri == NULL || uri_size == 0 || path == NULL){
        return -1;
    }

    for(size_t i = 0; prefix[i] != NUL_; i++){
        if(pos + 1 >= uri_size){
            uri[0] = NUL_;
            return -1;
        }
        uri[pos++] = prefix[i];
    }

    for(size_t i = 0; path[i] != NUL_; i++){
        unsigned char ch = (unsigned char)path[i];

        if(lsp_is_uri_safe(ch) == 0){
            if(pos + 1 >= uri_size){
                uri[0] = NUL_;
                return -1;
            }
            uri[pos++] = (char)ch;
        }
        else{
            if(pos + 3 >= uri_size){
                uri[0] = NUL_;
                return -1;
            }
            uri[pos++] = '%';
            uri[pos++] = hex[ch >> 4];
            uri[pos++] = hex[ch & 0x0f];
        }
    }

    uri[pos] = NUL_;
    return 0;
}

// jsonにContent-Lengthヘッダーを付けてfdへ全バイト送信する。返り値: 成功0、失敗-1。
int lsp_send(int fd, const char *json)
{
    char header[128];
    size_t json_len;
    int header_len;

    if(json == NULL){
        return -1;
    }

    json_len = strlen(json);
    header_len = snprintf(header, sizeof(header), "Content-Length: %zu\r\n\r\n", json_len);
    if(header_len < 0 || (size_t)header_len >= sizeof(header)){
        return -1;
    }

    if(lsp_write_all(fd, header, (size_t)header_len) == -1){
        return -1;
    }
    return lsp_write_all(fd, json, json_len);
}

// fdへinitialize要求を送る。root_uriはエンコード済みであること。
// 返り値: 成功0、失敗-1。
int lsp_send_initialize(int fd, int id, pid_t process_id, const char *root_uri)
{
    const char *json_format =
        "{\"jsonrpc\":\"2.0\","
        "\"id\":%d,"
        "\"method\":\"initialize\","
        "\"params\":{"
            "\"processId\":%ld,"
            "\"rootUri\":\"%s\","
            "\"capabilities\":{}"
        "}}";
    int json_len;
    char *json;
    int result;

    if(root_uri == NULL){
        return -1;
    }

    json_len = snprintf(NULL, 0, json_format, id, (long)process_id, root_uri);
    if(json_len < 0){
        return -1;
    }

    json = malloc((size_t)json_len + 1);
    if(json == NULL){
        return -1;
    }

    snprintf(json, (size_t)json_len + 1, json_format, id, (long)process_id, root_uri);
    result = lsp_send(fd, json);
    free(json);

    return result;
}

// fdからメッセージを1件読み、NUL終端のJSON本文を返す(呼び出し側がfree)。失敗NULL。
char *lsp_read_message(int fd){

    char header[LSP_HEADER_MAX_ + 1];
    size_t header_len = 0;
    size_t content_length;
    char *json;

    // 危険: epollは完全なメッセージを保証しないため、分割受信するとUI全体が止まる。
    while(header_len < LSP_HEADER_MAX_){
        if(lsp_read_all(fd, &header[header_len], 1) == -1){
            return NULL;
        }
        header_len++;

        if(header_len >= 4 && strcmp(&header[header_len - 4], "\r\n\r\n") == 0){
            break;
        }
    }

    if(header_len >= LSP_HEADER_MAX_){
        return NULL;
    }

    content_length = lsp_parse_content_length(header);
    if(content_length == SIZE_MAX){
        return NULL;
    }

    json = malloc(content_length + 1);
    if(json == NULL){
        return NULL;
    }

    if(lsp_read_all(fd, json, content_length) == -1){
        free(json);
        return NULL;
    }

    return json;
}

// 受信メッセージを種類別に処理する。initialize応答にはinitialized通知を返し、
// 診断通知はエラーログへ書く。
void lsp_handle_message(struct lsp_process *lsp, char *msg){
    cJSON *root;
    cJSON *jsonrpc;
    cJSON *method;
    cJSON *id;
    cJSON *result;
    cJSON *error;

    if(lsp == NULL || msg == NULL){
        return;
    }

    root = cJSON_Parse(msg);
    if(root == NULL){
        return;
    }

    jsonrpc = cJSON_GetObjectItemCaseSensitive(root, "jsonrpc");
    method = cJSON_GetObjectItemCaseSensitive(root, "method");
    id = cJSON_GetObjectItemCaseSensitive(root, "id");
    result = cJSON_GetObjectItemCaseSensitive(root, "result");
    error = cJSON_GetObjectItemCaseSensitive(root, "error");

    if(!cJSON_IsString(jsonrpc) || strcmp(jsonrpc->valuestring, "2.0") != 0){
        cJSON_Delete(root);
        return;
    }

    if(cJSON_IsString(method)){
        if(cJSON_IsNumber(id)){
            error_log_write("unsupported LSP request\n");
        }
        else if(strcmp(method->valuestring, "textDocument/publishDiagnostics") == 0){
            error_log_write(msg);
            error_log_write("\n");
        }
    }
    else if(cJSON_IsNumber(id) && id->valueint == initialize_id_num_ && !lsp->initialized){
        if(error != NULL){
            error_log_write(msg);
            error_log_write("\n");
        }
        else if(result != NULL && lsp_send(lsp->to_server_fd,
            "{\"jsonrpc\":\"2.0\",\"method\":\"initialized\",\"params\":{}}") == 0){
            lsp->initialized = true;
        }
    }

    cJSON_Delete(root);
}

// 要求ID履歴を1始まりの連番で初期化する。
void initialize_id(struct lsp_send_receve_id_data *id_data){
    int size = sizeof(id_data->used_id_history);
    int arry_size = size/sizeof(int);
    for(int i = 0; i < arry_size ;i++){
        id_data->used_id_history[i] = i + 1;
    }
    id_data->id_storage_counter = 0;
}

// LSPへ通知する言語IDをlspへコピーする。NULLか長すぎるなら変更しない。
void set_lsp_use_language(struct lsp_process *lsp,char *language){
    if(language == NULL)return;
    
    int language_name_size = sizeof(lsp->lsp_language_id);
    int language_name = strlen(language);

    if(language_name_size < language_name){
        return;
    }

    snprintf(
        lsp->lsp_language_id,
        language_name_size,
        "%.31s",//31バイトに制限する
        language
        );

    return;
}

// didOpen通知(文書URI・言語ID・全文)を送る。返り値: 成功0、失敗-1。
int lsp_send_did_open(int fd, const char *uri,
                      const char *language_id, const char *text)
{
        
    int result = -1;
    cJSON *root = cJSON_CreateObject();
    cJSON *params;
    cJSON *document;
    char *json;

    if(root == NULL || uri == NULL || language_id == NULL || text == NULL){
        cJSON_Delete(root);
        return -1;
    }

    cJSON_AddStringToObject(root, "jsonrpc", "2.0");
    cJSON_AddStringToObject(root, "method", "textDocument/didOpen");

    params = cJSON_AddObjectToObject(root, "params");
    document = cJSON_AddObjectToObject(params, "textDocument");
    cJSON_AddStringToObject(document, "uri", uri);
    cJSON_AddStringToObject(document, "languageId", language_id);
    cJSON_AddNumberToObject(document, "version", 1);
    cJSON_AddStringToObject(document, "text", text);

    json = cJSON_PrintUnformatted(root);
    if(json != NULL){
        result = lsp_send(fd, json);
        free(json);
    }

    cJSON_Delete(root);
    return result;
}


// didChange通知(新しい版と全文)を送る。返り値: 成功0、失敗-1。
int lsp_send_did_change(int fd, const char *uri, int version, const char *text)
{
    int result = -1;
    cJSON *root;
    cJSON *params;
    cJSON *document;
    cJSON *changes;
    cJSON *change;
    char *json;

    if(uri == NULL || text == NULL || version < 1){
        return -1;
    }

    root = cJSON_CreateObject();
    if(root == NULL){
        return -1;
    }

    if(cJSON_AddStringToObject(root, "jsonrpc", "2.0") == NULL ||
       cJSON_AddStringToObject(root, "method", "textDocument/didChange") == NULL){
        cJSON_Delete(root);
        return -1;
    }

    params = cJSON_AddObjectToObject(root, "params");
    if(params == NULL){
        cJSON_Delete(root);
        return -1;
    }

    document = cJSON_AddObjectToObject(params, "textDocument");
    if(document == NULL ||
       cJSON_AddStringToObject(document, "uri", uri) == NULL ||
       cJSON_AddNumberToObject(document, "version", version) == NULL){
        cJSON_Delete(root);
        return -1;
    }

    changes = cJSON_AddArrayToObject(params, "contentChanges");
    change = cJSON_CreateObject();
    if(changes == NULL || change == NULL){
        cJSON_Delete(change);
        cJSON_Delete(root);
        return -1;
    }
    if(!cJSON_AddItemToArray(changes, change)){
        cJSON_Delete(change);
        cJSON_Delete(root);
        return -1;
    }
    if(cJSON_AddStringToObject(change, "text", text) == NULL){
        cJSON_Delete(root);
        return -1;
    }

    json = cJSON_PrintUnformatted(root);
    if(json != NULL){
        result = lsp_send(fd, json);
        free(json);
    }

    cJSON_Delete(root);
    return result;
}

// 要求データからLSP用JSON文字列を*msgへ生成する(呼び出し側がfree)。
// 返り値: 成功0、失敗-1(*msgはNULL)。
int lsp_make_msg(lsp_send_msg_data msg_data, char **msg){
    cJSON *root;
    cJSON *params;
    cJSON *text_document;
    cJSON *position;
    char *json;

    if(msg == NULL){
        return -1;
    }
    *msg = NULL;

    if(msg_data.id <= 0 || msg_data.uri == NULL ||
       msg_data.pos.line < 0 || msg_data.pos.character < 0){
        return -1;
    }

    root = cJSON_CreateObject();
    if(root == NULL){
        return -1;
    }

    if(cJSON_AddStringToObject(root, "jsonrpc", "2.0") == NULL ||
       cJSON_AddNumberToObject(root, "id", msg_data.id) == NULL){
        cJSON_Delete(root);
        return -1;
    }

    switch(msg_data.lsp_method){
        case lsp_method_completion:
            if(cJSON_AddStringToObject(root, "method", "textDocument/completion") == NULL){
                cJSON_Delete(root);
                return -1;
            }
            break;
        case lsp_method_none:
        default:
            cJSON_Delete(root);
            return -1;
    }

    params = cJSON_AddObjectToObject(root, "params");
    if(params == NULL){
        cJSON_Delete(root);
        return -1;
    }

    text_document = cJSON_AddObjectToObject(params, "textDocument");
    if(text_document == NULL ||
       cJSON_AddStringToObject(text_document, "uri", msg_data.uri) == NULL){
        cJSON_Delete(root);
        return -1;
    }

    position = cJSON_AddObjectToObject(params, "position");
    if(position == NULL ||
       cJSON_AddNumberToObject(position, "line", msg_data.pos.line) == NULL ||
       cJSON_AddNumberToObject(position, "character", msg_data.pos.character) == NULL){
        cJSON_Delete(root);
        return -1;
    }

    json = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if(json == NULL){
        return -1;
    }

    *msg = json;
    return 0;
}

// 現在のファイルとカーソル位置で補完要求を送る。返り値: 成功0、失敗-1。
int lsp_send_completion(int lsp_fd,struct editor_state *state){
    lsp_send_msg_data msg_data = {0};
    msg_data.id = 3;
    msg_data.lsp_method = lsp_method_completion;
    msg_data.pos.line = state->cursor.file_pos.y;
    msg_data.pos.character = state->cursor.file_pos.x;
    char uri[512];
    lsp_path_to_file_uri(uri,sizeof(uri),state->file_data.now_open_path_name);
    msg_data.uri = uri;

    char *lsp_msg_ptr = NULL;
    if(lsp_make_msg(msg_data,&lsp_msg_ptr) == -1){
        return -1;
    }

    int result = lsp_send(lsp_fd,lsp_msg_ptr);
    free(lsp_msg_ptr);
    return result;
}
