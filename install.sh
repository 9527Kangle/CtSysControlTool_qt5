#!/bin/bash

ROOTDIR=$(dirname $(readlink -f $0))

cp -f $ROOTDIR/CtSysControlTool_qt5.desktop /usr/share/applications/
DESKTOP_PATH=$(xdg-user-dir DESKTOP)
# 拷贝到桌面
cp $ROOTDIR/CtSysControlTool_qt5.desktop $DESKTOP_PATH/
# 关键步骤：赋予执行权限，否则桌面图标可能会显示为一个带锁的文本文件
chmod +x $DESKTOP_PATH/CtSysControlTool_qt5.desktop
