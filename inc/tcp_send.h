//tcp_send.h

#ifndef TCP_SEND_H
#define TCP_SEND_H

#include<stdint.h>

#include "datahead.h"

#ifdef __cplusplus
extern "C" {
#endif

/* TCP服务端配置 */
typedef struct
{
    const char *server_ip;  //服务器ip
    uint16_t server_port;   //服务器端口叼
    uint8_t dev_id[4];      //设备ID4字节
}TcpServerCfg_t;

/* 初始化tcp模块，建立连接 */
extern int tcp_send_init(const TcpServerCfg_t *cfg);

/* 断开释放socket */
extern int tcp_send_deinit(void);

/* 判断当前TCP是否在线  返回1在线 0断线*/
extern int tcp_send_is_online(void);

/* 将一条data_t组装自定义报文，发送给云端  
  短连接: 则该函数中建立连接->发送数据->等待应答->断开连接
  长连接：该函数判断是否在线->发送数据->等待应答
*/
extern int tcp_send_upload_one(const data_t *data);


#ifdef __cplusplus
  }
#endif

#endif