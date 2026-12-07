//fb_display.h
#ifndef FB_DISPLAY_H
#define FB_DISPLAY_H

#include "datahead.h"

#ifdef __cplusplus
extern "C" {
#endif

//初始化设备
extern int  fb_init(char *dev);
//关闭设备
extern void fb_destroy(void);
//清空屏幕，并显示指定颜色
extern void fb_clean(int bg_color);
//绘制文字
extern void fb_drawtext(int x,int y,char *text,int space,int color);
//填充背景图
extern void fb_drawbmp(char * filename);
//显示数据  net_status：0网络断，1网络正常
extern int fb_refresh_ui(const data_t *data, uint8_t net_status);


#ifdef __cplusplus
}
#endif

#endif


/*
| 参数                | 含义           | 写程序时的用途 |
| `vinfo.xres、yres` | 可见画面的宽、高 | 判断坐标是否在屏幕范围内 |
| `vinfo.bits_per_pixel` | 每个像素占多少位 | 判断像素格式和存储大小 |
| `finfo.line_length` | 每行实际占多少字节 | 找到下一行从哪里开始 |
| `finfo.smem_len` | 显存区域的总字节数 | 确定映射长度、检查访问范围 |
| `vinfo.red、green、blue` | 颜色通道的位布局 | 判断怎样写入正确的颜色 |



*/

