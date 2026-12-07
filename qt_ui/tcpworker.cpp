#include "tcpworker.h"

TcpWorker::TcpWorker(const TcpServerCfg_t &config, QObject *parent)
    : QObject(parent),
    serverIp(config.server_ip),
    cfg(config)
{
    cfg.server_ip = serverIp.constData();
}

void TcpWorker::reportConnectionState()
{
    emit connectionStateReported(tcp_send_is_online() == 1);
}


void TcpWorker::uploadOne(data_t data)
{
    if (tcp_send_is_online() == 0) {

        if (tcp_send_init(&cfg) != 0) {   // 尝试连接，但失败了
            emit connectionStateReported(false);
            emit uploadFailed(data.id);
            return;
        }

    }
    reportConnectionState();  // 新增：通知首页，当前 TCP 已连接

    if (tcp_send_upload_one(&data) != 0) {
        reportConnectionState();       // ② 上传失败后，重新读取实际连接状态
        emit uploadFailed(data.id);
        return;
    }

    emit uploadConfirmed(data.id);
}

void TcpWorker::shutdown()
{


    tcp_send_deinit();
}
