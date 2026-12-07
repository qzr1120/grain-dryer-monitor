#include "dbworker.h"
#include <mysql/mysql.h>

DbWorker::DbWorker(QObject *parent)
    : QObject(parent)
{
    // 构造时不连接数据库，等进入工作线程再连接
}

void DbWorker::loadLatest()
{
    data_t data={};

    // 初始化当前工作线程使用的 MySQL 线程资源
    if (!threadReady) {
        if (mysql_thread_init() != 0) {
            emit latestLoaded(-2, data);
            return;
        }
        threadReady = true;
    }

    if (!connected) {
        // 填你之前 db_test 使用的数据库配置
        const DbMysqlCfg_t cfg = {
            "127.0.0.1",
            3306,
            "c_user",
            "123456",
            "grain_dryer"
        };

        if (db_mysql_init(&cfg) != 0) {
            emit latestLoaded(-2, data);
            return;
        }

        connected = true;
    }

    int result = db_mysql_query_latest(&data);

    // 将查询结果发送给主界面，不在这里操作 Label
    emit latestLoaded(result, data);
}

void DbWorker::saveSample(data_t data)
{
    if (!connected) {
        emit sampleSaved(-1);
        return;
    }

    int result = db_mysql_insert_data(&data);
    emit sampleSaved(result);

}

void DbWorker::loadHistory(int beforeId){

    DataList records;
    constexpr int pageSize = 20;
    data_t rows[pageSize+1]{};


    int count = db_mysql_query_history(rows, pageSize+1, beforeId);
    if(count<0){
        emit historyLoaded(-1,records,0);
        return;
    }

    int shown = qMin(count, pageSize);
    for (int i = 0; i < shown; ++i) {
        records.append(rows[i]);
    }

    int nextBeforeId = 0;
    if (count > pageSize) {
        nextBeforeId = records.last().id;
    }

    emit historyLoaded(shown, records, nextBeforeId);

}




void DbWorker::loadPending(){
    DataList records;

    if (!connected) {
        emit pendingLoaded(-2, records);
        return;
    }

    constexpr int capacity = 20;
    data_t rows[capacity]{};

    int count = db_mysql_query_not_upload(rows, capacity);

    if (count < 0) {
        emit pendingLoaded(-1, records);
        return;
    }

    records.reserve(count);

    for (int i = 0; i < count; ++i) {
        records.append(rows[i]);
    }

    emit pendingLoaded(count, records);


}

void DbWorker::markUploadConfirmed(int id){
    if (!connected || id <= 0) {
        emit uploadMarkFinished(id, -1);
        return;
    }

    const int result = db_mysql_mark_uploaded(id);
    emit uploadMarkFinished(id, result);


}




void DbWorker::shutdown()
{
    if (connected) {
        db_mysql_deinit();
        connected = false;
    }

    if (threadReady) {
        mysql_thread_end();
        threadReady = false;
    }
}

