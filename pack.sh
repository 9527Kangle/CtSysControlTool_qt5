#!/bin/bash

set -e

OUTPUT=/home/test/carel/qt5-build/install
export PATH=$OUTPUT/bin:$PATH
export LD_LIBRARY_PATH=$OUTPUT/lib:$LD_LIBRARY_PATH
export QT_PLUGIN_PATH=$OUTPUT/plugins:$QT_PLUGIN_PATH

ROOTDIR=$(dirname $(readlink -f $0))
APPBIN=$ROOTDIR/../build-CtSysControlTool_qt5-QT_5_14_2-Release/CtSysControlTool_qt5
RELEASE_DIR=/home/test/CtSysControlTool_qt5
#SRC_PROJ=/home/test/carel/CtSysControlTool_qt5

rm -rf $RELEASE_DIR
mkdir -p $RELEASE_DIR

cp -f $APPBIN $RELEASE_DIR/
cp -f $ROOTDIR/res/imgs/schematic.png $RELEASE_DIR/CtSysControlTool_qt5.png
cp -f $ROOTDIR/xdma/xdma.ko $RELEASE_DIR/
cp -f $ROOTDIR/xdma/xdma_insmod.sh $RELEASE_DIR/
cp -f $ROOTDIR/CtSysControlTool_qt5.desktop $RELEASE_DIR/
cp -f $ROOTDIR/CtSysControlTool_qt5.desktop $RELEASE_DIR/
cp -f $ROOTDIR/run.sh $RELEASE_DIR/
#cp -f $ROOTDIR/CtSysControlTool_qt5.desktop /usr/share/applications/

chmod 0777 $RELEASE_DIR/*

pushd $RELEASE_DIR

$ROOTDIR/linuxdeplotqt CtSysControlTool_qt5 -appimage

popd

exit 0




