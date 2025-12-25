import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    // 组件属性：可自定义消息、位置、颜色等
    property string text: ""
    property color bgColor: Qt.rgba(0.2, 0.2, 0.2, 0.4)
    property color textColor: "white"
    property string textFamily: "微软雅黑"
    // 组件状态：控制显示与隐藏
    states: [
        State {
            name: "shown"
            PropertyChanges { target: root; opacity: 1.0 }
            PropertyChanges { target: root; y: 20 } // 最终停靠的Y坐标
        },
        State {
            name: "hidden"
            PropertyChanges { target: root; opacity: 0.0 }
            PropertyChanges { target: root; y: -100 } // 初始在屏幕外的Y坐标
        }
    ]

    // 状态切换时的过渡动画
    transitions: [
        Transition {
            from: "hidden"; to: "shown"
            SequentialAnimation {
                // 1. 从上滑入 + 淡入 (同时进行)
                ParallelAnimation {
                    NumberAnimation { property: "y"; duration: 300; easing.type: Easing.OutCubic }
                    NumberAnimation { property: "opacity"; duration: 300 }
                }
                // 2. 停留2秒 (PauseAnimation 实现)
                PauseAnimation { duration: 2000 }
                // 3. 向下淡出
                ParallelAnimation {
                    NumberAnimation { property: "opacity"; duration: 300 }
                    NumberAnimation { property: "y"; to: root.y + 20; duration: 300 } // 可选的向下移动
                }
            }
            onRunningChanged: {
                // 动画结束后，自动重置为隐藏状态
                if (!running && root.state === "shown") {
                    root.state = "hidden"
                }
            }
        }
    ]

    // 初始化状态为隐藏
    Component.onCompleted: root.state = "hidden"

    // 组件的可视区域：一个圆角矩形背景 + 文本
    Rectangle {
        id: background
        width: content.width + 40
        height: content.height + 20
        anchors.horizontalCenter: parent.horizontalCenter
        color: root.bgColor
        radius: 12
        opacity: root.opacity
        border.width: 2
        border.color: "#cccccc"
        Label {
            id: content
            anchors.centerIn: parent

            text: root.text
            color: root.textColor
            font.family: root.textFamily
            font.bold: true

            padding: 10
        }
    }

    // 3. 对外提供的显示函数
    function show(message) {
        root.text = message
        root.state = "hidden" // 先重置到起始状态
        root.state = "shown"  // 再触发显示动画
    }
}
