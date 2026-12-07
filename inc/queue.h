#ifndef QUEUE_H
#define QUEUE_H

#include "datahead.h"

#define QUEUE_CAPACITY 3

typedef struct {
    data_t items[QUEUE_CAPACITY];
    unsigned int head;
    unsigned int tail;
    unsigned int count;
} DryerQueue;

/* 成功返回 1；队列满或空时返回 -1。
   调用者保证指针有效；多线程共享使用时，由调用者加锁。 */
int queue_push(DryerQueue *queue, const data_t *data);
int queue_pop(DryerQueue *queue, data_t *out);

#endif
