#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include "datahead.h"
#include "db_mysql.h"
#include "tcp_send.h"
#include <QThread>
#include "dbworker.h"
#include "tcpworker.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:

    void on_btnMonitor_clicked();

    void on_btnHistory_clicked();

    void on_btnUploaded_clicked();

    void on_btnRefreshPending_clicked();

    void on_btnUploadSelected_clicked();

private:
    Ui::MainWindow *ui;

    QThread dbThread;                // 线程对象
    DbWorker *dbWorker = nullptr;     // 真正执行数据库操作的对象

    QThread tcpThread;
    TcpWorker *tcpWorker = nullptr;
    DataList pendingRecords;//用来保留数据库查出来的原始记录
    int nextHistoryId = 0;

    void updateMonitorData(const data_t &data);//
    void handleNewSample(const data_t &data);
    void loadLatest(void);
    void shutdown(void);


signals:
    void historyQueryRequested(int beforeId);

    void pendingQueryRequested();

    void uploadRequested(data_t data);

    void saveRequested(data_t data);

    void serialSampleReceived(data_t sample);

};
#endif // MAINWINDOW_H
