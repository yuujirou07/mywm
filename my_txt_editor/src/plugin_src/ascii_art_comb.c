#include <string.h>
#include"editor_log.h"
#include"ascii_art_comb.h"

// fileからASCIIアートを読み、画面幅に収まる場合だけascii_dataへ保持する(fileは閉じない)。
void get_ascii_data(struct ascii_data *ascii_data,FILE *file,int screen_width){
        if(ascii_data == NULL || file == NULL)return;
        // 危険: h++がfgets()の成否より先に実行されるため、上限到達後に配列外書き込みになり得る。
        char *ascii_art_w = 0;
        while((ascii_art_w = fgets(ascii_data->ascii_data[ascii_data->h],ascii_data_w_max_,file)) != NULL){
                //もしロゴの幅より画面サイズが小さかったら表示しない
                if((int)strlen(ascii_art_w) > screen_width){
                        memset(ascii_data->ascii_data,'\n',sizeof(ascii_data->ascii_data));
                        return;
                }
                if(ascii_data->h > ascii_data_h_max_){
                        error_log_write("ascii art data overflow");
                        return;
                }
                ascii_data->h++;
        }
        return;
}
