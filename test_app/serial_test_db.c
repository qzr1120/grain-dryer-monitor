#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <inttypes.h>
#include<pthread.h>
#include <errno.h>
#include <time.h>

#include "datahead.h"
#include "rs485_recv.h"
#include "db_mysql.h"
#include "queue.h"

static int queue_closed = 0;  // 读写它也要持有 queue_lock
static DryerQueue queue = {0};
static pthread_mutex_t queue_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t not_empty = PTHREAD_COND_INITIALIZER;
static pthread_cond_t not_full = PTHREAD_COND_INITIALIZER;
static pthread_t db_pid;
/* 0：正在初始化；1：成功；-1：失败。由 queue_lock 保护 */
static int db_start_state = 0;
static pthread_cond_t db_started = PTHREAD_COND_INITIALIZER;


static int getdata(data_t *data)
{
   pthread_mutex_lock(&queue_lock);
   /* 满了就等空位 */
    while (queue.count == QUEUE_CAPACITY&&!queue_closed) {
        pthread_cond_wait(&not_full, &queue_lock);
    }

    if (queue_closed) {
    pthread_mutex_unlock(&queue_lock);
    return -1;
}

    int pushed = queue_push(&queue, data);

    pthread_cond_signal(&not_empty);
    
    pthread_mutex_unlock(&queue_lock);

    return pushed == 1 ? 0 : -1;
}

static void *db_work(void *arg){

    const DbMysqlCfg_t *cfg = arg;
     int err=db_mysql_init(cfg);

    /* 无论成功还是失败，都通知主线程 */
    pthread_mutex_lock(&queue_lock);

    db_start_state = err == 0 ? 1 : -1;
    pthread_cond_signal(&db_started);

    pthread_mutex_unlock(&queue_lock);

    if(err!=0){
        fprintf(stderr, "[test] init failed\n");
        return NULL;
    }

    printf("[test] database connected\n");

    while(1){

    data_t sample;

        pthread_mutex_lock(&queue_lock);
        while (queue.count == 0&&!queue_closed) {
            /*  等待时，它会自动释放传入的互斥锁，让另一个线程能操作队列。   */
            pthread_cond_wait(&not_empty, &queue_lock);
        }

          if (queue_closed && queue.count == 0) {
                pthread_mutex_unlock(&queue_lock);
                break;
        }

        int popped = queue_pop(&queue, &sample);

        pthread_cond_signal(&not_full);

        pthread_mutex_unlock(&queue_lock);


        /* 已经解锁，再写数据库 */
    if (popped == 1) {
        if (db_mysql_insert_data(&sample) != 0) {
            fprintf(stderr, "[test] insert failed\n");
        }
    }
}
     db_mysql_deinit();
    printf("[test] database closed\n");

    return NULL;
}

int main(int argc,char **argv){

    if (argc != 5) {
    fprintf(stderr, "Usage: %s <device> <baud> <data_bits> <stop_bits>\n",
            argv[0]);
    return EXIT_FAILURE;
}

      DbMysqlCfg_t cfg = {
    .host = "localhost",
    .port = 3306,
    .user = "c_user",
    .passwd = "123456",
    .db_name = "grain_dryer"
};
   
    int err = pthread_create(&db_pid, NULL, db_work, &cfg);
    if (err != 0) {
        fprintf(stderr, "[test] create database thread failed: %d\n", err);
        return EXIT_FAILURE;
        }

    pthread_mutex_lock(&queue_lock);

    while (db_start_state == 0) {
        pthread_cond_wait(&db_started, &queue_lock);
    }

    int start_state = db_start_state;
    pthread_mutex_unlock(&queue_lock);

    if (start_state == -1) {
        pthread_join(db_pid, NULL);
        return EXIT_FAILURE;
    }

/* 到这里数据库已经连接成功，再调用 rs485_init() */



     err = rs485_init(
        argv[1],
        atoi(argv[2]),
        atoi(argv[3]),
        atoi(argv[4]),
        getdata
    );

  if (err != 0) {
    fprintf(stderr, "[test] serial init failed\n");

    pthread_mutex_lock(&queue_lock);

    queue_closed = 1;
    pthread_cond_broadcast(&not_empty);
    pthread_cond_broadcast(&not_full);

    pthread_mutex_unlock(&queue_lock);

    int ret = pthread_join(db_pid, NULL);
    if (ret != 0) {
        fprintf(stderr, "[test] database thread join failed: %d\n", ret);
    }

    return EXIT_FAILURE;
}

   
    int ch;
    while((ch = getchar()) != EOF){

        if (ch == 'q' || ch == 'Q') {
        break;
    }

    
    }

    pthread_mutex_lock(&queue_lock);

    queue_closed = 1;
    pthread_cond_broadcast(&not_empty);
    pthread_cond_broadcast(&not_full);

    pthread_mutex_unlock(&queue_lock);



    int serial_ret = rs485_deinit();
    int join_ret = pthread_join(db_pid, NULL);

    if (serial_ret != 0 || join_ret != 0) {
        fprintf(stderr, "[test] thread cleanup failed\n");
        return EXIT_FAILURE;
    }

    printf("[test] serial closed\n");

    
    return EXIT_SUCCESS;


    
}