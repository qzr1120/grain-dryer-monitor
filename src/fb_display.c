#include<stdio.h>
#include<stdlib.h>
#include <linux/fb.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <sys/mman.h>
#include<sys/ioctl.h>
#include <unistd.h>
#include<errno.h>
#include <string.h>
#include <limits.h>
#include "fb_font_project32.h"
#include "fb_display.h"

static int fb_fd = -1;
static unsigned char *fb_mem = NULL;
static size_t fb_map_size = 0;
static size_t screen_width,screen_height,bits_per_pixel;

//static size_t screensize;

static struct fb_fix_screeninfo finfo;
static struct fb_var_screeninfo vinfo;

static const uint8_t glyph_0[16] = {
    0x00, 0x00, 0x3C, 0x66,
    0x66, 0x6E, 0x76, 0x66,
    0x66, 0x66, 0x66, 0x3C,
    0x00, 0x00, 0x00, 0x00
};

int fb_init(char *dev){

    /* 检查设备路径 */
    if (dev == NULL || dev[0] == '\0') {
        fprintf(stderr, "fb_init: invalid device path\n");
        return -1;
    }

/* 避免覆盖已经打开的设备和已有映射 */
    if (fb_fd >= 0 || fb_mem != NULL) {
        fprintf(stderr, "fb_init: already initialized\n");
        return -1;
    }

    fb_fd = open(dev, O_RDWR);
    if (fb_fd < 0) {
        perror(dev);
        return -1;
    }

    	// 2.获取设备固定参数
	if (ioctl(fb_fd, FBIOGET_FSCREENINFO, &finfo) < 0)
    {
        close(fb_fd);
        fb_fd=-1;
        fprintf(stderr, "ioctl FBIOGET_FSCREENINFO err \r\n");
        return -1;
    }

    // 3.1 获取可变显示参数
    if (ioctl(fb_fd, FBIOGET_VSCREENINFO, &vinfo) < 0)
    {
        close(fb_fd);
        fb_fd=-1;
        fprintf(stderr, "ioctl FBIOGET_VSCREENINFO err \r\n");
        return -1;
    }

    screen_width = vinfo.xres;
    screen_height = vinfo.yres;
    bits_per_pixel = vinfo.bits_per_pixel;

   // screensize = screen_width * screen_height * bits_per_pixel / 8;

   fb_map_size=finfo.smem_len;

   if (fb_map_size == 0) {
    fprintf(stderr, "fb_init: framebuffer memory size is zero\n");
    close(fb_fd);
    fb_fd = -1;
    return -1;
    }

    fb_mem=mmap(NULL,fb_map_size,PROT_READ|PROT_WRITE,MAP_SHARED,fb_fd,0);

    if (fb_mem == MAP_FAILED)
    {
        perror("mmap failed");
        close(fb_fd);
         fb_fd = -1;
         fb_mem = NULL;
        fb_map_size = 0;
        return -1;
    }

    printf("FB init success: %zu x %zu, %zu bpp\n",
           screen_width, screen_height, bits_per_pixel);

    return 0;

}

void fb_destroy(void){
    /* 先解除显存映射 */
    if (fb_mem != NULL) {
        if (munmap(fb_mem, fb_map_size) < 0) {
            perror("munmap");
            return;  /* 失败时保留地址和长度，便于再次尝试释放 */
        }

        fb_mem = NULL;
    }

    fb_map_size = 0;

    /* 再关闭设备 */
    if (fb_fd >= 0) {
        if (close(fb_fd) < 0) {
            perror("close framebuffer");
        }

        fb_fd = -1;
    }

    screen_width = 0;
    screen_height = 0;
    bits_per_pixel = 0;
}

static int fb_put_pixel(int x, int y, uint32_t rgb){

    if(fb_fd<0||fb_mem==NULL){
        return -1;
    }

   if (x < 0 || y < 0 ||
    (size_t)x >= screen_width ||
    (size_t)y >= screen_height) {
    return -1;
    }

    /*
    像素格式	每像素大小	当前写法的问题
    16 位 RGB565	2 字节	写第三个字节会碰到下一个像素
    
    */

    size_t bytes_per_pixel=2;//bits_per_pixel/8;

    uint64_t row = (uint64_t)y + vinfo.yoffset;
    uint64_t col = (uint64_t)x + vinfo.xoffset;

    if (finfo.line_length < bytes_per_pixel ||
        col > (finfo.line_length - bytes_per_pixel) / bytes_per_pixel) {
        return -1;
    }

    uint64_t col_byte = col * bytes_per_pixel;

    if (fb_map_size < col_byte + bytes_per_pixel ||
        row > (fb_map_size - col_byte - bytes_per_pixel) /
          finfo.line_length) {
                return -1;
    }

    uint32_t red   = (rgb >> 16) & 0xFFu;
    uint32_t green = (rgb >> 8)  & 0xFFu;
    uint32_t blue  = rgb        & 0xFFu;

    uint16_t pixel =
    (uint16_t)(((red >> 3) << 11) |
               ((green >> 2) << 5) |
               (blue >> 3));

    size_t index1 = (size_t)(row * finfo.line_length + col_byte);
    fb_mem[index1]     = (uint8_t)(pixel & 0xFFu);
    fb_mem[index1 + 1] = (uint8_t)((pixel >> 8) & 0xFFu);

    return 0;

}


void fb_clean(int bg_color){
    if(fb_mem==NULL){
        return;
    }

  for(int y=0;y<(int)screen_height;y++){
    for(int x=0;x<(int)screen_width;x++){

        if (fb_put_pixel(x, y, (uint32_t)bg_color) != 0) {
                return;
            }
    }
    
  }

}
/* 屏幕部分填满颜色  */
int fb_fill_rect(int x, int y, int w, int h, uint32_t rgb){

    for(int i=x;i<x+w;i++){
        for(int j=y;j<y+h;j++){

              if (fb_put_pixel(i, j, rgb) != 0) {
                return -1;
            }

        }
    }

    return 0;

}

static uint16_t read_le16(const unsigned char *buf)
{
    return (uint16_t)(
        (uint32_t)buf[0] |
        ((uint32_t)buf[1] << 8)
    );
}

static uint32_t read_le32(const unsigned char *buf)
{
    return (uint32_t)buf[0] |
           ((uint32_t)buf[1] << 8) |
           ((uint32_t)buf[2] << 16) |
           ((uint32_t)buf[3] << 24);
}

void fb_drawbmp(char *filename){
    
    const int draw_x = 100;
    const int draw_y = 80;

    if(fb_fd<0||fb_mem==NULL||filename==NULL||filename[0]=='\0'){
        return;
    }
    int bmp_fd=open(filename,O_RDONLY);
    if (bmp_fd < 0) {
    perror("open BMP");
    return;
}

    unsigned char bmp_header[54];


    size_t received = 0;

while (received < sizeof bmp_header) {
    ssize_t n = read(
        bmp_fd,
        bmp_header + received,
        sizeof bmp_header - received
    );

    if (n > 0) {
        received += (size_t)n;
    } else if (n == 0) {
        fprintf(stderr, "BMP header is incomplete\n");
        close(bmp_fd);
        return;
    } else {
        if (errno == EINTR) {
            continue;  /* 被信号打断，重试 */
        }

        perror("read BMP header");
        close(bmp_fd);
        return;
    }
}

    if (bmp_header[0] != 'B' || bmp_header[1] != 'M') {
        fprintf(stderr, "not a BMP file\n");
        close(bmp_fd);
        return;
    }

    printf("BMP header read successfully: %s\n", filename);
    // close(bmp_fd);

    /* 先确认信息头包含咱们要读取的基础字段 */
    uint32_t dib_size = read_le32(&bmp_header[14]);

    if (dib_size < 40) {
        fprintf(stderr, "unsupported BMP information header\n");
        close(bmp_fd);
        return;
}

    /* 从对应位置解析字段 */
    uint32_t data_offset = read_le32(&bmp_header[10]);
    int32_t bmp_width    = (int32_t)read_le32(&bmp_header[18]);
    int32_t bmp_height   = (int32_t)read_le32(&bmp_header[22]);
    uint16_t bmp_bit_count = read_le16(&bmp_header[28]);

    printf("BMP: width=%ld, height=%ld, bpp=%u, offset=%lu\n",
           (long)bmp_width,
           (long)bmp_height,
           (unsigned)bmp_bit_count,
           (unsigned long)data_offset);

    uint16_t bmp_planes = read_le16(&bmp_header[26]);
    uint32_t bmp_compression = read_le32(&bmp_header[30]);

    if (bmp_planes != 1 ||
        bmp_bit_count != 24 ||
        bmp_compression != 0) {

        fprintf(stderr, "only uncompressed 24-bit BMP is supported\n");
        close(bmp_fd);
        return;
    }

    if (bmp_width <= 0 || bmp_height <= 0 ||
    (size_t)draw_x >= screen_width ||
    (size_t)draw_y >= screen_height ||
    (size_t)bmp_width > screen_width - (size_t)draw_x ||
    (size_t)bmp_height > screen_height - (size_t)draw_y) {
    fprintf(stderr, "BMP does not fit at this position\n");
    close(bmp_fd);
    return;
}

/* 像素数据不能指向文件头、信息头内部 */
    if ((uint64_t)data_offset < 14u + (uint64_t)dib_size) {
        fprintf(stderr, "invalid BMP pixel offset\n");
        close(bmp_fd);
        return;
    }

     size_t line_bytes =
    ((size_t)bmp_width * 3u + 3u) / 4u * 4u;

    size_t bmp_data_size =
        line_bytes * (size_t)bmp_height;

     unsigned char *bmp_data = calloc(1, bmp_data_size);

    if (bmp_data == NULL)
    {
        printf("calloc bmp_data failed\n");
        close(bmp_fd);
        return;
    }

    if (lseek(bmp_fd, data_offset, SEEK_SET) < 0)
    {
        perror("lseek bmp data failed");
        free(bmp_data);
        close(bmp_fd);
        return;
    }

   received = 0;

while (received < bmp_data_size) {
    ssize_t n = read(
        bmp_fd,
        bmp_data + received,
        bmp_data_size - received
    );

    if (n > 0) {
        received += (size_t)n;
        continue;
    }

    if (n < 0 && errno == EINTR) {
        continue;
    }

    if (n == 0) {
        fprintf(stderr, "BMP pixel data is incomplete\n");
    } else {
        perror("read BMP pixel data");
    }

    free(bmp_data);
    close(bmp_fd);
    return;
}

    printf("read bmp data success\n");

    for (int y = 0; y < (int)bmp_height; y++){

        for (int x = 0; x < (int)bmp_width; x++){
        int bmp_y = bmp_height - 1 - y;
        size_t index = (size_t)bmp_y * line_bytes + (size_t)x * 3;

        unsigned char b = bmp_data[index + 0];
        unsigned char g = bmp_data[index + 1];
        unsigned char r = bmp_data[index + 2];

        unsigned int color = (r << 16) | (g << 8) | b;

       if (fb_put_pixel(draw_x+x, draw_y+y, color) != 0) {
        fprintf(stderr, "draw BMP pixel failed\n");
        free(bmp_data);
        close(bmp_fd);
        return;
}
    }
}

    free(bmp_data);
    bmp_data = NULL;

    close(bmp_fd);

}

/* Find one complete supported character at the beginning of text. */
static const FbProjectFontGlyph *fb_find_glyph(const char *text)
{
    for (size_t i = 0; i < FB_PROJECT_FONT_COUNT; i++) {
        const FbProjectFontGlyph *glyph = &fb_project_font[i];
        if (glyph->utf8_bytes == 0 || glyph->utf8_bytes > 3 ||
            glyph->width == 0 || glyph->height == 0) {
            continue;
        }
        size_t row_bytes = ((size_t)glyph->width + 7u) / 8u;
        if (row_bytes * glyph->height > sizeof glyph->bitmap) {
            continue;
        }

        if (strncmp(text, glyph->utf8, glyph->utf8_bytes) == 0) {
            return glyph;
        }
    }
    return NULL;
}

/* 处理一个字符Draw one glyph. Zero bits preserve the background. */
static int fb_draw_glyph(int x, int y,
                         const FbProjectFontGlyph *glyph,
                         uint32_t rgb)
{
    if (fb_fd < 0 || fb_mem == NULL || glyph == NULL ||
        glyph->width == 0 || glyph->height == 0) {
        return -1;
    }

    int64_t right = (int64_t)x + glyph->width;
    int64_t bottom = (int64_t)y + glyph->height;

    if (x < 0 || y < 0 ||
        right > (int64_t)screen_width ||
        bottom > (int64_t)screen_height ||
        right > INT_MAX || bottom > INT_MAX) {
        return -1;
    }

    size_t row_bytes = ((size_t)glyph->width + 7u) / 8u;
    if (row_bytes * glyph->height > sizeof glyph->bitmap) {
        return -1;
    }

    for (int row = 0; row < glyph->height; row++) {
        for (int col = 0; col < glyph->width; col++) {
            size_t index =
                (size_t)row * row_bytes + (size_t)col / 8u;
            uint8_t mask = (uint8_t)(0x80u >> (col % 8));

            if ((glyph->bitmap[index] & mask) != 0) {
                if (fb_put_pixel(x + col, y + row, rgb) != 0) {
                    return -1;
                }
            }
        }
    }
    return 0;
}


/* space means extra blank pixels BETWEEN characters. */
void fb_drawtext(int x, int y, char *text, int space, int color)
{
    /* 检查显示模块、字符串和坐标是否有效 */
    if (fb_fd < 0 || fb_mem == NULL || text == NULL ||
        x < 0 || y < 0 || space < 0 || text[0] == '\0') {
        return;
    }

    /* p 指向当前准备处理的字符，最开始指向 text 的开头 */
    const char *p = text;

    /* 累计整串文字需要占用多少像素宽度 */
    int64_t total_width = 0;

    /* 从起点 x 到屏幕右边，还剩多少像素 */
    int64_t available_width = (int64_t)screen_width - x;

    /*
     * 第一遍：检查整串文字。
     * 当前字节不是字符串结束标记，就继续处理。
     */
    while (*p != '\0') {

        /* 根据 p 指向的内容，查找当前字符的字模 */
        const FbProjectFontGlyph *glyph = fb_find_glyph(p);

        if (glyph == NULL) {
            fprintf(stderr, "[fb] character not in project font\n");
            return;
        }

        /*
         * p == text：正在处理第一个字符。
         * p != text：已经不是第一个字符，需要加上字符间距。
         *
         * 例如三个字：字 + 间距 + 字 + 间距 + 字
         */
        if (p != text) {
            total_width += (int64_t)space;
        }

        /* 再加上当前字符自身的像素宽度 */
        total_width += glyph->width;

        /* 检查整串文字是否超出屏幕或坐标整数的范围 */
        if (total_width > available_width ||
            (int64_t)x + total_width > INT_MAX ||
            (int64_t)y + glyph->height > (int64_t)screen_height ||
            (int64_t)y + glyph->height > INT_MAX) {
            fprintf(stderr, "[fb] text does not fit on screen\n");
            return;
        }

        /*
         * 跳过当前字符，指向下一个字符。
         *
         * 当前字库：
         * 数字等 ASCII 字符占 1 字节；
         * 所选中文和 ℃ 占 3 字节。
         */
        p += glyph->utf8_bytes;
    }

    /* cursor_x 表示当前字符应该画在屏幕的哪个横坐标 */
    int64_t cursor_x = x;

    /*
     * 第一遍循环结束时，p 已经指向字符串末尾。
     * 所以重新让 p 指向开头，准备第二遍遍历。
     */
    p = text;

    /* 第二遍：真正逐字绘制 */
    while (*p != '\0') {

        /* 找到当前字符的字模 */
        const FbProjectFontGlyph *glyph = fb_find_glyph(p);

        if (glyph == NULL) {
            return;
        }

        /* 在当前横坐标 cursor_x、纵坐标 y 处画这个字 */
        if (fb_draw_glyph((int)cursor_x, y, glyph,
                          (uint32_t)color) != 0) {
            fprintf(stderr, "[fb] draw glyph failed\n");
            return;
        }

        /* 字符串读取位置移到下一个字符 */
        p += glyph->utf8_bytes;

        /* 后面还有字符，才计算下一个字符的绘制横坐标 */
        if (*p != '\0') {
            cursor_x += (int64_t)glyph->width + space;
        }
    }
}


int fb_refresh_ui(const data_t *data,uint8_t net_status){
    if (fb_fd < 0 || fb_mem == NULL||data==NULL||net_status>1){

        return -1;
    }
    char line1[256] = "入口温度:";
    char line2[256] = "出口温度:";
    char line3[256] = "环境温度:";
    char line4[256] = "入口湿度:";
    char line5[256] = "出口湿度:";
    char line6[256] = "环境湿度:";


    int n = snprintf(
    line1,
    sizeof line1,
    "入口温度:%.1f℃",
    data->grain_in_temp);

    if (n < 0 || (size_t)n >= sizeof line1) {
        return -1;
    }

    n = snprintf(
    line2,
    sizeof line2,
    "出口温度:%.1f℃",
    data->grain_out_temp);

    if (n < 0 || (size_t)n >= sizeof line2) {
        return -1;
    }

      n= snprintf(
        line3,
        sizeof line3,
        "环境温度:%.1f℃",
        data->env_temp);

    if (n < 0 || (size_t)n >= sizeof line3) {
        return -1;
    }

      n = snprintf(
    line4,
    sizeof line4,
    "入口湿度:%.1f%%",
    data->grain_in_humi);

    if (n < 0 || (size_t)n >= sizeof line4) {
        return -1;
    }

    n = snprintf(
    line5,
    sizeof line5,
    "出口湿度:%.1f%%",
    data->grain_out_humi);

    if (n < 0 || (size_t)n >= sizeof line5) {
        return -1;
    }

      n= snprintf(
        line6,
        sizeof line6,
        "环境湿度:%.1f%%",
        data->env_humi);

    if (n < 0 || (size_t)n >= sizeof line6) {
        return -1;
    }

    /* 背景色应与主函数 fb_clean() 使用的颜色一致 */
    const uint32_t bg_color = 0x08101A;

    if (fb_fill_rect(48, 104, 360, 32, bg_color) != 0 ||
        fb_fill_rect(48, 168, 360, 32, bg_color) != 0 ||
        fb_fill_rect(48, 232, 360, 32, bg_color) != 0) {

        return -1;
    }

     if (fb_fill_rect(432, 104, 336, 32, bg_color) != 0 ||
        fb_fill_rect(432, 168, 336, 32, bg_color) != 0 ||
        fb_fill_rect(432, 232, 336, 32, bg_color) != 0) {

        return -1;
    }

       /* 第一行：入口温度、入口湿度 */
    fb_drawtext(48,  104, line1, 2, 0x70D8E8);
    fb_drawtext(432, 104, line4,2, 0x70D8E8);

    /* 第二行：出口温度、出口湿度 */
    fb_drawtext(48,  168, line2,2, 0x70D8E8);
    fb_drawtext(432, 168, line5,2, 0x70D8E8);

    /* 第三行：环境温度、环境湿度 */
    fb_drawtext(48,  232, line3,2, 0x70D8E8);
    fb_drawtext(432, 232, line6,2, 0x70D8E8);



    
    if (fb_fill_rect(48, 296, 360, 32, bg_color) != 0) {
        return -1;
    }

    if (net_status == 1) {
     fb_drawtext(48, 296, "连接状态:正常", 2, 0x8CE28C);
} else {
    fb_drawtext(48, 296, "连接状态:断开", 2, 0xFF7070);
}


    return 0;

}//