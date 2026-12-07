#include <stdio.h>
#include <stdlib.h>
#include <inttypes.h>

#include "rs485_recv.h"

/* 由串口接收线程调用：先只打印，验证数据是否正确 */
static int getdata(data_t *data)
{
    if (data == NULL) {
        return -1;
    }

    printf(
        "[sample] id=%d ts=%" PRId64
        " in_t=%.1f in_h=%.1f"
        " out_t=%.1f out_h=%.1f"
        " env_t=%.1f env_h=%.1f\n",
        data->id, data->collect_ts,
        data->grain_in_temp, data->grain_in_humi,
        data->grain_out_temp, data->grain_out_humi,
        data->env_temp, data->env_humi
    );

    return 0;  /* 告诉串口模块：回调处理成功 */
}

int main(int argc, char **argv)
{
    /* 程序名 + 设备节点 + 波特率 + 数据位 + 停止位 */
    if (argc != 5) {
        fprintf(stderr,
                "Usage: %s <device> <baud> <data_bits> <stop_bits>\n",
                argv[0]);
        return EXIT_FAILURE;
    }

    int err = rs485_init(
        argv[1],
        atoi(argv[2]),
        atoi(argv[3]),
        atoi(argv[4]),
        getdata
    );

    if (err != 0) {
        fprintf(stderr, "[test] serial init failed\n");
        return EXIT_FAILURE;
    }

    printf("[test] serial started; enter q then Enter to quit\n");

    /*
     * getchar() 等待键盘输入时，接收线程仍然运行。
     * 这里不会像原来的空 while(1) 那样持续空转。
     */
    int ch;
    while ((ch = getchar()) != EOF) {
        if (ch == 'q' || ch == 'Q') {
            break;
        }
    }

    /* 使用咱们模块实际提供的释放接口 */
    if (rs485_deinit() != 0) {
        fprintf(stderr, "[test] serial deinit failed\n");
        return EXIT_FAILURE;
    }

    printf("[test] serial closed\n");
    return EXIT_SUCCESS;
}