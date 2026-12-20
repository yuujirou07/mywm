#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <sys/epoll.h>

#include "lsp_settings.h"
#include "editor.h"
#include "editor_log.h"

int is_lsp_enabled(struct editor_state *state){
    return (state != NULL && SETTINGS_DATA[SETTINGS_ID_LSP_USE].ValueData.Value.bool_value) ? 0 : 1;
}

struct lsp_process *lsp_run(const char *root_path,const char *language){
    if(root_path == NULL || language == NULL){
        return NULL;
    }

    struct lsp_process *tmp_lsp_process = malloc(sizeof(struct lsp_process));
    if(tmp_lsp_process == NULL){
        perror("malloc");
        return NULL;
    }
    lsp_process_init(tmp_lsp_process);

    char root_uri[(PATH_MAX * 3) + sizeof("file://")];
    char *lsp_argv[] = {"clangd", NULL};

    initialize_id(&tmp_lsp_process->id_data);

    if(lsp_path_to_file_uri(root_uri, sizeof(root_uri),root_path) == -1){
        error_log_write("cant make lsp root uri :(");
        free(tmp_lsp_process);
        return NULL;
    }
    if(lsp_start_server(tmp_lsp_process, "clangd", lsp_argv) == -1){
        error_log_write("cant start lsp server :(");
        free(tmp_lsp_process);
        return NULL;
    }
    if(lsp_send_initialize(
        tmp_lsp_process->to_server_fd,
        tmp_lsp_process->id_data.used_id_history[tmp_lsp_process->id_data.id_storage_counter++],
        getpid(),root_uri ) == -1){

        error_log_write("cant send lsp initialize :(");
        lsp_close_server(tmp_lsp_process);
        free(tmp_lsp_process);
        return NULL;
    }

    tmp_lsp_process->lsp_root_uri = strdup(root_uri);
    set_lsp_use_language(tmp_lsp_process,(char *)language);

    /* epollインスタンスを作成 */
    tmp_lsp_process->epfd = epoll_create(FDS_N_);
    if(tmp_lsp_process->epfd < 0){
        error_log_write("cant create lsp epoll\n");
        tmp_lsp_process->epfd = -1;
        return tmp_lsp_process;
    }

    /* from_server_fdの入力待ちイベントを設定してepollへ追加する */
    memset(&tmp_lsp_process->ev, 0, sizeof(struct epoll_event));
    tmp_lsp_process->ev.events = EPOLLIN;
    tmp_lsp_process->ev.data.fd = tmp_lsp_process->from_server_fd;
    if(epoll_ctl(
        tmp_lsp_process->epfd,
        EPOLL_CTL_ADD,
        tmp_lsp_process->from_server_fd,
        &tmp_lsp_process->ev) == -1){

        error_log_write("cant add lsp fd to epoll\n");
        close(tmp_lsp_process->epfd);
        tmp_lsp_process->epfd = -1;
    }

    return tmp_lsp_process;
}

// dataを空にする。既存の要素は解放しないので、初期化済みのdataには使わない。
void lsp_server_data_init(lsp_server_data *data){
    if(data == NULL){
        return;
    }
    data->lsp_proc_list = NULL;
    data->lsp_proc_num = 0;
    data->lsp_proc_allocate_num = 0;
}

int lsp_server_data_add(lsp_server_data *data,struct lsp_process *proc){
    if(data == NULL || proc == NULL){
        return -1;
    }

    if(data->lsp_proc_num >= data->lsp_proc_allocate_num){
        size_t new_num = (data->lsp_proc_allocate_num == 0) ? 2 : data->lsp_proc_allocate_num * 2;
        struct lsp_process **tmp_list =
            realloc(data->lsp_proc_list,sizeof(struct lsp_process *) * new_num);
        if(tmp_list == NULL){
            return -1;
        }
        data->lsp_proc_list = tmp_list;
        data->lsp_proc_allocate_num = new_num;
    }

    data->lsp_proc_list[data->lsp_proc_num++] = proc;
    return 0;
}

void lsp_server_data_destroy(lsp_server_data *data){
    if(data == NULL){
        return;
    }

    for(size_t i = 0;i < data->lsp_proc_num;i++){
        struct lsp_process *proc = data->lsp_proc_list[i];
        if(proc == NULL){
            continue;
        }
        lsp_close_server(proc);
        free(proc->lsp_root_uri);
        free(proc);
    }
    free(data->lsp_proc_list);
    lsp_server_data_init(data);
}

struct lsp_process *lsp_get_active(struct editor_input_context *ctx){
    if(ctx == NULL || ctx->lsp_server_data.lsp_proc_num == 0){
        return NULL;
    }
    return ctx->lsp_server_data.lsp_proc_list[0];
}

int is_lsp_running(struct editor_input_context *ctx){
    if(ctx == NULL){
        return 1;
    }

    lsp_server_data *data = &ctx->lsp_server_data;
    for(size_t i = 0;i < data->lsp_proc_num;i++){
        if(data->lsp_proc_list[i] != NULL && data->lsp_proc_list[i]->epfd >= 0){
            return 0;
        }
    }
    return 1;
}

// lsp->epfdでtimeout_ms待ち、受信メッセージを処理する。失敗時はepfdを閉じて-1にする。
static void lsp_poll_events(struct lsp_process *lsp,int timeout_ms){
    struct epoll_event events[FDS_N_];

    int n_events = epoll_wait(lsp->epfd, events, FDS_N_, timeout_ms);
    if(n_events < 0){
        error_log_write("lsp epoll_wait error\n");
        close(lsp->epfd);
        lsp->epfd = -1;
        return;
    }

    for(int i = 0; i < n_events; i++){
        if(events[i].data.fd < 0)continue;
        if(events[i].data.fd != lsp->from_server_fd)continue;

        char *msg = lsp_read_message(lsp->from_server_fd);
        if(msg == NULL){
            // 1件分の読み取りに失敗したら、壊れたストリームを読み続けないよう残りのイベントも打ち切る。
            break;
        }
        lsp_handle_message(lsp, msg);
        error_log_write(lsp->from_server_msg_buff);
        free(msg);
    }
}

// サーバーごとにtimeout_msずつ待つので、N個なら最大N×timeout_msブロックする。
void lsp_poll_all(lsp_server_data *data,int timeout_ms){
    if(data == NULL){
        return;
    }

    for(size_t i = 0;i < data->lsp_proc_num;i++){
        struct lsp_process *lsp = data->lsp_proc_list[i];
        if(lsp != NULL && lsp->epfd >= 0){
            lsp_poll_events(lsp,timeout_ms);
        }
    }
}
