#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <pthread.h>
#include <termios.h>
#include <limits.h>
#include <math.h>
#include <time.h>

#include "rs485_recv.h"

static rs485_handle rs485_callback = NULL;
static int rs485_fd = -1;
static pthread_t rs485_pid;

static int rs485_stop_requested = 0;
static pthread_mutex_t rs485_state_lock = PTHREAD_MUTEX_INITIALIZER;

static int parse_sample(const char *line, data_t *out){
     if (line == NULL || out == NULL) {
        return -1;
    }

    /* 先存到临时结构体，整条数据都正确后再交给调用者 */
    data_t parsed = {0};

    const char *cursor = line;
    char *end;

    /* 第一步：跳过开头的 sample= */
    if (strncmp(cursor, "sample=", 7) != 0) {
        return -1;
    }
    cursor += 7;

    /* 采集序号必须以数字开头，拒绝负号、空值等 */
    if (*cursor < '0' || *cursor > '9') {
        return -1;
    }

    errno = 0;
    unsigned long sequence = strtoul(cursor, &end, 10);

    if (end == cursor ||
        errno == ERANGE ||
        sequence > UINT_MAX) {
        return -1;
    }

    /*
     * end 指向数字后面的第一个字符，此时应该是逗号。
     * 采集序号不是数据库主键，因此不赋给 parsed.id。
     */
    cursor = end;

    /* 两个数组顺序一一对应：字段名称 → 结构体成员地址 */
    const char *labels[6] = {
        ",in_t=",
        ",in_h=",
        ",out_t=",
        ",out_h=",
        ",env_t=",
        ",env_h="
    };

    float *fields[6] = {
        &parsed.grain_in_temp,
        &parsed.grain_in_humi,
        &parsed.grain_out_temp,
        &parsed.grain_out_humi,
        &parsed.env_temp,
        &parsed.env_humi
    };

    for (int i = 0; i < 6; ++i) {
        size_t label_length = strlen(labels[i]);

        /* 确认字段名正确，再移动到数值的开头 */
        if (strncmp(cursor, labels[i], label_length) != 0) {
            return -1;
        }
        cursor += label_length;

        errno = 0;
        float value = strtof(cursor, &end);

        /*
         * 没读到数字、数值超出范围、出现 NaN 或无穷大，
         * 都判定为无效数据。
         */
        if (end == cursor ||
            errno == ERANGE ||
            !isfinite(value)) {
            return -1;
        }

        /* 下标 1、3、5 对应湿度，要求在 0～100% 之间 */
        if ((i == 1 || i == 3 || i == 5) &&
            (value < 0.0f || value > 100.0f)) {
            return -1;
        }

        /* 通过指针，把数值存入对应的结构体成员 */
        *fields[i] = value;

        /* 下一轮从当前数字后面的字段名继续解析 */
        cursor = end;
    }

    /* 兼容 Windows 的 \r\n：接收循环已去掉 \n */
    if (*cursor == '\r') {
        ++cursor;
    }

    /* 最后一个数值后面不能再有其他内容 */
    if (*cursor != '\0') {
        return -1;
    }

    /* 当前协议没有时间字段，使用 Linux 收到整帧的时间 */
    time_t now = time(NULL);
    if (now == (time_t)-1 || now <= 0) {
        return -1;
    }

    parsed.collect_ts = (int64_t)now * 1000;

    /* 全部检查通过后，才将完整结果交给调用者 */
    *out = parsed;
    return 0;

}

static void *rs485_run(void *arg){
    char buf[256];
    char line[256];
    size_t used = 0;
    int discarding = 0;
    ssize_t size;

    printf("-----come in\n");

while(1){
        memset(buf,0,256);

        pthread_mutex_lock(&rs485_state_lock);
        int stopping = rs485_stop_requested;
        pthread_mutex_unlock(&rs485_state_lock);

    if (stopping) {
        break;
    }
    size = read(rs485_fd, buf, sizeof(buf));

    if (size < 0) {
        if (errno == EINTR) {
            continue;
        }

        perror("[rs485] read");
        break;
    }

    if (size == 0) {
        continue;  /* 当前配置下可能是读取超时，保留半帧 */
    }

    for (ssize_t i = 0; i < size; ++i) {
        char ch = buf[i];

        if (discarding) {
            if (ch == '\n') {
                discarding = 0;
            }
            continue;
         }

        if (ch == '\n') {
             size_t frame_length = used;
            line[used] = '\0';

        /* 把你现有的 data_t sample、解析和回调代码放这里 */
            used = 0;
            data_t sample={0};

             /* 忽略空行：单独的 LF，或者单独的 CRLF */
        if (frame_length == 0 ||(frame_length == 1 && line[0] == '\r')) {
                    continue;
                }

            if(parse_sample(line,&sample)!=0){
                 fprintf(stderr, "[rs485] invalid frame: %s\n", line);

             /* 丢弃这一条错误消息，继续接收后面的消息 */
                continue;
            }
            if(rs485_callback!=NULL){
              int ret = rs485_callback(&sample);

            if (ret != 0) {
                fprintf(stderr, "[rs485] callback failed\n");
            }
        }
             
             continue;
    }

        if (used < sizeof(line) - 1) {
            line[used++] = ch;
        } 
        else {
        fprintf(stderr, "[rs485] frame too long, discarded\n");
        used = 0;
        discarding = 1;
        }
    }
        

   }
   
   printf("[rs485] receive thread stopped\n");
    
   return NULL;

}

int rs485_init(const char *dev_path,int speed,int databit,int stopbit,
    rs485_handle pfun){

        if (rs485_fd>=0) return 0;

        rs485_fd=open(dev_path,O_RDWR|O_NOCTTY);
        if(rs485_fd<0){
             printf("err:open serial %s\n",strerror(errno));
            return -1;
        }

        struct termios m={0};
            //设置串口参数
        int err=tcgetattr(rs485_fd,&m);
        if(err!=0){
             printf("err:tcgetattr %s\n",strerror(errno));
            close(rs485_fd);
            rs485_fd=-1;
            return -1;
        }

        cfmakeraw(&m);

        m.c_cflag &= ~CSIZE;
        m.c_cflag &= ~CRTSCTS;
        m.c_iflag &= ~(IXON | IXOFF | IXANY);

        switch(speed){
                case 4800: speed=B4800; break;
                case 9600: speed=B9600; break;
                case 19200: speed=B19200; break;
                case 38400: speed=B38400; break;
                case 115200: speed=B115200; break;
        }

        //设置波特率
        cfsetspeed(&m,speed);

        //设置数据位
        switch(databit){
            case 5:  m.c_cflag |=CS5; break;
            case 6:  m.c_cflag |=CS6; break;
            case 7:  m.c_cflag |=CS7; break;
            default:  m.c_cflag |=CS8; break;
    }

        //设置停止位
   if (stopbit==2) m.c_cflag|=CSTOPB;
   else m.c_cflag &=~CSTOPB;
   //校验位
   char parity='N';
   if(parity=='N') m.c_iflag &=~INPCK;
   else m.c_iflag |=INPCK;
   switch(parity){
   case 'N': m.c_cflag &=~PARENB;  //无校验
             break;
   case 'O': m.c_cflag |=PARENB;
             m.c_cflag |=PARODD;   //奇校验
             break;
   case 'E': m.c_cflag |=PARENB;
             m.c_cflag &=~PARODD;  //偶校验
   }  
   //使能
   m.c_cflag |=CLOCAL |CREAD;

   //设置特殊控制字符
   m.c_cc[VTIME]=2;
   m.c_cc[VMIN]=0;
    //清空终端未完成的输入
   tcflush(rs485_fd,TCIFLUSH);

   tcsetattr(rs485_fd,TCSANOW,&m);

   rs485_callback=pfun;

    pthread_mutex_lock(&rs485_state_lock);
    rs485_stop_requested = 0;
    pthread_mutex_unlock(&rs485_state_lock);

   err = pthread_create(&rs485_pid, NULL, rs485_run, NULL);

    if (err != 0) {
        fprintf(stderr, "[rs485] create failed: %s\n", strerror(err));
        close(rs485_fd);
        rs485_fd = -1;
        rs485_callback = NULL;
        return -1;
    }

    return 0;


}

int rs485_deinit(void){
   if (rs485_fd < 0) {
        return 0;
    }

    /* 先通知接收线程：该退出了 */
    pthread_mutex_lock(&rs485_state_lock);
    rs485_stop_requested = 1;
    pthread_mutex_unlock(&rs485_state_lock);

    /* 等线程真正结束，再关闭它使用的串口 */
    int ret = pthread_join(rs485_pid, NULL);
    if (ret != 0) {
        fprintf(stderr, "[rs485] join failed: %s\n",
                strerror(ret));
        return -1;
    }

    ret = close(rs485_fd);
    if (ret == -1) {
        perror("[rs485] close");
    }

    rs485_fd = -1;
    rs485_callback = NULL;

    return ret;  /* close 成功返回 0，失败返回 -1 */
}//
