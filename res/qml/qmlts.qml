// import QtQuick 2.15
// import QtQuick.Controls 2.15


// Rectangle {
//     id: root
//     color: "transparent"

//     // 假设这是您 QML 侧要实现的界面，例如一个高性能图表
//     // Text {
//     //     anchors.centerIn: parent
//     //     text: "这是嵌入的 QML 界面"
//     //     font.pointSize: 20
//     //     color: "blue"
//     // }

//     Button {
//         id: qmlButton
//         text: "QML 按钮"
//         // anchors.bottom: parent.bottom
//         // anchors.horizontalCenter: parent.horizontalCenter

//         onClicked: {
//             // QML 触发 C++ 逻辑的接口 (参见步骤三)
//             console.log("QML 按钮被点击了");
//             cppLogic.slot_test("QML 按钮被点击了");
//         }
//     }
// }

import QtQuick 2.15
import QtQuick.Controls 2.15
import QtCharts 2.15

// C++ 导出的 DataSeriesHandler 对象被命名为 dataHandler
ChartView {
    id: chart
    // width: 800
    // height: 480
    antialiasing: true // 开启抗锯齿
    
    // x/y 轴的配置
    ValueAxis {
        id: xAxis
        min: 0
        max: 1000 // 根据数据范围设置
    }
    ValueAxis {
        id: yAxis
        min: -10
        max: 10
    }

    // 绑定 C++ 暴露的 QLineSeries
    LineSeries {
        name: "采集数据"
        // 绑定到 C++ 模型的 dataSeries 属性
        model: dataHandler.dataSeries 
        // dataHandler.dataSeries 
        
        axisX: xAxis
        axisY: yAxis
        
        // 可设置线条外观等
        color: "red"
        width: 2

        
    }

    // QML 引擎会自动将 C++ 的 QLineSeries* 实例渲染出来
    // series: [
    //     dataHandler.dataSeries // 直接使用 C++ 对象作为序列列表中的一项
    // ]
}