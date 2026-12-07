#include<stdio.h>
#include<stdlib.h>
#include<time.h>
#include <inttypes.h>

#include "db_mysql.h"
#include "tcp_send.h"
#define ll long long

int main(void){

      DbMysqlCfg_t cfg = {
    .host = "localhost",
    .port = 3306,
    .user = "c_user",
    .passwd = "123456",
    .db_name = "grain_dryer"
};
    int err=db_mysql_init(&cfg);
    if(err!=0){
        fprintf(stderr, "[test] init failed\n");
        return EXIT_FAILURE;
    }

    printf("database connected\n");

     data_t sample = {//插入数据
    .collect_ts = (int64_t)time(NULL) * 1000,
    .grain_in_temp = 30.5f,
    .grain_in_humi = 70.0f,
    .grain_out_temp = 80.0f,
    .grain_out_humi = 90.0f,
    .env_temp = 12.0f,
    .env_humi = 120.0f
    };

    err=db_mysql_insert_data(&sample);
    if(err!=0){
        fprintf(stderr, "Insert failed\n");
        return EXIT_FAILURE;
    }

    printf("成功插入\n");

    data_t sample = {//插入数据
    .collect_ts = (int64_t)time(NULL) * 1000,
    .grain_in_temp = 30.5f,
    .grain_in_humi = 60.0f,
    .grain_out_temp = 40.0f,
    .grain_out_humi = 45.0f,
    .env_temp = 25.0f,
    .env_humi = 55.0f
    };

    for(int i=0;i<4;i++){

    err=db_mysql_insert_data(&sample);
    if(err!=0){
        fprintf(stderr, "Insert failed\n");
        return EXIT_FAILURE;
    }

    printf("成功插入\n");
    sample.collect_ts+=(int64_t)1;
    sample.env_temp+=(int32_t)1;
    sample.env_humi+=(int32_t)1;
    sample.grain_in_temp+=(int32_t)5;
    sample.grain_in_humi+=(int32_t)5;
    sample.grain_out_humi+=(int32_t)5;
    sample.grain_out_temp+=(int32_t)5;
    }
    


   TcpServerCfg_t cfg = {
        .server_ip = "124.223.190.23",
        .server_port = 9000,
        .dev_id = {0, 0, 0, 1}
    };

    if (tcp_send_init(&cfg) != 0) {
        fprintf(stderr, "[test] connect failed\n");
        return EXIT_FAILURE;
    }

    printf("[test] connected\n");

    data_t sample = {
        .grain_in_temp = 30.5f,
        .grain_in_humi = 60.0f,
        .grain_out_temp = 40.0f,
        .grain_out_humi = 45.0f,
        .env_temp = 25.0f,
        .env_humi = 55.0f
    };

    for (int i = 0; i < 3; ++i) {
        sample.id = 1001 + i;
        sample.collect_ts = (int64_t)time(NULL) * 1000;
        sample.grain_in_temp = 30.5f + i * 0.5f;

        if (tcp_send_upload_one(&sample) != 0) {
            fprintf(stderr, "[test] upload failed, id=%d\n",
                    sample.id);
            tcp_send_deinit();
            return EXIT_FAILURE;
        }

        printf("[test] id=%d ACK OK\n", sample.id);
    }

    if (tcp_send_deinit() != 0) {
        return EXIT_FAILURE;
    }

    printf("[test] disconnected\n");
    return EXIT_SUCCESS;
}
