#!/bin/bash
ROOTDIR=$(dirname $(readlink -f $0))

export PATH=$ROOTDIR:$PATH

pushd $ROOTDIR

sudo ./AppRun

popd

