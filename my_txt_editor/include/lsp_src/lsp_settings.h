#ifndef LSP_SETTINGS_H_
#define LSP_SETTINGS_H_

#include <stdbool.h>
#include <stddef.h>
#include "lsp_communication.h"

struct editor_state;
struct editor_input_context;

// 設定でLSPを使う指定になっていれば0、それ以外は1。stateがNULLでないこと。
int is_lsp_enabled(struct editor_state *state);

// root_pathをルートにlanguageの言語サーバーを起動し、initializeを送る。
// 返り値: 所有するlsp_process、失敗時NULL(epoll登録失敗時はepfd=-1で返す)。
struct lsp_process *lsp_run(const char *root_path,const char *language);

// lsp_server_dataを空の状態にする。
void lsp_server_data_init(lsp_server_data *data);
// procをdataの末尾へ追加し所有権を移す。返り値: 成功0、失敗-1(procは移らない)。
int lsp_server_data_add(lsp_server_data *data,struct lsp_process *proc);
// dataが持つ全サーバーを閉じて解放し、空の状態に戻す。
void lsp_server_data_destroy(lsp_server_data *data);

// ctxで使う言語サーバー(現在は先頭)を返す。未起動ならNULL。借用なので解放しない。
struct lsp_process *lsp_get_active(struct editor_input_context *ctx);
// epollで監視できる言語サーバーが1つでもあれば0、無ければ1。
int is_lsp_running(struct editor_input_context *ctx);
// 監視中の全サーバーをtimeout_msずつ待ち、受信メッセージを処理する。
void lsp_poll_all(lsp_server_data *data,int timeout_ms);

#endif
