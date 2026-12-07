#include <stdio.h>
#include <unistd.h>
#include "fb_display.h"

int main(void)
{
    /* Fixed examples for text rendering, not live sensor data. */
    char title[] = "粮食烘干监测";

    char line1[] = "入口温度:25.6℃";
    char line2[] = "出口温度:45.0℃";
    char line3[] = "环境温度:-12.3℃";

    char line4[]= "入口湿度:43.1%";
    char line5[] = "出口湿度:27.6%";
    char line6[] = "环境湿度:46.1%";

    char status[] = "连接状态:正常";
    char time_text[] = "采集时间:2026-10-27 18:49:05";

    const int gap = 2;
    const int title_width = 6 * 32 + 5 * gap;
    const int title_x = (800 - title_width) / 2;

    if (fb_init("/dev/fb0") != 0) {
        return 1;
    }

    fb_clean(0x08101A);
    


    /* 第一行：入口温度、入口湿度 */
    fb_drawtext(48,  104, line1, gap, 0x70D8E8);
    fb_drawtext(432, 104, line4, gap, 0x70D8E8);

    /* 第二行：出口温度、出口湿度 */
    fb_drawtext(48,  168, line2, gap, 0x70D8E8);
    fb_drawtext(432, 168, line5, gap, 0x70D8E8);

    /* 第三行：环境温度、环境湿度 */
    fb_drawtext(48,  232, line3, gap, 0x70D8E8);
    fb_drawtext(432, 232, line6, gap, 0x70D8E8);


    puts("[test] inspect Chinese, numbers, symbols and spacing on the LCD");
    sleep(5);
    fb_destroy();
    return 0;
}
