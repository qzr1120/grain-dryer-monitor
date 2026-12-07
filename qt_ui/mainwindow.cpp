#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QDebug>
#include <QTableWidgetItem>
#include <QAbstractItemView>
#include <QStringList>

#include <QDateTime>
#include <QShortcut>

#include "local_config.h"
extern "C" {
#include "rs485_recv.h"

}

// 放在 onSerialSample 上面
static MainWindow *serialWindow = nullptr;

static int onSerialSample(data_t *data)
{
    if (data == nullptr||serialWindow==nullptr) {
        return -1;
    }

    emit serialWindow->serialSampleReceived(*data);

    return 0;
}


MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{

    ui->setupUi(this);

//db线程   数据库请求与界面反馈
    qRegisterMetaType<data_t>("data_t");

    dbWorker=new DbWorker;

    // 线程退出后，释放 new 出来的工作对象
    connect(&dbThread, &QThread::finished,
            dbWorker, &QObject::deleteLater);


    dbWorker->moveToThread(&dbThread);

    connect(&dbThread,&QThread::started,dbWorker,&DbWorker::loadLatest);


     //  Load_last_data
    // 查询结果回到主线程，更新界面
    connect(dbWorker, &DbWorker::latestLoaded,
            this,
            [this](int result, data_t data) {
                if (result == 0) {
                    updateMonitorData(data);

                    ui->lblCollectStatus->setText(
                        "采集状态：历史数据");

                    // 时间戳单位还未确认，先显示原值
                    ui->lblCollectTime->setText(
                        QString("采集时间戳：%1")
                            .arg(static_cast<qlonglong>(data.collect_ts)));

                    qInfo() << "[db] latest record id =" << data.id;
                } else if (result == 1) {
                    ui->lblCollectStatus->setText(
                        "采集状态：暂无历史数据");

                    qInfo() << "[db] table is empty";
                } else {
                    ui->lblCollectStatus->setText(
                        "采集状态：等待实时数据");

                    qWarning() << "[db] load failed, result =" << result;
                }
            },
            Qt::QueuedConnection);

    //    Insert_Data
    // 主窗口发出保存请求，数据库线程执行 saveSample()
    connect(this, &MainWindow::saveRequested,
            dbWorker, &DbWorker::saveSample,
            Qt::QueuedConnection);

    // 数据库线程保存完，把结果发回主窗口
    connect(dbWorker, &DbWorker::sampleSaved,
            this, [](int result) {
                if (result == 0) {
                    qInfo() << "[db] 新采集数据已保存";
                } else {
                    qWarning() << "[db] 新采集数据保存失败";
                }
            },
            Qt::QueuedConnection);



    qRegisterMetaType<DataList>("DataList");

    // 配置表格 上传界面
    ui->tablePending->setColumnCount(8);
    ui->tablePending->setHorizontalHeaderLabels(
        QStringList{
            "编号", "采集时间戳",
            "入口温度", "入口湿度",
            "出口温度", "出口湿度",
            "环境温度", "环境湿度"
        });

    // 表格用于查看，禁止直接编辑数据库数据
    ui->tablePending->setEditTriggers(
        QAbstractItemView::NoEditTriggers);

    ui->tablePending->setSelectionBehavior(
        QAbstractItemView::SelectRows);

    ui->tablePending->setSelectionMode(
        QAbstractItemView::SingleSelection);

    // 主线程发请求，数据库线程执行查询
    connect(this, &MainWindow::pendingQueryRequested,
            dbWorker, &DbWorker::loadPending,
            Qt::QueuedConnection);

    // 数据库线程返回列表，主线程填表
    connect(dbWorker, &DbWorker::pendingLoaded,
            this,
            [this](int result, DataList records) {
                if (result < 0) {
                    ui->tablePending->setRowCount(0);
                    ui->lblUploadSummary->setText(
                        "待上传记录：查询失败");
                    return;
                }

                pendingRecords = records;  // 保存原始数据，上传按钮按编号从这里找
                ui->tablePending->setRowCount(records.size());

                for (int row = 0; row < records.size(); ++row) {
                    const data_t &data = records.at(row);

                    const QStringList cells{
                        QString::number(data.id),

                        QString::number(
                            static_cast<qlonglong>(data.collect_ts)),

                        QString::number(data.grain_in_temp, 'f', 1),
                        QString::number(data.grain_in_humi, 'f', 1),
                        QString::number(data.grain_out_temp, 'f', 1),
                        QString::number(data.grain_out_humi, 'f', 1),
                        QString::number(data.env_temp, 'f', 1),
                        QString::number(data.env_humi, 'f', 1)
                    };

                    for (int col = 0; col < cells.size(); ++col) {
                        ui->tablePending->setItem(
                            row, col,
                            new QTableWidgetItem(cells.at(col)));
                    }
                }

                ui->lblUploadSummary->setText(
                    QString("本次显示 %1 条待上传记录（最多20条）")
                        .arg(result));

                ui->tablePending->resizeColumnsToContents();
            },
            Qt::QueuedConnection);




// 配置表格 历史界面

    ui->tableHistory->setColumnCount(8);
    ui->tableHistory->setHorizontalHeaderLabels(QStringList{
        "编号", "采集时间戳",
        "入口温度", "入口湿度",
        "出口温度", "出口湿度",
        "环境温度", "环境湿度"
    });
    ui->tableHistory->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->tableHistory->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->btnHistoryNext->setEnabled(false);  // 接好翻页后再启用


    connect(this, &MainWindow::historyQueryRequested,
            dbWorker, &DbWorker::loadHistory,
            Qt::QueuedConnection);

    connect(dbWorker, &DbWorker::historyLoaded,
            this, [this](int count, const DataList &records,int nextBeforeId) {

               nextHistoryId = nextBeforeId;
               ui->btnHistoryNext->setEnabled(nextHistoryId > 0);

                auto *table = ui->tableHistory;

                if (count < 0) {
                    table->setRowCount(0);
                    ui->lblHistorySummary->setText("历史记录查询失败");
                    return;
                }

                table->setRowCount(records.size());

                // 在这里放入第 3 步的填表循环

                for (int row = 0; row < records.size(); ++row) {
                    const data_t &data = records.at(row);

                    const QStringList cells{
                        QString::number(data.id),

                        QString::number(
                            static_cast<qlonglong>(data.collect_ts)),

                        QString::number(data.grain_in_temp, 'f', 1),
                        QString::number(data.grain_in_humi, 'f', 1),
                        QString::number(data.grain_out_temp, 'f', 1),
                        QString::number(data.grain_out_humi, 'f', 1),
                        QString::number(data.env_temp, 'f', 1),
                        QString::number(data.env_humi, 'f', 1)
                    };

                    for (int col = 0; col < cells.size(); ++col) {

                            table->setItem(
                            row, col,
                            new QTableWidgetItem(cells.at(col)));

                    }
                }

                ui->lblHistorySummary->setText(
                    QString("历史记录 · 本页 %1 条").arg(count));
                table->resizeColumnsToContents();
            },
            Qt::QueuedConnection);


    connect(ui->btnHistoryLatest, &QPushButton::clicked,
            this, [this]() {
                emit historyQueryRequested(0);
            });

    connect(ui->btnHistoryNext, &QPushButton::clicked,
            this, [this]() {
                if (nextHistoryId <= 0) {
                    return;
                }

                ui->btnHistoryNext->setEnabled(false);  // 等本次结果回来再允许点击
                emit historyQueryRequested(nextHistoryId);
            });

    dbThread.start();



//Tcp线程

    const TcpServerCfg_t config = {
        "DRYER_SERVER_IP",
        9000,
        {0,0,0,1}  // 填与服务器约定的 4 字节设备 ID
    };

    tcpWorker=new TcpWorker(config);
    tcpWorker->moveToThread(&tcpThread);

    connect(&tcpThread, &QThread::finished,
            tcpWorker, &QObject::deleteLater);


    connect(this,&MainWindow::uploadRequested,tcpWorker,&TcpWorker::uploadOne,Qt::QueuedConnection);

    connect(tcpWorker, &TcpWorker::uploadConfirmed,dbWorker, &DbWorker::markUploadConfirmed,Qt::QueuedConnection);

    connect(dbWorker, &DbWorker::uploadMarkFinished,
            this, [this](int id, int result) {

                ui->btnUploadSelected->setEnabled(true);

                if (result < 0) {
                    ui->lblUploadStatus->setText(QString("编号 %1 服务器已确认，本地状态更新失败").arg(id));
                    qWarning() << "[db] 更新上传状态失败，编号：" << id;
                    return;
                }

                if (result == 0) {
                    ui->lblUploadStatus->setText(QString("编号 %1 上传成功").arg(id));
                    qInfo() << "[db] 已标记为上传成功，编号：" << id;

                } else {
                    ui->lblUploadStatus->setText(QString("编号 %1 服务器已确认，本地记录未变更").arg(id));
                    qInfo() << "[db] 没有记录被修改，编号：" << id;
                }

                pendingRecords.clear();
                ui->tablePending->setRowCount(0);

                emit pendingQueryRequested();

            }, Qt::QueuedConnection);


    connect(tcpWorker, &TcpWorker::uploadFailed,
            this, [this](int id) {
                qWarning() << "[tcp] 上传失败，编号：" << id;
                ui->btnUploadSelected->setEnabled(true);
                ui->lblUploadStatus->setText(
                    QString("编号 %1 未收到上传确认，可重试").arg(id));
            }, Qt::QueuedConnection);

    // 主线程收到状态，更新首页并打印日志
    connect(tcpWorker, &TcpWorker::connectionStateReported,
            this, [this](bool online) {
                const QString state = online ? QStringLiteral("已连接")
                                             : QStringLiteral("未连接");

                ui->lblNetStatus->setText(QStringLiteral("服务器连接：") + state);
                qInfo().noquote() << "[tcp] 服务器连接：" << state;
            },
            Qt::QueuedConnection);

    // TCP 线程启动时，先报告一次初始状态
    connect(&tcpThread, &QThread::started,
            tcpWorker, &TcpWorker::reportConnectionState);

    tcpThread.start();


//串口接收线程 → 主线程更新界面

    connect(this, &MainWindow::serialSampleReceived,
            this, &MainWindow::handleNewSample,
            Qt::QueuedConnection);

    serialWindow = this;

    if (rs485_init("/dev/ttyS0", 115200, 8, 1, onSerialSample) == 0) {
        qInfo() << "[rs485] 虚拟串口已打开";
    } else {
        qWarning() << "[rs485] 虚拟串口打开失败";
    }


}





MainWindow::~MainWindow()
{

    rs485_deinit();
    serialWindow = nullptr;  // 此后不会再有串口回调使用窗口

    if (tcpThread.isRunning()) {
        QMetaObject::invokeMethod(
            tcpWorker, "shutdown", Qt::BlockingQueuedConnection);//调用线程shutdown释放线程里的资源
        tcpThread.quit();
        tcpThread.wait();
    }


    if (dbThread.isRunning()) {
        // 等工作线程执行完当前任务，并在该线程中关闭连接
        QMetaObject::invokeMethod(
            dbWorker,
            "shutdown",
            Qt::BlockingQueuedConnection);//调用线程shutdown释放线程里的资源

        dbThread.quit();
        dbThread.wait();
    }



    delete ui;
}


void MainWindow::on_btnMonitor_clicked()
{
    ui->stackedWidget->setCurrentIndex(0);
}


void MainWindow::on_btnHistory_clicked()
{
    ui->stackedWidget->setCurrentIndex(1);
    emit historyQueryRequested(0);
}





void MainWindow::on_btnUploaded_clicked()
{
      ui->stackedWidget->setCurrentIndex(2);

      emit pendingQueryRequested();
}


void MainWindow::updateMonitorData(const data_t &data)
{
    ui->lblInTemp->setText(
        QString::number(data.grain_in_temp, 'f', 1) + " ℃");

    ui->lblInHumi->setText(
        QString::number(data.grain_in_humi, 'f', 1) + " %");


    ui->lblOutTemp->setText(
        QString::number(data.grain_out_temp, 'f', 1) + " ℃");

    ui->lblOutHumi->setText(
        QString::number(data.grain_out_humi, 'f', 1) + " %");

    ui->lblEnvTemp->setText(
        QString::number(data.env_temp,'f',1) + " ℃");

    ui->lblEnvHumi->setText(
        QString::number(data.env_humi,'f',1) + " %");

}


void MainWindow::handleNewSample(const data_t &data)
{
    // 用已有的显示函数更新六个温湿度数值
    updateMonitorData(data);

    ui->lblCollectStatus->setText(QStringLiteral("采集状态：实时数据"));
    ui->lblCollectTime->setText(
        QStringLiteral("采集时间戳：%1").arg(data.collect_ts));

    // 通知数据库线程保存刚收到的这一条
    emit saveRequested(data);
}




void MainWindow::on_btnRefreshPending_clicked()
{
    emit pendingQueryRequested();
}


void MainWindow::on_btnUploadSelected_clicked()
{
    const int row = ui->tablePending->currentRow();
    if (row < 0) {
        qInfo() << "请先选择一条待上传记录";
        return;
    }

    const auto *idItem = ui->tablePending->item(row, 0);
    if (!idItem) {
        return;
    }

    const int id = idItem->text().toInt();
    for (const data_t &data : pendingRecords) {
        if (data.id == id) {
            ui->btnUploadSelected->setEnabled(false);
            ui->lblUploadStatus->setText(QString("编号 %1 正在上传…").arg(data.id));
            emit uploadRequested(data);
            return;
        }
    }

    qInfo() << "请刷新待上传列表后再试";
}

