cmake_minimum_required(VERSION 3.5)

project(CtSysControlTool_qt5
    VERSION 1.0.3
    LANGUAGES CXX
)

# 生成compile_commands.json
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_INCLUDE_CURRENT_DIR ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

add_compile_definitions(QT_MESSAGELOGCONTEXT)

# 只支持arm64
if(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64" OR CMAKE_SYSTEM_PROCESSOR MATCHES "arm64")
set(ENABLE_SIMU OFF)
else()
message(STATUS "非aarch64/arm64架构，使用xdma模拟!")
set(ENABLE_SIMU ON)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt5 REQUIRED COMPONENTS Widgets SerialPort Network QuickControls2 OpenGL)

string(TIMESTAMP CMAKE_BUILD_DATE "%Y-%m-%d")
string(TIMESTAMP CMAKE_BUILD_TIME "%H:%M:%S")

configure_file(
    config.h.in
    config.h
)

set(CARELKIT_SOURCES
    carelkit/mutiChWrFile.cpp
    carelkit/mutiChWrFile.h
    carelkit/mempool.cpp
    carelkit/mempool.h
    carelkit/carelkit.h
    carelkit/tools.cpp
    carelkit/tools.h
    carelkit/waio.cpp
    carelkit/waio.h
)

if(ENABLE_SIMU)
set(XDMA_SIMU_SOURCES
    xdma_simu/xdma.cpp
)
endif()

# add_definitions(
#     -DQT_NO_PRINTER
# )

add_executable(CtSysControlTool_qt5
  main.cpp
  mw.cpp
  mw.h
  mw.ui
  ${CMAKE_BINARY_DIR}/config.h

  ${CARELKIT_SOURCES}
  ${XDMA_SIMU_SOURCES}

  ctrldisplay.h ctrldisplay.cpp
  configuration.h configuration.cpp

  resultarea.h resultarea.cpp
  statusarea.h statusarea.cpp
  ctrlarea.h ctrlarea.cpp ctrlarea.ui
  mainapp.h mainapp.cpp
  iconhelper.h iconhelper.cpp
  halconfig.h halconfig.cpp halconfig.ui
  dialogabout.h dialogabout.cpp dialogabout.ui
  # qmltest.h qmltest.cpp qmltest.ui
  qcustomplot/qcustomplot.cpp qcustomplot/qcustomplot.h
  commio.h commio.cpp commio_fsm.cpp commio_splitting.cpp
  commio_xdma.h commio_xdma.cpp commio_parser.cpp 
  scpi.h scpi.cpp
  dc.h dc.cpp
  prograssbar.cpp prograssbar.h prograssbar.ui
  logBridge.cpp logBridge.h
#   plotFFT.cpp plotFFT.h
  plotDirect.cpp plotDirect.h
  
  res.qrc
)

# 注入全局宏定义，告诉 QCustomPlot 启用 OpenGL 代码分支（非常关键！）
target_compile_definitions(CtSysControlTool_qt5
    # PRIVATE -DQT_NO_PRINTER
    PRIVATE QCUSTOMPLOT_USE_OPENGL
)

target_link_libraries(CtSysControlTool_qt5 
  PRIVATE Qt5::Widgets
  PRIVATE Qt5::SerialPort
  PRIVATE Qt5::Network
  PRIVATE Qt5::QuickControls2
  PRIVATE aio
  PRIVATE Qt5::OpenGL
  GL
)

target_include_directories(CtSysControlTool_qt5
    PRIVATE ${CMAKE_BINARY_DIR}/
    # PRIVATE qcustomplot/
    PRIVATE carelkit/
    # PRIVATE qcustomplot/
)

# 大字体不打进 qrc；开发构建时复制到可执行文件同目录（与发布布局一致）
add_custom_command(TARGET CtSysControlTool_qt5 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/res/font/HarmonyOS_SansSC_Light.ttf"
        "$<TARGET_FILE_DIR:CtSysControlTool_qt5>/HarmonyOS_SansSC_Light.ttf"
    COMMENT "Deploy HarmonyOS_SansSC_Light.ttf next to executable"
)

if(ENABLE_SIMU)
    target_link_directories(CtSysControlTool_qt5
        PRIVATE xdma_simu/
    )
    target_include_directories(CtSysControlTool_qt5
        PRIVATE xdma_simu/
    )
else()
    target_link_directories(CtSysControlTool_qt5
        PRIVATE xdma/
    )
    target_link_libraries(CtSysControlTool_qt5
        PRIVATE xdma_lib
    )
    target_include_directories(CtSysControlTool_qt5
        PRIVATE xdma/
    )
endif()


