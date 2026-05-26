# 连续测量系统控制工具

- 主线版本: 1.0.2
- 目标机环境：银河麒麟V10 SP1
- 目标机CPU架构：AArch64
- 目标机C运行时库版本：glibc2.31
- 开发模式：目标机本地开发
- 设备：
  - 串口：光程编码器、电控衰减器
  - LAN口直连：可调谐光源
  - PCIE：数据采集卡

- 代码仓库：[开源仓库地址](https://gitee.com/simonchina_carel_li/ct-sys-control-tool_qt5.git)

![alt text](image-5.png)

![alt text](image-4.png)

### 技术栈

- 开发语言：C++17
- 框架：Qt 5.14.2
- 核心模块：Widgets, SerialPort, Network, QuickControls2, OpenGL
- 绘图库：QCustomPlot
- 构建系统：CMake

## 一、TODO功能
| 项 | 说明 | 状态 |
| :- | :- | :- |
| 密码授权 | 需要通过特殊方式配置密码，目前仅仅是固定密码1111 | 等待客户指定具体配置方式 |
| 数据解调 | 更多功能的数据分析图 | 等待后续具体需求 |
| 采集卡连接问题 | 光源运行过程中会掉网口导致网口重置并中断测试 | 目前已增加自动重连机制，但根本解决之法需要从光源本身入手 |
| 测量记录输出 | 每个大轮次/小轮次的执行记录（下发的命令、设备设置、状态等）以 txt形式保存到测量目录下，文件名以时间区分，示例见`章节六` | 当前版本已支持 |

## 二、项目工程移植

### 1.0 安装基础编译环境

```shell
sudo apt update
# 工具链
sudo apt install build-essential cmake gdb git
# OpenGL核心开发库
sudo apt install -y libgl1-mesa-dev libglu1-mesa-dev
# X11
sudo apt install -y libx11-dev libxext-dev libxtst-dev libxrender-dev libxrandr-dev libxi-dev
```

### 1.1 Qt Creator 安装

麒麟软件商店搜索下载 Qt Creator

### 1.2 QT源码编译安装

- 下载5.14.2源码并解压

    ```shell
    wget https://download.qt.io/new_archive/qt/5.14/5.14.2/single/qt-everywhere-src-5.14.2.tar.xz 
    ```

- 创建配置脚本build.sh, 其内容为
    ```shell
    #!/bin/bash

    ROOTDIR=$(dirname $(readlink -f $0))

    mkdir -p $ROOTDIR/build
    mkdir -p $ROOTDIR/install

    pushd $ROOTDIR/build

    rm -rf ./*

    # 运行 configure
    # -prefix: 指定安装路径，建议安装在 /usr/local/qt5.14.2
    # -recheck-all: 强制重新检查依赖
    # -xplatform linux-aarch64-gnu-g++ 交叉编译
    # -platform linux-g++ 本地编译
    /home/li/qt-everywhere-src-5.14.2/configure -release -opensource -confirm-license \
    -prefix $ROOTDIR/install \
    -platform linux-g++ \
    -no-xkbcommon \
    -qt-pcre -qt-libpng -qt-libjpeg -qt-zlib \
    -opengl desktop -no-iconv \
    -nomake examples -nomake tests \
    -skip qtwebengine -skip qtlocation -no-feature-vkeyboard-openwnn

    popd
    ```

- 运行配置脚本

- 进入build目录，编译和安装
    ```shell
    cd build
    make -j`nproc`
    make install
    ```
    完成安装后，qtsource将会被安装到install目录
    ```shell
    li@DESKTOP-QQUOPJH:~/qt5.14.2_build/install$ tree -L 1
    .
    ├── bin
    ├── doc
    ├── include
    ├── lib
    ├── mkspecs
    ├── plugins
    └── qml
    ```

### 1.3 配置源码kit
  
  打开 Qt Creator

  工具 > 选项 > Kits

  ![alt text](image.png)

  如图，点击添加

  选择刚才安装qtsource的xxx/install目录下的bin/qmake文件

  就会自动识别到qt 5.14.2 的kit sdk开发包

### 1.4 工程配置

先下载工程

```shell
git clone https://gitee.com/simonchina_carel_li/ct-sys-control-tool_qt5.git CtSysControlTool_qt5
```

切换到指定分支(以dev为例)
```shell
git checkout dev
```

导入工程

打开 Qt Creator

文件 > 打开文件或项目 > 选择工程目录的CMakeLists.txt文件

然后弹出项目配置页面，选择相应的配置，点击config，就会自动执行cmake并编译

至此导入成功

### 1.5 打包移植

工程目录下有pack-tool/pack.sh文件，修改对应的变量
```shell
#!/bin/bash

set -e

ROOTDIR=$(dirname $(readlink -f $0))

# 当前登录的用户名，这个关系到在该用户的程序列表中创建快捷方式
USER_NAME=test
# 桌面的路径，这个关系到在该用户的桌面中创建快捷方式
DESKTOP_PATH=/home/test/桌面
# 指定最终将软件打包到哪里
RELEASE_DIR=/home/test/CtSysControlTool_qt5
# QT源码的安装路径
OUTPUT=/home/test/carel/qt5-build/install
# 工程的编译输出目录
BUILD_PROJ=$ROOTDIR/../../build-CtSysControlTool_qt5-QT_5_14_2-Release

# 后面省略....
```

执行打包

```shell
# 需要sudo权限
sudo ./pack.sh
```

成功后，桌面和程序列表会出现快捷方式

## 三、程序运行

通过快捷方式打开程序，因为需要root权限，所以会弹出授权窗口

![alt text](image-1.png)

输入密码，启动软件

通过TAB栏进入“硬件参数配置”页面，需要输入管理密码

密码默认1111, 可以通过【TODO】进行隐秘配置

## 四、技术点

1. 采集数据大小计算依据
```
采集数据大小 = (起始波长 - 终止波长) / 扫描速度 * 采样频率 * channel
```

2. 一轮循环次数计算依据
```
循环次数 = 光纤距离 / xxx
```

3. 设置项保存路径
```
程序安装目录/DXL/CTSysControlTool.ini
```

4. 有线LAN接口选择

程序通过硬件参数配置页面选择连接可调谐光源的网卡接口（LAN口直连）。

- **自动网卡恢复**: 当SCPI（TCP）通信失败时，程序自动执行`ifconfig`重新配置网卡地址并尝试socket重连（5秒冷却周期，仅ARM64平台有效）
- **掉电记忆**: 网口选择会保存到配置文件，每次软件启动时弹出确认弹窗询问是否继续使用上次的网口
- **重连宽容时间**: 测试过程中若SCPI通信中断，状态机进入等待重连模式（默认15秒），可在页面配置。通信恢复后自动重新开始当前组的测试

## 五、状态机结构

状态机（FSM）是 CommIO 模块的核心调度机制，以 **100ms 周期定时器** 驱动，通过 `QTimer::timeout` 信号触发 `CommIO::fsm()` 槽函数执行状态转换逻辑。

### FSM 状态枚举

| 状态名 | 说明 |
| :- | :- |
| `UNINIT` | 未初始化，上电后立即跳转到 CHECKCOMM |
| `IDLE` | 待机，等待 startFlag 或 checkCommFlag 触发 |
| `CHECKCOMM` | 通信检查，下发 `*IDN?` 等查询验证各设备连通性 |
| `CHECKTLS_POWER` | 检查光源电源状态（`:POW:STAT?`） |
| `SETUP_TLS` | 光源未上电时执行上电并预热等待（约20秒） |
| `SET_SER` | 下发串口设备设置（光程编码器 OPE + 电控衰减器 ECA），启动采集卡与光源扫描 |
| `DATAHANDLE_XFER` | 数据传输阶段，等待采集卡完成数据采集 |
| `DATAHANDLE_SPLITTING` | 数据拆分阶段，在独立线程中对本轮采集文件进行拆分与解析 |
| `REST_INTERVAL` | 组间歇，按配置的时间间隔等待后继续下一组/轮 |

### 两层循环结构

FSM 采用 **大轮次 × 小组** 的两层循环结构：

- **大轮次**（`curCycleCount`）：由配置项 `numberOfCyclesOfMeasurement` 控制总轮次数
- **小组**（`curGroupCount`）：由配置项 `numOfGroup` 控制每轮内的组数，每组对应不同的光程编码器/衰减器档位

**组内流程**：每组执行完整的 IDLE → CHECKCOMM → CHECKTLS_POWER → SETUP_TLS → SET_SER → DATAHANDLE_XFER 流程

**组间流转**：
- 当前组采集完成且还有剩余组 → 进入 `REST_INTERVAL` → 回到 `IDLE` 开始下一组
- 当前轮所有组完成 → 进入 `DATAHANDLE_SPLITTING` 对本轮文件拆分
- 拆分成功且还有剩余轮次 → 进入 `REST_INTERVAL` → 回到 `IDLE` 开始下一轮（`curGroupCount` 归零）
- 所有轮次全部完成 → 回到 `IDLE` 并结束测试

### 状态转换流程图

```mermaid
stateDiagram-v2
    [*] --> UNINIT
    UNINIT --> CHECKCOMM

    IDLE --> CHECKCOMM : startFlag / checkCommFlag
    CHECKCOMM --> IDLE : 超时或仅检查通信
    CHECKCOMM --> CHECKTLS_POWER : 全部设备通信OK

    CHECKTLS_POWER --> SETUP_TLS : 光源未上电，执行上电预热
    CHECKTLS_POWER --> SET_SER : 光源已上电
    SETUP_TLS --> CHECKTLS_POWER : 预热完成，再次确认电源

    SET_SER --> DATAHANDLE_XFER : 采集卡启动 + 光源开始扫描
    SET_SER --> IDLE : 启动失败

    DATAHANDLE_XFER --> REST_INTERVAL : 当前组完成，还有剩余组
    DATAHANDLE_XFER --> DATAHANDLE_SPLITTING : 当前轮所有组完成
    DATAHANDLE_XFER --> IDLE : 中断/传输失败

    DATAHANDLE_SPLITTING --> REST_INTERVAL : 拆分成功，还有剩余轮次
    DATAHANDLE_SPLITTING --> IDLE : 全部轮次完成 / 拆分失败

    REST_INTERVAL --> IDLE : 间歇到达 / 中断
```

### 定时器驱动机制

- FSM 由一个 **100ms 精确定时器**（`Qt::PreciseTimer`）周期驱动
- 每次定时器触发调用 `CommIO::fsm()`，根据当前 `step` 执行对应逻辑
- 状态内部通过 `QElapsedTimer` 实现超时判断（如通信检查 3s 超时、光源预热 20s 等待）
- 状态切换时自动重置内部计时器，并发射 `signalFsmStep` 信号通知 UI 更新

### 通信故障处理

- 测试过程中若SCPI通信中断，状态机暂停当前流程并等待重连
- 宽容时间内通信恢复：自动重新开始当前组测试（从CHECKCOMM开始）
- 超过宽容时间：终止测试并报告错误

## 六、测试记录文件内容格式附件

```txt
================================================================================
  测量记录
  导出时间: 2026-04-30 09:35:44
  共 4 条记录
================================================================================

--- 记录 #1 ---
  大轮次:     1
  小轮次(组): 1
  开始时间:   2026-04-30 09:34:50
  结束时间:   2026-04-30 09:34:55
  OPE设置:    <OSW_SW_01_01_01_01_01_02>
  ECA设置:    <VOA_01_ATT_12.00>
  TLS命令:    STAR:1530nm STOP:1550nm SPE:50nm/s
  数据文件:   1-OSW_SW_01_01_01_01_01_02-VOA_01_ATT_12.00.dat
  状态:       成功

--- 记录 #2 ---
  大轮次:     1
  小轮次(组): 2
  开始时间:   2026-04-30 09:35:04
  结束时间:   2026-04-30 09:35:10
  OPE设置:    <OSW_SW_02_01_01_01_01_02>
  ECA设置:    <VOA_01_ATT_13.00>
  TLS命令:    STAR:1530nm STOP:1550nm SPE:50nm/s
  数据文件:   1-OSW_SW_02_01_01_01_01_02-VOA_01_ATT_13.00.dat
  状态:       成功

--- 记录 #3 ---
  大轮次:     2
  小轮次(组): 1
  开始时间:   2026-04-30 09:35:21
  结束时间:   2026-04-30 09:35:26
  OPE设置:    <OSW_SW_01_01_01_01_01_02>
  ECA设置:    <VOA_01_ATT_12.00>
  TLS命令:    STAR:1530nm STOP:1550nm SPE:50nm/s
  数据文件:   2-OSW_SW_01_01_01_01_01_02-VOA_01_ATT_12.00.dat
  状态:       成功

--- 记录 #4 ---
  大轮次:     2
  小轮次(组): 2
  开始时间:   2026-04-30 09:35:36
  结束时间:   2026-04-30 09:35:41
  OPE设置:    <OSW_SW_02_01_01_01_01_02>
  ECA设置:    <VOA_01_ATT_13.00>
  TLS命令:    STAR:1530nm STOP:1550nm SPE:50nm/s
  数据文件:   2-OSW_SW_02_01_01_01_01_02-VOA_01_ATT_13.00.dat
  状态:       成功

================================================================================
END

```