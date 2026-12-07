#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <errno.h>
#include <limits.h>
#include <mysql/mysql.h>
#include<math.h>

#include "db_mysql.h"

/* 本模块保存连接，后续插入、查询使用它 */
static MYSQL *db_conn = NULL;

int db_mysql_init(const DbMysqlCfg_t *cfg){
    if (cfg == NULL) {
        fprintf(stderr, "[db] configuration is NULL\n");
        return -1;
    }

    if (db_conn != NULL) {
        fprintf(stderr, "[db] already initialized\n");
        return -1;
    }

    MYSQL *conn=mysql_init(NULL);
    if (conn == NULL) {
        fprintf(stderr, "[db] mysql_init failed\n");
        return -1;
    }
    if(mysql_real_connect(conn,cfg->host,cfg->user,cfg->passwd,cfg->db_name,cfg->port,NULL,0)==NULL){
            fprintf(stderr, "[db] connect failed: %s\n",
                mysql_error(conn));

        mysql_close(conn);
        return -1;
    }
     if (mysql_set_character_set(conn, "utf8mb4") != 0) {
        fprintf(stderr, "[db] set charset failed: %s\n",
                mysql_error(conn));

        mysql_close(conn);
        return -1;
    }
    db_conn=conn;
    return 0;


}

int db_mysql_deinit(void){
      if (db_conn != NULL) {
        mysql_close(db_conn);
        db_conn = NULL;
    }

    return 0;
}
int db_mysql_insert_data(const data_t *data){

     if (db_conn == NULL || data == NULL) {
        fprintf(stderr, "[db] connection or data is NULL\n");
        return -1;
    }
    int64_t timestamp=data->collect_ts;
    float values[6]={
        data->grain_in_temp,
        data->grain_in_humi,
        data->grain_out_temp,
        data->grain_out_humi,
        data->env_temp,
        data->env_humi
    };
      if (timestamp <= 0) {
        fprintf(stderr, "[db] invalid timestamp\n");
        return -1;
    }

    for (int i = 0; i < 6; ++i) {
        if (!isfinite(values[i])) {
            fprintf(stderr, "[db] invalid measurement\n");
            return -1;
        }
    }

    const char sql[] =
        "INSERT INTO grain_dryer_data ("
        "collect_ts,"
        "grain_in_temp,grain_in_humi,"
        "grain_out_temp,grain_out_humi,"
        "env_temp,env_humi"
        ") VALUES (?,?,?,?,?,?,?)";

     MYSQL_STMT *stmt = mysql_stmt_init(db_conn);//创建语句对象
    if (stmt == NULL) {
        fprintf(stderr, "[db] statement init failed: %s\n",
                mysql_error(db_conn));
        return -1;
    }
    if(mysql_stmt_prepare(stmt,sql,sizeof(sql)-1)!=0){
        goto failed;
    }

    MYSQL_BIND params[7]={0};

    params[0].buffer_type=MYSQL_TYPE_LONGLONG;
    params[0].buffer=&timestamp;

     /* 后面六个参数：温湿度浮点数 */
    for (int i = 0; i < 6; ++i) {
        params[i + 1].buffer_type = MYSQL_TYPE_FLOAT;
        params[i + 1].buffer = &values[i];
    }

    if (mysql_stmt_bind_param(stmt, params) != 0) {
        goto failed;
    }

    if (mysql_stmt_execute(stmt) != 0) {
        goto failed;
    }

    mysql_stmt_close(stmt);
    return 0;

failed:
    fprintf(stderr, "[db] insert failed: %s\n",
            mysql_stmt_error(stmt));


            
    mysql_stmt_close(stmt);
    return -1;
    
    
    
}


static int row_to_data(MYSQL_ROW row, data_t *out)
{
    if (row == NULL || out == NULL) {
        return -1;
    }

    data_t parsed = {0};
    char *end;

    for (int i = 0; i < 8; ++i) {
        if (row[i] == NULL) {
            return -1;
        }
    }

    errno = 0;
    long id = strtol(row[0], &end, 10);

    if (end == row[0] || *end != '\0' ||
        errno == ERANGE || id <= 0 || id > INT_MAX) {
        return -1;
    }

    parsed.id = (int)id;

    errno = 0;
    long long timestamp = strtoll(row[1], &end, 10);

    if (end == row[1] || *end != '\0' ||
        errno == ERANGE ||
        timestamp <= 0 || timestamp > INT64_MAX) {
        return -1;
    }

    parsed.collect_ts = (int64_t)timestamp;

    float *fields[6] = {
        &parsed.grain_in_temp,
        &parsed.grain_in_humi,
        &parsed.grain_out_temp,
        &parsed.grain_out_humi,
        &parsed.env_temp,
        &parsed.env_humi
    };

    for (int i = 0; i < 6; ++i) {
        const char *text = row[i + 2];

        errno = 0;
        float value = strtof(text, &end);

        if (end == text || *end != '\0' ||
            errno == ERANGE || !isfinite(value)) {
            return -1;
        }

        *fields[i] = value;
    }

    *out = parsed;
    return 0;
}

int db_mysql_query_latest(data_t *out_data){

    const char sql[] =
    "SELECT id,collect_ts,"
    "grain_in_temp,grain_in_humi,"
    "grain_out_temp,grain_out_humi,"
    "env_temp,env_humi "
    "FROM grain_dryer_data "
    "ORDER BY id DESC LIMIT 1";

    if (db_conn == NULL || out_data == NULL) {
    fprintf(stderr, "[db] connection or output is NULL\n");
    return -1;
    }

    if (mysql_query(db_conn, sql) != 0) {
    fprintf(stderr, "[db] query failed: %s\n",
            mysql_error(db_conn));
    return -1;
 }

    MYSQL_RES *result = mysql_store_result(db_conn);
    if (result == NULL) {
        fprintf(stderr, "[db] get result failed: %s\n",
            mysql_error(db_conn));
        return -1;
    }
    if (mysql_num_rows(result) == 0) {
        mysql_free_result(result);
        return 1;
    }
    MYSQL_ROW row = mysql_fetch_row(result);

    if (row == NULL) {
        fprintf(stderr, "[db] expected record is missing\n");
        mysql_free_result(result);
        return -1;
    }

   int err=row_to_data(row,out_data);

   if(err!=0){
        fprintf(stderr, "row_data_failed\n");
        mysql_free_result(result);
        return -1;
   }

    mysql_free_result(result);
    return 0;



}

int db_mysql_query_not_upload(data_t *out_arr, int max_cnt){

     if (db_conn == NULL || out_arr == NULL || max_cnt <= 0) {
        fprintf(stderr, "[db] invalid query arguments\n");
        return -1;
    }

    char sql[512];

    int length = snprintf(
        sql, sizeof(sql),
        "SELECT id,collect_ts,"
        "grain_in_temp,grain_in_humi,"
        "grain_out_temp,grain_out_humi,"
        "env_temp,env_humi "
        "FROM grain_dryer_data "
        "WHERE is_uploaded=0 "
        "ORDER BY id ASC LIMIT %d",
        max_cnt);

    if (length < 0 || (size_t)length >= sizeof(sql)) {
        fprintf(stderr, "[db] query text too long\n");
        return -1;
    }

     if (mysql_query(db_conn, sql) != 0) {
        fprintf(stderr, "[db] query failed: %s\n",
                mysql_error(db_conn));
        return -1;
    }

    MYSQL_RES *result = mysql_store_result(db_conn);
    if (result == NULL) {
        fprintf(stderr, "[db] get result failed: %s\n",
                mysql_error(db_conn));
        return -1;
    }

    int count=0;
    while(count<max_cnt){
        MYSQL_ROW row=mysql_fetch_row(result);
        if(row==NULL)break;

        if (row_to_data(row, &out_arr[count]) != 0) {
            fprintf(stderr, "[db] invalid stored record\n");
            mysql_free_result(result);
            return -1;
        }

        count++;
    }



    mysql_free_result(result);

    return count;


}

int db_mysql_query_history(data_t *out_arr, int max_cnt, int before_id){

    if (db_conn == NULL || out_arr == NULL || max_cnt <= 0 || before_id < 0) {
    return -1;}

    char sql[512];

    int length = snprintf(
    sql, sizeof(sql),
    "SELECT id,collect_ts,"
    "grain_in_temp,grain_in_humi,"
    "grain_out_temp,grain_out_humi,"
    "env_temp,env_humi "
    "FROM grain_dryer_data "
    "WHERE (%d = 0 OR id < %d) "
    "ORDER BY id DESC LIMIT %d",
    before_id, before_id, max_cnt);    

    if (length < 0 || (size_t)length >= sizeof(sql)) {
        fprintf(stderr, "[db] query text too long\n");
        return -1;
    }

     if (mysql_query(db_conn, sql) != 0) {
        fprintf(stderr, "[db] query failed: %s\n",
                mysql_error(db_conn));
        return -1;
    }

    MYSQL_RES *result = mysql_store_result(db_conn);
    if (result == NULL) {
        fprintf(stderr, "[db] get result failed: %s\n",
                mysql_error(db_conn));
        return -1;
    }

    int count=0;
    while(count<max_cnt){
        MYSQL_ROW row=mysql_fetch_row(result);
        if(row==NULL)break;

        if (row_to_data(row, &out_arr[count]) != 0) {
            fprintf(stderr, "[db] invalid stored record\n");
            mysql_free_result(result);
            return -1;
        }

        count++;
    }



    mysql_free_result(result);

    return count;


}



int db_mysql_mark_uploaded(int id){
     if (db_conn == NULL || id <= 0) {
        fprintf(stderr, "[db] invalid connection or record id\n");
        return -1;
    }

    const char sql[] =
    "UPDATE grain_dryer_data "
    "SET is_uploaded=1 "
    "WHERE id=? AND is_uploaded=0";

         /*创建语句对象 */
    MYSQL_STMT *stmt=mysql_stmt_init(db_conn);
    if (stmt == NULL) {
        fprintf(stderr, "[db] statement init failed: %s\n",
                mysql_error(db_conn));
        return -1;
    }
    /*这一步让数据库准备好 SQL，还没有执行更新。*/
    if(mysql_stmt_prepare(stmt,sql,sizeof(sql)-1)!=0){
           goto failed;
    }
    /*描述参数的类型和位置
    param：参数是整数，实际值请到 &id 这个地址读取
    */
    MYSQL_BIND param={0};
    param.buffer_type=MYSQL_TYPE_LONG;
    param.buffer=&id;
    /*将参数对应到 ?*/
    if(mysql_stmt_bind_param(stmt,&param)!=0){
        goto failed;
    }

    /*真正执行更新*/
    if (mysql_stmt_execute(stmt) != 0) {
        goto failed;
    }

    /*检查实际修改条数*/
    my_ulonglong changed = mysql_stmt_affected_rows(stmt);

    if (changed == (my_ulonglong)-1) {
        goto failed;
    }

    mysql_stmt_close(stmt);

    return changed == 1 ? 0 : 1;

failed:

    fprintf(stderr, "[db] mark uploaded failed: %s\n",
            mysql_stmt_error(stmt));

    mysql_stmt_close(stmt);
    return -1;

}//