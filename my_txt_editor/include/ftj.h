
#ifndef FTJ_H_
#define FTJ_H_

#include <dirent.h>
#include <limits.h>

struct table;

/* 木が所有する子エントリ。配列や個別要素は利用者が直接freeしない。 */
struct table{
    struct table *c_table;//child data 
    struct dirent s_data;
    char absolute_path[PATH_MAX]; /* NUL終端の絶対パス。 */
    int c_table_num; /* c_tableの要素数。0は空または未読み込み。 */
};

/* 起点の所有ハンドル。s_dataは現実装で初期化されないため参照しない。 */
struct root_node{
    struct dirent s_data;//self data
    struct table *c_table;//child data
    int c_table_num; /* c_tableの要素数。0は空または未読み込み。 */
};  


/* pathのディレクトリ直下を読み込む(子は遅延読込)。close_treeで解放する。
 * 返り値: 所有root_node。失敗ならNULL(空ディレクトリは成功)。 */
struct root_node *create_tree(const char *path);
/* table_entのディレクトリ直下を読み込み、エントリに所有させる。
 * 返り値: 成功・読込済みで0、NULL・空パス・失敗で-1。 */
int load_child_dir(struct table *table_ent);
/* 読み込み済みの子とtreeを再帰的に解放する。NULL可。呼び出し後は使用不可。 */
void close_tree(struct root_node *tree);

#endif
