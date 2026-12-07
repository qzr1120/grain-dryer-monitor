#include <stdio.h>
#include <unistd.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <errno.h>
#include <sys/types.h>
#include <string.h>
#include <sys/time.h>
#include <math.h>
#include "tcp_send.h"

#define WIRE_HEADER_SIZE 28
#define WIRE_BODY_SIZE 40
#define WIRE_PACKET_SIZE (WIRE_HEADER_SIZE + WIRE_BODY_SIZE)
#define WIRE_ACK_BODY_SIZE 8
#define WIRE_ACK_PACKET_SIZE (WIRE_HEADER_SIZE + WIRE_ACK_BODY_SIZE)

static int tcp_fd = -1;
static uint8_t tcp_dev_id[4];

static int set_io_timeout(int fd)
{
   struct timeval timeout = {
        .tv_sec = 5,
        .tv_usec = 0
    };

    if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO,
                   &timeout, sizeof(timeout)) != 0) {
        return -1;
    }

    return setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO,
                      &timeout, sizeof(timeout));
}


int tcp_send_init(const TcpServerCfg_t *cfg){
    if(cfg==NULL||cfg->server_ip==NULL||cfg->server_port==0){
        fprintf(stderr, "[tcp] invalid configuration\n");
        return -1;
    }
    if(tcp_fd>=0){
        fprintf(stderr, "[tcp] already initialized\n");
        return -1;
    }
    
    struct sockaddr_in address={0};
    address.sin_family=AF_INET;
    address.sin_port=htons(cfg->server_port);

    /*转换并检查 IPv4 地址*/
     int result = inet_pton(AF_INET, cfg->server_ip,
                           &address.sin_addr);
    if (result != 1) {
        fprintf(stderr, "[tcp] invalid IPv4 address\n");
        return -1;
    }

    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd == -1) {
        perror("[tcp] socket");
        return -1;
    }

     if(set_io_timeout(fd)!=0){
        perror("[tcp] timeout");
        close(fd);
        return -1;
    }



    if (connect(fd, (struct sockaddr *)&address,
                sizeof(address)) == -1) {
        perror("[tcp] connect");
        close(fd);
        return -1;
    }

       
     tcp_fd = fd;
     memcpy(tcp_dev_id, cfg->dev_id, sizeof(tcp_dev_id));

        return 0;

}

int tcp_send_deinit(void){
    if(tcp_fd<0)return 0;
    int fd=tcp_fd;
    tcp_fd=-1;
      if (close(fd) == -1) {
        perror("[tcp] close");
        return -1;
    }

    return 0;
}

int tcp_send_is_online(void)
{
    return tcp_fd >= 0 ? 1 : 0;
}

static void put_u32_be(unsigned char *dst, uint32_t value)
{
    for(int i=0;i<4;i++){
        dst[i]=(unsigned char)(value >> 24);
        value=(value<<8);
    }
  
    
}

static void put_u64_be(unsigned char *dst,uint64_t value){
    for(int i=0;i<8;i++){
        dst[i]=(unsigned char)(value>>56);
        value=(value<<8);
    }
}

static uint32_t get_u32_be(const unsigned char *src){
    uint32_t value=0;
    for(int i=0;i<4;i++){
        value=((value<<8)|(uint32_t)src[i]);
    }
    return value;
}

static void pack_header(unsigned char *dst,const datahead_t *head){
     memcpy(dst, head->type, 4);

     const int *temp[6]={
        &head->index,
        &head->alllen,
        &head->size,
        &head->cmd,
        &head->error,
        &head->check
     };
     for(int i=0;i<6;i++){
        put_u32_be(dst+(i+1)*4,(uint32_t)(*temp[i]));
     }

}
/* dst 至少有 40 字节，dev_id 指向四字节设备 ID */
static void pack_body(unsigned char *dst,const uint8_t *dev_id,
    const data_t *data){
        memcpy(dst,dev_id,4);
        put_u32_be(dst + 4, (uint32_t)data->id);
        put_u64_be(dst + 8, (uint64_t)data->collect_ts);

        const float *temp[6]={
                &data->grain_in_temp,
                &data->grain_in_humi,
                &data->grain_out_temp,
                &data->grain_out_humi,
                &data->env_temp,
                &data->env_humi,
        };
        for(int i=0;i<6;i++){
            uint32_t bits;
            memcpy(&bits, temp[i], sizeof(bits));
            put_u32_be(dst+16+i*4, bits);
        }

    }

static uint8_t calc_packet_check(const unsigned char *packet,
                                 size_t length)
{
    uint8_t check = 0;

    for (size_t i = 0; i < length; i++) {
        if (i >= 24 && i < 28) {
            continue;
        }

        check ^= packet[i];
    }

    return check;
}


static int check_ack_header(const unsigned char *header)
{
    if (memcmp(header, "dat", 4) != 0) {
        return -1;
    }

    uint32_t index  = get_u32_be(header + 4);
    uint32_t alllen = get_u32_be(header + 8);
    uint32_t size   = get_u32_be(header + 12);
    uint32_t cmd    = get_u32_be(header + 16);
    /* 检查这四个字段，不符合上面的约定就返回 -1 */
    if(index!=0||alllen!=WIRE_ACK_BODY_SIZE||size!=WIRE_ACK_BODY_SIZE
        ||cmd!=SENDDATA_ARC)return -1;



    return 0;
}

/* body 已经收齐 WIRE_ACK_BODY_SIZE 字节 */
static int check_ack_body(const unsigned char *body,
                          const uint8_t *dev_id,
                          int expected_id)
{
    if (body == NULL || dev_id == NULL || expected_id <= 0) {
        return -1;
    }

    if (memcmp(body, dev_id, 4) != 0) {
        return -1;
    }

    uint32_t id = get_u32_be(body + 4);

    if (id != (uint32_t)expected_id) {
        return -1;
    }

    return 0;
}


static void pack_upload_packet(unsigned char *packet,
                                const uint8_t *dev_id,
                                const data_t *data)
{
         datahead_t head = {
        .type = {'d', 'a', 't', '\0'},
        .index = 0,
        .alllen = WIRE_BODY_SIZE,
        .size = WIRE_BODY_SIZE,
        .cmd = SENDDATA_CMD,
        .error = 0,
        .check = 0
        };

        pack_header(packet, &head);

         pack_body(packet + WIRE_HEADER_SIZE, dev_id, data);

    uint8_t check = 0;

    for (size_t i = 0; i < WIRE_PACKET_SIZE; i++) {
        if (i >= 24 && i < 28) {
            continue;
        }

        check ^= packet[i];
    }

    put_u32_be(packet + 24, (uint32_t)check);


}

   /*发送组装好的报文。*/
static int send_all(int fd,const void *buffer,size_t length){
    const unsigned char *bytes=buffer;
    size_t sent=0;
    while(sent<length){
        ssize_t n=send(
            fd,
            bytes+sent,
            length-sent,
            MSG_NOSIGNAL
        );
        if(n>0){
            sent+=(size_t)n;
            continue;
        }
        else if(n==-1&&errno==EINTR)continue;
        else return -1;
    }

        return 0;
}

static int recv_all(int fd,void *buffer,ssize_t length){
    char *bytes=buffer;
    ssize_t received=0;
    while(received<length){
        ssize_t n=recv(
                fd,
                bytes+received,
                 length-received,
                 0
        );
        
        if(n>0)received+=(ssize_t)n;
        else if(n==0)return -1;
        else if(n==-1&&errno==EINTR)continue;
        else return -1;
    }

    return 0;
}
    /*等待服务器回答*/
static int wait_uploaded_ack(int fd,const uint8_t *dev_id,
int expected_id){
    
    if (fd < 0 || dev_id == NULL || expected_id <= 0) {
        return -1;
    }

    unsigned char ack[WIRE_ACK_PACKET_SIZE];

    /* 先收报头，检查格式和长度 */
    if (recv_all(fd, ack, WIRE_HEADER_SIZE) != 0) {
        fprintf(stderr, "[tcp] receive ACK header failed\n");
        return -1;
    }

    if (check_ack_header(ack) != 0) {
        fprintf(stderr, "[tcp] invalid ACK header\n");
        return -1;
    }

    /* 再收齐 8 字节数据体 */
    if (recv_all(fd, ack + WIRE_HEADER_SIZE,
                 WIRE_ACK_BODY_SIZE) != 0) {
        fprintf(stderr, "[tcp] receive ACK body failed\n");
        return -1;
    }

    /* 收齐整包之后，才能验证校验值 */
    uint32_t received_check = get_u32_be(ack + 24);
    uint32_t calculated_check =
        calc_packet_check(ack, sizeof(ack));

    if (received_check != calculated_check) {
        fprintf(stderr, "[tcp] ACK checksum mismatch\n");
        return -1;
    }

    if (check_ack_body(ack + WIRE_HEADER_SIZE,
                       dev_id, expected_id) != 0) {
        fprintf(stderr, "[tcp] ACK device or record mismatch\n");
        return -1;
    }

    if (get_u32_be(ack + 20) != 0) {
        fprintf(stderr, "[tcp] server returned failure\n");
        return -1;
    }

    return 0;


}


int tcp_send_upload_one(const data_t *data){
    if(tcp_fd<0||data==NULL||data->id<=0||
        data->collect_ts<=0){
            return -1;
        }


    const float values[6] = {
    data->grain_in_temp,
    data->grain_in_humi,
    data->grain_out_temp,
    data->grain_out_humi,
    data->env_temp,
    data->env_humi
};

    for (int i = 0; i < 6; i++) {
        if (!isfinite(values[i])) {
            return -1;
        }
    }

    unsigned char packet[WIRE_PACKET_SIZE];

    pack_upload_packet(packet,tcp_dev_id,data);
    
    if(send_all(tcp_fd,packet,sizeof(packet))==-1){
        tcp_send_deinit();
        return -1;
    }
    if(wait_uploaded_ack(tcp_fd,tcp_dev_id,data->id)==-1){
        tcp_send_deinit();
        return -1;
    }

    return 0;

}//


