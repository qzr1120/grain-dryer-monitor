#include<stdio.h>
#include<stdlib.h>
#include "db_mysql.h"
#include<time.h>
#include <inttypes.h>
#define ll long long
int main(int argc,char **argv){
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

    printf("[test] database connected\n");
    

    data_t sample = {//插入数据
    .collect_ts = (int64_t)time(NULL) * 1000,
    .grain_in_temp = 30.5f,
    .grain_in_humi = 60.0f,
    .grain_out_temp = 40.0f,
    .grain_out_humi = 45.0f,
    .env_temp = 25.0f,
    .env_humi = 55.0f
    };

    // err=db_mysql_insert_data(&sample);
    // if(err!=0){
    //     fprintf(stderr, "Insert failed\n");
    //     return EXIT_FAILURE;
    // }

    // printf("成功插入\n");



    // data_t last_data={0};//查找最近的一条数据
    // err=db_mysql_query_latest(&last_data);
    // if(err!=0){
    //      printf("%s\n", err == 1 ? "没有采集记录" : "查询失败");
    //     db_mysql_deinit();
    //     return err == 1 ? EXIT_SUCCESS : EXIT_FAILURE;
    // }

    // printf("%d %" PRId64 " %.1f %.1f %.1f %.1f %.1f %.1f\n",last_data.id,last_data.collect_ts,
    //     last_data.grain_in_temp,last_data.grain_in_humi,
    //     last_data.grain_out_temp,last_data.grain_out_humi,
    //     last_data.env_temp,last_data.env_humi
    // );

    data_t out_arr[3]={0};
    int size=db_mysql_query_not_upload(out_arr,3);
    if(size<0){
        fprintf(stderr, "not_upload failed\n");
        db_mysql_deinit();
         return EXIT_FAILURE;
    }
    if(size==0){
         printf("[test] no pending records\n");
    }
    for(int i=0;i<size;i++){
        data_t temp=out_arr[i];
         printf("%d %" PRId64 " %.1f %.1f %.1f %.1f %.1f %.1f\n",temp.id,temp.collect_ts,
        temp.grain_in_temp,temp.grain_in_humi,
        temp.grain_out_temp,temp.grain_out_humi,
        temp.env_temp,temp.env_humi
      );
    }

    if (size > 0) {
    int target_id = out_arr[0].id;

    int ret = db_mysql_mark_uploaded(target_id);
    printf("[test] mark id=%d, result=%d\n", target_id, ret);

    if (ret == -1) {
        db_mysql_deinit();
        return EXIT_FAILURE;
    }

    ret = db_mysql_mark_uploaded(target_id);
    printf("[test] mark again id=%d, result=%d\n",
           target_id, ret);

    if (ret == -1) {
        db_mysql_deinit();
        return EXIT_FAILURE;
    }
}
    size=db_mysql_query_not_upload(out_arr,3);
    
    if(size<0){
        fprintf(stderr, "not_upload failed\n");
        db_mysql_deinit();
         return EXIT_FAILURE;
    }
    if(size==0){
         printf("[test] no pending records\n");
    }



    db_mysql_deinit();
    printf("[test] database closed\n");
    return EXIT_SUCCESS;

}
