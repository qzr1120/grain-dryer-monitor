#include <stdio.h>
#include "queue.h"

int queue_push(DryerQueue *queue,const data_t *data){
        if(queue->count>=QUEUE_CAPACITY)return -1;
        queue->items[queue->tail]=*data;
        queue->tail=(queue->tail+1)%QUEUE_CAPACITY;
        queue->count+=1;
        return 1;
}

int queue_pop(DryerQueue *queue, data_t *out){
        if(queue->count==0)return -1;
        *out=queue->items[queue->head];
        queue->head=(queue->head+1)%QUEUE_CAPACITY;
        queue->count--;
        return 1;
}

