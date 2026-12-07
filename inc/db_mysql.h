//db_mysql.h

#ifndef DB_MYSQL_H

#define DB_MYSQL_H

#include "datahead.h"
#include <stdint.h>
#ifdef __cplusplus


extern "C" {
#endif

/* 数据库连接配置参数 */
typedef struct
{
    const char *host;   //网络地址
    uint16_t port;      //端口号
    const char *user;   //用户名
    const char *passwd; //密码
    const char *db_name;//数据库名
}DbMysqlCfg_t;

/* 初始化连接MySQL */
extern int db_mysql_init(const DbMysqlCfg_t *cfg);

/* 断开释放连接 */
extern int db_mysql_deinit(void);


/* 插入一条烘干采集数据到本地库 */
extern int db_mysql_insert_data(const data_t *data);

/////////////////////////////////////////////////////////////
/* 更新记录为【已上传云端】，根据id，定位记录*/
extern int db_mysql_mark_uploaded(int id);
/* 查询所有未上传记录 is_uploaded=0，输出数组，返回有效条数 */
/* out_arr：输出数据数组，max_cnt：数组最大容量 */
extern int db_mysql_query_not_upload(data_t *out_arr, int max_cnt);

/* 按编号从大到小查询历史记录。before_id 传 0 表示从最新记录开始。 */
extern int db_mysql_query_history(data_t *out_arr, int max_cnt, int before_id);

/* 查询最近一条采集数据 */
extern int db_mysql_query_latest(data_t *out_data);

#ifdef __cplusplus
}

#endif

#endif /* DB_MYSQL_H */
