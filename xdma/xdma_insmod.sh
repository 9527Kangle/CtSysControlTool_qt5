#!/bin/bash
ROOTDIR=$(dirname $(readlink -f $0))
# 1. 定义驱动路径和驱动名称
DRIVER_NAME="xdma"
DRIVER_PATH=$ROOTDIR/libxdma_lib.so

echo "正在检查驱动 $DRIVER_NAME 状态..."

# 2. 检查驱动是否已经加载
# lsmod 会列出所有已加载驱动，grep -w 确保精确匹配名称
if lsmod | grep -q -w "$DRIVER_NAME"; then
    echo "提示: 驱动 $DRIVER_NAME 已经加载，无需操作。"
else
    echo "警告: 未检测到驱动 $DRIVER_NAME，准备加载..."

    # 3. 检查驱动文件是否存在
    if [ ! -f "$DRIVER_PATH" ]; then
        echo "错误: 驱动文件 $DRIVER_PATH 不存在，请检查路径！"
        exit 1
    fi

    # 4. 尝试加载驱动
    # 注意：加载驱动通常需要 root 权限
    insmod "$DRIVER_PATH"

    # 5. 验证加载结果
    if [ $? -eq 0 ]; then
        echo "成功: 驱动 $DRIVER_NAME 已成功加载。"
    else
        echo "失败: 驱动加载失败，请检查 dmesg 日志获取详细信息。"
        exit 1
    fi
fi