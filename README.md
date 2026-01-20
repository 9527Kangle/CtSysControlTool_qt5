# 连续测量系统控制工具

- 主线版本: 1.0.0
- 目标机环境：银河麒麟V10 SP1
- 目标机CPU架构：AArch64
- 目标机C运行时库版本：glibc2.31
- 开发模式：目标机本地开发
- 设备：
  - 串口：光程编码器、电控衰减器
  - LAN口直连：可调谐光源
  - PCIE：数据采集卡

![alt text](image-2.png)

## 一、TODO
| 项 | 说明 | 状态 |
| :- | :- | :- |
| 测量距离 | 根据测量距离自动计算测量循环次数 | 开发中 |
| 密码授权 | 需要通过特殊方式配置密码，目前仅仅是固定密码 | 开发中 |
| 数据解调 | 需要根据算法解调数据，并且实现matlab样式的结果显示<br>目前关联的设置项也未使用 | 未开发，等待后续具体需求 |
| 采集卡驱动卡死 | 外部触发模式下光源&采集卡驱动卡死 | 待实机调试 |
| 测量记录 | 测量记录待完善，比如结果保存、条目显示 | 开发中 |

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

### 1.1 QTCreater安装

麒麟软件商店搜索下载QTCreater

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

    pop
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
  
  打开QTCreater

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

打开QTCreator 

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
# 指定最终讲软件打包到哪里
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

这个设置项没有设置为掉电记忆，每次打开软件需要重新选择，
为的是防止自动记忆错误的网卡设备（比如上网卡eht0），
而导致机器无法上网


## 五、状态机流程图
*修改中,当前仅做参考*

![fsm](doc/fsm.png)


