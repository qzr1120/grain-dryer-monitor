#ifndef TCPWORKER_H
#define TCPWORKER_H

#include <QByteArray>
#include <QObject>

#include "tcp_send.h"

class TcpWorker : public QObject
{
    Q_OBJECT

public:
    explicit TcpWorker(const TcpServerCfg_t &config,
                       QObject *parent = nullptr);

public slots:
    void uploadOne(data_t data);
    void shutdown();
    void reportConnectionState();

signals:
    void uploadConfirmed(int id);
    void uploadFailed(int id);
    void connectionStateReported(bool online);

private:
    QByteArray serverIp;
    TcpServerCfg_t cfg;
};

#endif
