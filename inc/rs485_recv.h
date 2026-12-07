//rs485_recv.h
#ifndef RS485_RECV_H
#define RS485_RECV_H

#include "datahead.h"

#ifdef __cplusplus
extern "C" {
#endif

//rs485回调句柄
typedef int (*rs485_handle)(data_t *data); 

// 初始化串口：设备节点如"/dev/ttyUSB0" 启用线程，在线程中读取数据并通过回调返回
//extern int rs485_init(const char *dev_path);
extern int rs485_init(const char *dev_path,int speed,int databit,int stopbit,
    rs485_handle pfun);//改
/* 释放关闭串口 */
extern int rs485_deinit(void);


#ifdef __cplusplus
}
#endif

#endif
