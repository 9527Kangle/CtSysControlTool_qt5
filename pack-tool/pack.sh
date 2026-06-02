#!/bin/bash

set -e

ROOTDIR=$(dirname $(readlink -f $0))

# USER_NAME=test
# DESKTOP_PATH=/home/test/桌面xxx
# RELEASE_DIR=/home/test/CtSysControlTool_qt5
# OUTPUT=/home/test/carel/qt5-build/install
# BUILD_PROJ=$ROOTDIR/../../build-CtSysControlTool_qt5-QT_5_14_2-Release

USER_NAME=li
DESKTOP_PATH=/home/li/Desktop
RELEASE_DIR=/home/li/CtSysControlTool_qt5
OUTPUT=/home/li/Qt5.14.2/5.14.2/gcc_64
BUILD_PROJ=/home/li/qt/build-CtSysControlTool_qt5-Desktop_Qt_5_14_2_GCC_64bit-Debug

APPBIN=$BUILD_PROJ/CtSysControlTool_qt5

export PATH=$OUTPUT/bin:$PATH
export LD_LIBRARY_PATH=$OUTPUT/lib:$LD_LIBRARY_PATH
export QT_PLUGIN_PATH=$OUTPUT/plugins:$QT_PLUGIN_PATH



# 判断架构
ARCH=$(uname -m)
export DISABLE_GLIBC_VERSION_CHECK=1
DEPLOYQT_BIN=$ROOTDIR/linuxdeployqt-x86
if [ "$ARCH" = "x86_64" ]; then
    echo "当前架构：X86_64 (64位)"
elif [ "$ARCH" = "i386" ] || [ "$ARCH" = "i686" ]; then
    echo "当前架构：X86 (32位)"
elif [ "$ARCH" = "aarch64" ] || [ "$ARCH" = "arm64" ]; then
    echo "当前架构：AArch64 (ARM64)"
    DEPLOYQT_BIN=$ROOTDIR/linuxdeployqt
else
    echo "无法识别的架构：$ARCH"
    exit
fi

chmod +x $DEPLOYQT_BIN

rm -rf $RELEASE_DIR
mkdir -p $RELEASE_DIR

cat > $RELEASE_DIR/CtSysControlTool_qt5.desktop << EOF
[Desktop Entry]
Type=Application
Name=CtSysControlTool_qt5
Name[zh_CN]=连续系统测量控制工具
Exec=CtSysControlTool_qt5
Icon=CtSysControlTool_qt5
Comment=nothing
Categories=Utility;
Terminal=true
EOF

cp -f $APPBIN $RELEASE_DIR/
cp -f $ROOTDIR/app.png $RELEASE_DIR/CtSysControlTool_qt5.png
cp -f $ROOTDIR/xdma.ko $RELEASE_DIR/
cp -f $ROOTDIR/xdma_insmod.sh $RELEASE_DIR/
cp -f $ROOTDIR/run.sh $RELEASE_DIR/
cp -f $ROOTDIR/../release_notes.txt $RELEASE_DIR/
cp -f $ROOTDIR/../res/font/HarmonyOS_SansSC_Light.ttf $RELEASE_DIR/
if [ -d /usr/share/applications/ ]; then
cp -f $ROOTDIR/CtSysControlTool_run.desktop /usr/share/applications/
fi

pushd $RELEASE_DIR
$DEPLOYQT_BIN CtSysControlTool_qt5 -appimage
popd

chmod 0777 $RELEASE_DIR/*

cat > $RELEASE_DIR/CtSysControlTool.desktop << EOF
[Desktop Entry]
Type=Application
Name=CtSysControlTool
Name[zh_CN]=连续系统测量控制工具
Exec=$RELEASE_DIR/run.sh
Icon=$RELEASE_DIR/CtSysControlTool_qt5.png
Comment=nothine
Categories=Utility;Application;
Terminal=true
Encoding=UTF-8
Executable=true
EOF

APPDIR=/home/$USER_NAME/.local/share/applications
cp $RELEASE_DIR/CtSysControlTool.desktop $APPDIR/
chmod 0777 $APPDIR/CtSysControlTool.desktop

if [ -d $DESKTOP_PATH ]; then
    cp $RELEASE_DIR/CtSysControlTool.desktop $DESKTOP_PATH/
    chmod 0777 $DESKTOP_PATH/CtSysControlTool.desktop
fi

echo "Done"


