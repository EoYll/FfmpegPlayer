import QtQuick
import QtQuick.Window
import QtQuick.Shapes
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Dialogs
import PlayerController 1.0
import QtMultimedia
import Qt5Compat.GraphicalEffects
ApplicationWindow {
    id: window
    width: 900
    height: 600
    minimumWidth:500
    minimumHeight:300

    title: "FFmpeg Video Player"
    visible: true
    PlayerController {
        id: player
    }
    Connections{
        target:player
        function onShowInformation(Info){
            messagePopup.show(Info)
        }
    }

    Component.onCompleted: {
        // console.log(player.engine.videoRenderer)
        var format = window.f
        player.engine.setVideoSink(videoOutput.videoSink)
    }
    Item {
        id:main
        anchors.fill: parent
        // 视频显示区域
        Rectangle {
            anchors.fill: parent
            color: "black"
            MouseArea{
                anchors.fill: parent
                hoverEnabled: true
                acceptedButtons: Qt.NoButton
                onEntered: {
                    hideTimer.stop()
                    showControls()
                }
                onExited: {
                    if(containsMouseInner()){
                        return
                    }
                    if(player.playing){
                        hideTimer.restart()
                    }
                }
                onPositionChanged: {
                    showControls()
                    if(player.playing){
                        autoHideTimer.restart()
                    }
                }

                Timer{
                    id:hideTimer
                    interval: 300
                    onTriggered: parent.hideControls()
                }
                Timer{
                    id:autoHideTimer
                    interval: 2000
                    onTriggered:{
                        if(player.playing&&parent.containsMouse){
                            parent.hideControls()
                        }
                    }
                }

                function showControls(){
                    cursorShape = Qt.ArrowCursor
                    controls.anchors.top = undefined
                    controls.y =window.height - controls.height
                    controls.anchors.bottom = main.bottom

                }
                function hideControls(){
                    controls.anchors.bottom = undefined
                    controls.y =window.height
                    cursorShape = Qt.BlankCursor
                    controls.anchors.top = main.bottom
                }
                function containsMouseInner(){
                    return lastButtonMouseArea.containsMouse||sliderMouseArea.containsMouse||
                            openFileMouseArea.containsMouse||repeatButtonMouseArea.containsMouse||
                            fallbackButtonMouseArea.containsMouse||modeButtonMouseArea.containsMouse||
                            playButtonMouseArea.containsMouse||fastForwardButtonMouseArea.containsMouse||
                            nextButtonMouseArea.containsMouse||controlsMouseArea.containsMouse

                }

            }


            VideoOutput{
                id: videoOutput
                anchors.fill: parent
                fillMode: VideoOutput.PreserveAspectFit
            }
        }
        //控制区域
        Rectangle{
            id:controls
            width: parent.width
            height: 120
            // anchors.bottom: parent.bottom
            anchors.top: parent.bottom
            color: Qt.rgba(0.2, 0.2, 0.2, 0.4)
            Behavior on  y {
                NumberAnimation{duration: 300;easing.type: "OutCubic" }
            }
            MouseArea{
                id:controlsMouseArea
                anchors.fill: parent
                hoverEnabled: true
            }
            Row {
                id: timeRow
                anchors.top: parent.top
                anchors.topMargin: 12
                anchors.horizontalCenter: parent.horizontalCenter
                width: parent.width
                height: 20
                spacing: 0
                property real currentTime: player.position // 当前播放时间（秒）
                property real totalTime: player.duration // 总时长（秒）
                // 格式化时间（秒）为 mm:ss 格式
                function formatTime(seconds) {
                    var hours = Math.floor(seconds/3600)
                    var minutes = Math.floor(seconds / 60)%60
                    var secs = Math.floor(seconds % 60)
                    return hours.toString().padStart(2,'0')+":"+ minutes.toString().padStart(2,'0') + ":" + secs.toString().padStart(2, '0')
                }
                Item{
                    anchors.verticalCenter: parent.verticalCenter
                    width: 80
                    height: parent.height
                    Text {
                        id: currentTimeText
                        //anchors.left: parent.left
                        anchors.centerIn: parent
                        text: timeRow.formatTime(timeRow.currentTime)
                        color: "#ffffff"

                    }
                }



                // 进度条
                Slider {
                    id: progressBar
                    //anchors.left: currentTimeText.right
                    //anchors.right: totalTimeText.left
                    anchors.verticalCenter: parent.verticalCenter
                    //anchors.margins: 10
                    width: parent.width - 160
                    from: 0
                    to: timeRow.totalTime
                    value: timeRow.currentTime
                    MouseArea {
                        id: sliderMouseArea
                        anchors.fill: parent
                        hoverEnabled: true // 启用悬停检测
                        acceptedButtons: Qt.NoButton // 不处理按钮事件，只用于悬停检测
                        cursorShape: containsMouse ? Qt.PointingHandCursor : Qt.ArrowCursor
                        //鼠标进入时显示手柄
                        onEntered: {
                            progressBar.handle.visible = true
                        }
                        onExited: {
                            progressBar.handle.visible = false
                        }
                    }
                    onPressedChanged: {
                        if (pressed) {
                            timeRow.currentTime = value
                        } else {
                            player.setPosition(value)
                            timeRow.currentTime = Qt.binding(() => {
                                                                 return player.position
                                                             })
                        }
                    }

                    // 自定义样式（可选）
                    background: Rectangle {
                        x: progressBar.leftPadding
                        y: progressBar.topPadding + progressBar.availableHeight / 2 - height / 2
                        width: progressBar.availableWidth
                        height: 4
                        radius: 2
                        color: "#949494"

                        Rectangle {
                            width: progressBar.visualPosition * parent.width
                            height: parent.height
                            color: "#ff8232"
                            radius: 2
                        }
                    }

                    handle: Rectangle {
                        x: progressBar.leftPadding + progressBar.visualPosition
                           * progressBar.availableWidth - width / 2
                        y: progressBar.topPadding + progressBar.availableHeight / 2 - height / 2
                        implicitWidth: 20
                        implicitHeight: 20
                        radius: implicitWidth/2
                        color: "#454545"
                        //border.color:
                        border.width: 2
                        visible: true
                        Rectangle{
                            anchors.centerIn: parent
                            implicitWidth: 10
                            implicitHeight: 10
                            color:"#ff8232"
                            radius: implicitWidth/2


                        }
                    }
                }
                Item{
                    anchors.verticalCenter: parent.verticalCenter
                    width: 80
                    height: parent.height
                    Text {
                        id: totalTimeText
                        //anchors.right: parent.right
                        anchors.centerIn: parent
                        text: timeRow.formatTime(timeRow.totalTime)
                        color: "#ffffff"

                    }

                }
                // 总时长显示

            }
            Item{
                width: parent.width
                height: 100
                anchors.bottom: parent.bottom
                Item{
                    id:fileNameItem
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.left: parent.left
                    anchors.leftMargin: 20
                    height: 50
                    width: 100
                    Text {
                        id: fileNameText
                        text: qsTr("text")
                        color: "white"
                        anchors.left: parent.left
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
                Rectangle{
                    width: 36
                    height: 36
                    radius: 3
                    color:openFileMouseArea.containsMouse?Qt.rgba(1,1,1,0.06):"transparent"
                    anchors.left: parent.left
                    anchors.leftMargin: 60
                    anchors.verticalCenter: parent.verticalCenter
                    // ColorOverlay{
                    //     color: openFileMouseArea.containsMouse?Qt.rgba(1,1,1,0.5):"transparent"
                    //     source:parent
                    //     anchors.fill: source
                    // }
                    MouseArea{
                        id:openFileMouseArea
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: containsMouse?Qt.PointingHandCursor:Qt.ArrowCursor
                        onClicked: {
                            fileDialog.open()
                        }
                    }
                    Image {
                        source: "qrc:/Res/playFunc/openfile.svg"
                        sourceSize:"23x23"
                        anchors.centerIn: parent
                        ColorOverlay{
                            color: "#ffffff"
                            source:parent
                            anchors.fill: source

                        }
                    }

                }
                Rectangle{
                    width: 36
                    height: 36
                    radius: 3
                    color:openUrlFileMouseArea.containsMouse?Qt.rgba(1,1,1,0.06):"transparent"
                    anchors.left: parent.left
                    anchors.leftMargin: 120
                    anchors.verticalCenter: parent.verticalCenter
                    // ColorOverlay{
                    //     color: openFileMouseArea.containsMouse?Qt.rgba(1,1,1,0.5):"transparent"
                    //     source:parent
                    //     anchors.fill: source
                    // }
                    MouseArea{
                        id:openUrlFileMouseArea
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: containsMouse?Qt.PointingHandCursor:Qt.ArrowCursor
                        onClicked: {
                            //打开url输入框
                            inputPopup.open()
                        }
                    }
                    Image {
                        source: "qrc:/Res/playFunc/internet.svg"
                        sourceSize:"23x23"
                        anchors.centerIn: parent
                        ColorOverlay{
                            color: "#ffffff"
                            source:parent
                            anchors.fill: source

                        }
                    }
                }

                Row{
                    width: implicitHeight
                    height: 80
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.right:playButton.left
                    anchors.rightMargin: 10
                    layoutDirection: Qt.RightToLeft
                    spacing: 8
                    Rectangle{
                        id:fallbackButton
                        width: 36
                        height: 36
                        radius: 3
                        color:fallbackButtonMouseArea.containsMouse?Qt.rgba(1,1,1,0.06):"transparent"
                        anchors.verticalCenter: parent.verticalCenter
                        visible: window.width >850
                        MouseArea{
                            id:fallbackButtonMouseArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: containsMouse?Qt.PointingHandCursor:Qt.ArrowCursor
                            onClicked: {
                                player.skipBack(timeRow.currentTime)
                            }
                        }
                        Image {
                            source: "qrc:/Res/playFunc/SkipBack10.svg"
                            sourceSize:"20x20"
                            anchors.centerIn: parent
                            ColorOverlay{
                                color: "#ffffff"
                                source:parent
                                anchors.fill: source

                            }
                        }
                    }
                    Rectangle{
                        id:lastButton
                        width: 36
                        height: 36
                        radius: 3
                        color:lastButtonMouseArea.containsMouse?Qt.rgba(1,1,1,0.06):"transparent"
                        anchors.verticalCenter: parent.verticalCenter
                        MouseArea{
                            id:lastButtonMouseArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: containsMouse?Qt.PointingHandCursor:Qt.ArrowCursor
                        }
                        Image {
                            source: "qrc:/Res/playFunc/last.svg"
                            sourceSize:"20x20"
                            anchors.centerIn: parent
                            ColorOverlay{
                                color: "#ffffff"
                                source:parent
                                anchors.fill: source

                            }
                        }



                    }
                    Rectangle{
                        id:modeButton
                        width: 36
                        height: 36
                        radius: 3
                        color:modeButtonMouseArea.containsMouse?Qt.rgba(1,1,1,0.06):"transparent"
                        anchors.verticalCenter: parent.verticalCenter
                        visible: window.width >660

                        MouseArea{
                            id:modeButtonMouseArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: containsMouse?Qt.PointingHandCursor:Qt.ArrowCursor
                        }
                    }

                }
                Item {
                    id:playButton
                    width: 48
                    height: 48
                    anchors.centerIn: parent
                    MouseArea{
                        id:playButtonMouseArea
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: containsMouse?Qt.PointingHandCursor:Qt.ArrowCursor
                        onClicked: {
                            if(player.playing){
                                player.pause()
                            }else{
                                player.play()
                            }
                        }
                    }
                    ConicalGradient {
                        anchors.fill: parent
                        angle: -45
                        horizontalOffset: 0
                        verticalOffset: 0
                        gradient: Gradient {
                            GradientStop { position: 0.0; color: "#FF0000" }  // 红色
                            //GradientStop { position: 0.5; color: "#00FF00" }  // 绿色
                            GradientStop { position: 0.5; color: "#0000FF" }  // 蓝色
                            GradientStop { position: 1.0; color: "#FF0000" }  // 回到红色
                        }
                        source: Rectangle {
                            width: 40
                            height: 40
                            radius: width / 2
                            color: "transparent"
                            border.width: 4
                            anchors.centerIn: parent
                        }
                    }
                    Image {
                        id: playButtonImage
                        source: player.playing?"qrc:/Res/playFunc/pause.svg": "qrc:/Res/playFunc/play.svg"
                        sourceSize: "23x23"
                        anchors.centerIn: parent
                        ColorOverlay{
                            id:colorOver
                            color: "#ffffff"
                            source:playButtonImage
                            anchors.fill: source

                        }
                    }
                }

                Row{
                    width: implicitHeight
                    height: 80
                    anchors.left:playButton.right
                    anchors.leftMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 8
                    Rectangle{
                        id:fastForwardButton
                        width: 36
                        height: 36
                        radius: 3
                        color:fastForwardButtonMouseArea.containsMouse?Qt.rgba(1,1,1,0.06):"transparent"
                        anchors.verticalCenter: parent.verticalCenter
                        visible: window.width >850
                        Image {
                            source: "qrc:/Res/playFunc/SkipForward10.svg"
                            sourceSize:"20x20"
                            anchors.centerIn: parent
                            ColorOverlay{
                                color: "#ffffff"
                                source:parent
                                anchors.fill: source

                            }
                        }
                        MouseArea{
                            id:fastForwardButtonMouseArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: containsMouse?Qt.PointingHandCursor:Qt.ArrowCursor
                            onClicked: {
                                player.skipForward(timeRow.currentTime)
                            }
                        }
                    }
                    Rectangle{
                        id:nextButton
                        width: 36
                        height: 36
                        radius: 3
                        color:nextButtonMouseArea.containsMouse?Qt.rgba(1,1,1,0.06):"transparent"
                        anchors.verticalCenter: parent.verticalCenter
                        MouseArea{
                            id:nextButtonMouseArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: containsMouse?Qt.PointingHandCursor:Qt.ArrowCursor
                        }
                        Image {
                            source: "qrc:/Res/playFunc/next.svg"
                            sourceSize:"20x20"
                            anchors.centerIn: parent
                            ColorOverlay{
                                color: "#ffffff"
                                source:parent
                                anchors.fill: source

                            }
                        }

                    }
                    Rectangle{
                        id:repeatButton
                        width: 36
                        height: 36
                        radius: 3
                        color:repeatButtonMouseArea.containsMouse?Qt.rgba(1,1,1,0.06):"transparent"
                        anchors.verticalCenter: parent.verticalCenter
                        visible: window.width >660
                        MouseArea{
                            id:repeatButtonMouseArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: containsMouse?Qt.PointingHandCursor:Qt.ArrowCursor
                            onClicked: {
                                //0-1.5
                                player.setSpeed(1.5);
                            }
                        }

                    }

                }
            }


        }


    }

    //文件对话框
    FileDialog {
        id: fileDialog
        title: "选择媒体文件"
        nameFilters: ["媒体文件 (*.mp4 *.avi *.mkv *.mov *.mp3 *.wav)"]
        onAccepted:{
            player.open(selectedFile)
        }
    }
    MessagePopup {
        anchors.horizontalCenter: parent.horizontalCenter
        id: messagePopup
    }
    Popup {
        id: inputPopup
        // 2. 设置弹出位置和大小（这里设置为居中）
        x: (parent.width - width) / 2
        y: (parent.height - height) / 2
        width: 480
        height: 150
        modal: true // 模态：弹出时背景变暗并阻止其他交互
        dim: true   // 启用模态背景变暗效果
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside // 按ESC或点击外部关闭

        // 3. 弹出框的内容
        background: Rectangle {
            color:Qt.rgba(0.2, 0.2, 0.2, 0.4)
            radius: 10
            border.color: "#cccccc"
        }
        Row {
            height: 60
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.margins: 15
            spacing: 15
            Label {
                text: "网络串流地址："
                font.bold: true
                color: "white"
                font.family: "微软雅黑"
                font.pixelSize: 15
                anchors.verticalCenter: parent.verticalCenter
            }
            TextField {
                id: popupTextField
                width: 300
                placeholderText: ""
                anchors.verticalCenter: parent.verticalCenter
                // 弹出后自动聚焦
                Component.onCompleted: if(inputPopup.visible) forceActiveFocus()
            }

        }
        Row{
            height: 50
            anchors.bottom:parent.bottom
            anchors.right: parent.right
            anchors.rightMargin:20
            spacing: 10
            Rectangle{
                id:cancelButton
                width: 60
                height: 36
                radius: 3
                border.color:cancelButtonMouseArea.containsMouse?"#cccccc":"transparent"
                border.width:1
                color:"#3c404d"
                anchors.verticalCenter: parent.verticalCenter
                Text {
                    anchors.centerIn: parent
                    color: "white"
                    font.family: "微软雅黑"
                    text: qsTr("取消")
                }
                MouseArea{
                    id:cancelButtonMouseArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: containsMouse?Qt.PointingHandCursor:Qt.ArrowCursor
                    onClicked: {
                        inputPopup.close()
                    }
                }
            }
            Rectangle{
                id:confirmButton
                width: 60
                height: 36
                radius: 3
                border.color:confirmButtonMouseArea.containsMouse?"#cccccc":"transparent"
                border.width:1
                color:"#3c404d"
                anchors.verticalCenter: parent.verticalCenter
                Text {
                    anchors.centerIn: parent
                    text: qsTr("确定")
                    color: "white"
                    font.family: "微软雅黑"
                }
                MouseArea{
                    id:confirmButtonMouseArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: containsMouse?Qt.PointingHandCursor:Qt.ArrowCursor
                    onClicked: {

                        inputPopup.close()
                        player.open(popupTextField.text)

                    }

                }
            }

        }

            // 4. 【关键】为弹出过程添加“跳出来”动画
            enter: Transition {
                // 缩放动画：从0缩放到1
                ScaleAnimator {
                    from: 0
                    to: 1
                    duration: 200
                    easing.type: Easing.OutBack // 使用OutBack缓动曲线，有“弹跳”效果
                }
                // 可同时添加淡入动画
                OpacityAnimator {
                    from: 0
                    to: 1
                    duration: 150
                }
            }

            // 5. （可选）为关闭过程添加动画
            exit: Transition {
                ScaleAnimator { from: 1; to: 0; duration: 150; }
                OpacityAnimator { from: 1; to: 0; duration: 150; }
            }

            // 6. 每次打开时，清空并聚焦输入框
            onOpened: {
               // popupTextField.text = ""
                popupTextField.forceActiveFocus()
            }
        }

}
