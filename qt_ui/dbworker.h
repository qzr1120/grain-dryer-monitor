#ifndef DBWORKER_H
#define DBWORKER_H

#include<QVector>
#include <QObject>
#include <QMetaType>
#include "db_mysql.h"
#include "local_config.h"
#include "datahead.h"

// 允许 data_t 通过跨线程信号传递
Q_DECLARE_METATYPE(data_t)
// 多条采集记录组成的列表
using DataList = QVector<data_t>;
Q_DECLARE_METATYPE(DataList)

class DbWorker : public QObject
{
    Q_OBJECT

public:
    explicit DbWorker(QObject *parent = nullptr);

public slots:
    void loadLatest();  // 在数据库线程中查询
    void shutdown();    // 在数据库线程中释放连接
    void loadPending();// 在数据库线程中执行查询
    void markUploadConfirmed(int id);//在数据库线程中标记TCP上传服务器
    void saveSample(data_t data);
    void loadHistory(int beforeId);

signals:
    // result：0查到，1空表，-1查询失败，-2初始化失败
    void latestLoaded(int result, data_t data);
    // result >= 0：记录条数；负数：失败
    void pendingLoaded(int result, DataList records);
    void uploadMarkFinished(int id, int result);
    void sampleSaved(int result);
    void historyLoaded(int count, DataList records,int nextBeforeId);

private:
    bool threadReady = false;
    bool connected = false;
};

#endif
