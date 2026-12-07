#ifndef DATAHEAD_H
#define DATAHEAD_H
#include<stdint.h>

typedef struct DATAHEAD{  //传输数据的头结构
    char type[4];   //数据类型  如bmp位图 wav音频 dat数据等
    int index;      //总数据长分n次发送，每次的索引号，从0开始
    int alllen;     //数据总长
    int size;       //本次发送数据长度  每次接收数据长度总和，就是数据总长度
    int cmd;        //上传数据指令 如果不需要则空着
    int error;      //应答数据  正确为0 否则为错误号  
    int check;      //校验码 将所有数据按字节进行异或运算后填入此处，接收数据后将所有数据按字节进行异或运算后比较是否一致、
} datahead_t;
   

typedef struct DATADB{
    int id;         //编号 如果传送数据库数据，可填写，否则可空着
    int64_t collect_ts; //如果传送数据库数据，需填写时间戳，否则可不填写
    float grain_in_temp; //进口温度
    float grain_in_humi; //进口湿度
    float grain_out_temp; //出口温度
    float grain_out_humi; //出口湿度
    float env_temp;       //环境温度
    float env_humi;       //环境湿度
} data_t;

//上传数据指令
#define SENDDATA_CMD 0x0001  //发送数据指令
#define SENDDATA_ARC 0x1001  //发送数据应答



#endif

