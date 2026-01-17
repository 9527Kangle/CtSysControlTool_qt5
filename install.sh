#!/bin/bash

ROOTDIR=$(dirname $(readlink -f $0))

OUTPUT=/home/test/carel/qt5-build/install
APPBIN=$ROOTDIR/../build-CtSysControlTool_qt5-QT_5_14_2-Release/CtSysControlTool_qt5
RELEASE_DIR=/home/test/CtSysControlTool_qt5
# SRC_LIB=/mnt/rootfs/usr/lib/aarch64-linux-gnu
SRC_PROJ=/home/test/carel/CtSysControlTool_qt5



rm -rf $RELEASE_DIR/*
mkdir -p $RELEASE_DIR

cp -f $APPBIN $RELEASE_DIR/
cp -f $SRC_PROJ/res/icons/app.ico $RELEASE_DIR/
cp -f $SRC_PROJ/xdma/xdma.ko $RELEASE_DIR/
cp -f $SRC_PROJ/xdma/xdma_insmod.sh $RELEASE_DIR/
cp -f $SRC_PROJ/run.sh $RELEASE_DIR/


# 在 popd 之后添加
cat << EOF > $RELEASE_DIR/CtSysControlTool_qt5.desktop
[Desktop Entry]
Type=Application
Name=CtSysControlTool_qt5 (Root)
# 关键点：在 Exec 路径前加上 pkexec
Exec=pkexec $RELEASE_DIR/run.sh
Icon=$RELEASE_DIR/app.ico
Terminal=true
Categories=Development;
EOF


cp -f $RELEASE_DIR/CtSysControlTool_qt5.desktop /usr/share/applications/
DESKTOP_PATH=/home/test/桌面
# 拷贝到桌面
#cp -f $RELEASE_DIR/CtSysControlTool_qt5.desktop $DESKTOP_PATH/
# 关键步骤：赋予执行权限，否则桌面图标可能会显示为一个带锁的文本文件
#chmod +x $DESKTOP_PATH/CtSysControlTool_qt5.desktop

