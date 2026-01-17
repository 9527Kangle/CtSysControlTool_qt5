#!/bin/bash

ROOTDIR=$(dirname $(readlink -f $0))
OUTPUT=/home/li/qt5.14.2_build/install
APPBIN=$ROOTDIR/../xxx/CtSysControlTool_qt5
RELEASE_DIR=$ROOTDIR/kylin_release
# SRC_LIB=/mnt/rootfs/usr/lib/aarch64-linux-gnu

rm -rf $RELEASE_DIR
mkdir -p $RELEASE_DIR

cp -f $APPBIN $RELEASE_DIR/
cp -f $OUTPUT/res/icons/app.ico $RELEASE_DIR/
cp -f $OUTPUT/xdma/libxdma_lib.so $RELEASE_DIR/
cp -f $OUTPUT/xdma/xdma_insmod.sh $RELEASE_DIR/

pushd $RELEASE_DIR

cqtdeployer -bin CtSysControlTool_qt5 -qtDir $OUTPUT -libDir $OUTPUT/lib


popd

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


