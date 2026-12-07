# 粮食烘干塔温湿度监测系统

本项目用于查看粮食烘干塔入口、出口和环境三处的温湿度。Linux 采集端从串口读取六个测量值，在 Qt 界面显示并保存到 MySQL。操作员可以翻阅历史记录，手动选择一条待上传记录发给 TCP 服务器。服务器返回确认应答后，程序按记录编号更新本地上传状态。

**验证进度**：Ubuntu 桌面端已通过虚拟串口完成采集、入库、历史分页、手动上传及失败后重试的联调。i.MX6ULL 开发板的 800 × 480 LCD 已单独验证 framebuffer 清屏、矩形、BMP 和文字显示。Qt 整体应用的 ARM 部署和真实 RS485 传感器联调是后续工作。

## 操作界面

| 页面 | 可以做什么 |
| --- | --- |
| 实时检测 | 启动时加载最近一条历史记录。收到新的串口帧后，更新三组温湿度、采集时间和采集状态，并显示 TCP 服务器连接状态。 |
| 历史记录 | 按数据库编号倒序查看已保存的样本。“查最新”回到第一页，“下一页”从当前页最后一条编号向前查询。 |
| 上传记录 | 刷新待上传列表，选中一行手动上传。页面显示这条记录的上传结果。成功的记录从待上传列表移除，仍可在历史页查看。 |

## 数据如何流转

1. C 串口模块通过 POSIX 线程持续接收字节，按换行符分帧，将有效数据解析为 `data_t`。
2. Qt 主线程通过队列连接收到样本副本，更新界面，并把保存请求交给数据库工作线程 `DbWorker`。
3. `DbWorker` 调用 MySQL C 接口写入一条记录。数据库分配的 `id` 用于后续查询、上传和应答匹配。
4. 点击“上传选中”后，TCP 工作线程 `TcpWorker` 按需建立或复用连接，发送一条记录并等待 ACK。校验设备 ID、记录 ID、校验码及应答状态成功后，数据库线程把该条记录标记为已上传。连接失败或未获成功确认的记录保留在待上传列表中，可手动重试。

首页的服务器连接状态在连接尝试、上传等通信操作时更新。服务器在空闲时断开，客户端可能要等到下一次收发才会发现。

## 目录

```text
inc/                  C 模块头文件、数据结构与协议定义
src/                  串口接收、MySQL、TCP 上传、framebuffer 显示等模块
test_app/             C 模块的独立测试和联调入口
qt_ui/                Qt Widgets 桌面应用
  qt_ui.pro           qmake 工程文件
  mainwindow.ui       实时检测、历史记录和上传记录页面
  dryer_art/          页面插图和 Qt 资源文件
Makefile              C 工程构建入口
```

## 在 Ubuntu 桌面运行

联调环境为 Ubuntu 24.04 x86_64、Qt 5.15.13 Widgets、qmake 和 MySQL。构建需要 C/C++ 编译器、make、Qt 开发文件、MySQL 客户端开发库以及工程使用的 `mysql_config`。运行时需要可访问的 MySQL 服务。联调上传还需启动与项目报文格式匹配的 TCP 服务端。

1. **准备本机配置。** 在仓库根目录创建 `inc/local_config.h`，按下方格式填写真实地址。TCP 端口和四字节设备 ID 须与接收端约定一致。MySQL 主机、端口、用户名、密码和库名按本机环境配置。若工程将数据库密码等配置也放在此头文件中，按源码引用的宏名补齐。本地配置文件由 `.gitignore` 排除。
2. **准备数据表。** 在配置指定的数据库中建立 `grain_dryer_data`。模块使用自增主键 `id`、毫秒时间戳 `collect_ts`、六个测量字段，以及默认值为 0 的上传标记 `is_uploaded`。新环境可使用下列最小表结构。
3. **配置串口。** 将 `rs485_init()` 的设备路径设为实际串口节点。桌面联调使用一对虚拟串口，一端接入 Ubuntu，另一端由串口助手发送。当前联调参数为 115200、8 数据位、无校验、1 停止位。

`inc/local_config.h` 的地址配置示例使用回环地址。请将 `DRYER_SERVER_IP` 改为部署的 TCP 服务器 IPv4 地址，并按 MySQL 的连接方式设置 `DB_IP`。

```c
#pragma once

#define DRYER_SERVER_IP "127.0.0.1"
#define DB_IP           "localhost"
```

新环境可在目标数据库中执行以下 SQL 建表。

```sql
CREATE TABLE IF NOT EXISTS grain_dryer_data (
    id INT NOT NULL AUTO_INCREMENT PRIMARY KEY,
    collect_ts BIGINT NOT NULL,
    grain_in_temp FLOAT NOT NULL,
    grain_in_humi FLOAT NOT NULL,
    grain_out_temp FLOAT NOT NULL,
    grain_out_humi FLOAT NOT NULL,
    env_temp FLOAT NOT NULL,
    env_humi FLOAT NOT NULL,
    is_uploaded TINYINT NOT NULL DEFAULT 0
);
```

用 Qt Creator 打开 `qt_ui/qt_ui.pro`，选择桌面套件并运行。也可以在仓库根目录打开 Ubuntu 图形桌面的终端，通过命令行构建：

```bash
mkdir -p qt_ui/build/desktop
cd qt_ui/build/desktop
qmake ../../qt_ui.pro
make -j2
./qt_ui
```

## 用一帧数据验证

用串口助手以文本模式发送下面一行，末尾附加 LF 或 CRLF：

```text
sample=21,in_t=37.4,in_h=63.2,out_t=43.1,out_h=42.8,env_t=26.9,env_h=53.6
```

实时页应显示入口温度 **37.4 °C**、入口湿度 **63.2%**。入库成功后，点击历史页的“查最新”，记下这条记录的数据库编号。在上传页按该编号选中并上传，确认应答后再次刷新：待上传列表里该行消失，历史页依然能按编号找到它。帧里的 `sample=21` 是模拟采集序号，数据库编号由 MySQL 单独分配。
