import QtQuick 2.9
import QtQuick.Controls 2.2
import QtQuick.Layouts 1.3
import QtQuick.Window 2.2
import QtQuick.Controls.Material 2.2

import Zeroplay 1.0
import "."

// 本机被控页：这台电脑被别人远程控制
Item {
    id: hostPage
    objectName: qsTr("本机被控")

    readonly property color bgDeep: "#15161b"
    readonly property color bgCard: "#1e2029"
    readonly property color bgInner: "#14151b"
    readonly property color accent: "#5b7cfa"
    readonly property color accent2: "#8b5cf6"
    readonly property color textMain: "#f2f4f8"
    readonly property color textSub: "#8b90a3"
    readonly property color okGreen: "#3ecf8e"
    readonly property color warnAmber: "#f0b429"

    property bool showLog: false

    Connections {
        target: Host
        function onNotify(text) {
            toast.text = text
            toast.open()
        }
    }

    Rectangle {
        anchors.fill: parent
        color: hostPage.bgDeep
    }

    Flickable {
        anchors.fill: parent
        anchors.leftMargin: 28
        anchors.rightMargin: 28
        anchors.topMargin: 22
        contentWidth: width
        contentHeight: contentCol.implicitHeight + 30
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: contentCol
            width: parent.width
            spacing: 16

            // ===== 标题 =====
            ColumnLayout {
                spacing: 4

                Text {
                    text: qsTr("本机被控")
                    color: hostPage.textMain
                    font.pixelSize: 20
                    font.bold: true
                }

                Text {
                    text: qsTr("开启后，其他设备可以用下面的设备码远程控制这台电脑")
                    color: hostPage.textSub
                    font.pixelSize: 12
                }
            }

            // ===== 主卡片 =====
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 208
                radius: 14
                color: hostPage.bgCard
                border.color: Host.running ? "#33406b" : "#282c38"
                border.width: 1

                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 22
                    spacing: 24

                    // 左：开关 + 状态
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignVCenter
                        spacing: 10

                        RowLayout {
                            spacing: 12

                            // 自绘大开关
                            Rectangle {
                                id: toggleTrack
                                width: 62
                                height: 32
                                radius: 16
                                color: Host.running ? hostPage.accent : "#33384a"
                                Behavior on color { ColorAnimation { duration: 140 } }

                                Rectangle {
                                    id: knob
                                    width: 26
                                    height: 26
                                    radius: 13
                                    y: 3
                                    x: Host.running ? toggleTrack.width - width - 3 : 3
                                    color: "white"
                                    Behavior on x { NumberAnimation { duration: 140; easing.type: Easing.OutCubic } }
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: Host.setEnabled(!Host.running)
                                }
                            }

                            Text {
                                text: Host.running ? qsTr("已开启") : qsTr("已关闭")
                                color: Host.running ? hostPage.okGreen : hostPage.textSub
                                font.pixelSize: 15
                                font.bold: true
                            }

                            BusyIndicator {
                                running: Host.busy
                                visible: Host.busy
                                width: 18
                                height: 18
                            }
                        }

                        Text {
                            text: Host.stateText
                            color: hostPage.textMain
                            font.pixelSize: 14
                            font.bold: true
                        }

                        Text {
                            Layout.fillWidth: true
                            text: Host.subText
                            color: hostPage.textSub
                            font.pixelSize: 12
                            wrapMode: Text.WordWrap
                        }

                        Item { Layout.fillHeight: true }

                        // 状态小标签
                        RowLayout {
                            spacing: 8

                            Rectangle {
                                height: 24
                                radius: 12
                                color: "#1a1d26"
                                border.color: "#2b2f3d"
                                width: sunTag.implicitWidth + 22

                                Text {
                                    id: sunTag
                                    anchors.centerIn: parent
                                    text: Host.sunshineReady ? qsTr("串流服务 在线") : qsTr("串流服务 未就绪")
                                    color: Host.sunshineReady ? hostPage.okGreen : hostPage.textSub
                                    font.pixelSize: 11
                                }
                            }

                            Rectangle {
                                height: 24
                                radius: 12
                                color: "#1a1d26"
                                border.color: "#2b2f3d"
                                width: lanTag.implicitWidth + 22

                                Text {
                                    id: lanTag
                                    anchors.centerIn: parent
                                    text: Host.localAddr.length > 0 ? Host.localAddr : qsTr("无局域网地址")
                                    color: hostPage.textSub
                                    font.pixelSize: 11
                                    font.family: "monospace"
                                }
                            }
                        }
                    }

                    // 分隔线
                    Rectangle {
                        width: 1
                        Layout.fillHeight: true
                        Layout.topMargin: 6
                        Layout.bottomMargin: 6
                        color: "#282c38"
                    }

                    // 右：设备码 + 协助密码
                    ColumnLayout {
                        Layout.preferredWidth: 300
                        Layout.fillHeight: true
                        spacing: 8

                        Text {
                            text: qsTr("设备码")
                            color: hostPage.textSub
                            font.pixelSize: 12
                        }

                        Text {
                            text: Host.deviceCode.length > 0 ? Host.deviceCode : "— — — — — — — — —"
                            color: Host.deviceCode.length > 0 ? hostPage.textMain : hostPage.textSub
                            font.pixelSize: 30
                            font.family: "monospace"
                            font.letterSpacing: 3
                            font.bold: true
                        }

                        Item { height: 4 }

                        RowLayout {
                            spacing: 10

                            Text {
                                text: qsTr("协助密码")
                                color: hostPage.textSub
                                font.pixelSize: 12
                            }

                            Text {
                                text: Host.accessCode
                                color: hostPage.textMain
                                font.pixelSize: 16
                                font.family: "monospace"
                                font.letterSpacing: 2
                            }

                            Button {
                                text: qsTr("换一个")
                                flat: true
                                focusPolicy: Qt.NoFocus
                                palette.buttonText: hostPage.textSub
                                font.pixelSize: 11
                                onClicked: Host.regenerateAccessCode()
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            text: qsTr("不同账号的人需要这个密码才能连上")
                            color: hostPage.textSub
                            font.pixelSize: 11
                            wrapMode: Text.WordWrap
                        }

                        Item { Layout.fillHeight: true }

                        Text {
                            Layout.fillWidth: true
                            text: Host.running ? qsTr("等待控制端连接…") : qsTr("开启后立即可被连接")
                            color: Host.running ? hostPage.okGreen : hostPage.textSub
                            font.pixelSize: 11
                        }
                    }
                }
            }

            // ===== 开关提示卡 =====
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 76
                radius: 12
                color: "#1a1d26"
                border.color: "#262a36"
                border.width: 1

                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 18
                    spacing: 14

                    Rectangle {
                        width: 36
                        height: 36
                        radius: 10
                        color: "#232838"

                        Rectangle {
                            anchors.centerIn: parent
                            width: 16
                            height: 16
                            radius: 8
                            color: "transparent"
                            border.color: hostPage.accent
                            border.width: 2

                            Rectangle {
                                anchors.centerIn: parent
                                width: 6
                                height: 6
                                radius: 3
                                color: hostPage.accent
                            }
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2

                        Text {
                            text: qsTr("这台电脑的名称")
                            color: hostPage.textSub
                            font.pixelSize: 11
                        }

                        Text {
                            text: Host.hostName
                            color: hostPage.textMain
                            font.pixelSize: 13
                        }
                    }

                    Text {
                        text: qsTr("控制端「我的设备」里看到的就是这个名字")
                        color: hostPage.textSub
                        font.pixelSize: 11
                    }
                }
            }

            // ===== 运行日志 =====
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: hostPage.showLog ? 168 : 44
                radius: 12
                color: "#1a1d26"
                border.color: "#262a36"
                border.width: 1
                Behavior on Layout.preferredHeight { NumberAnimation { duration: 140 } }
                clip: true

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 8

                    RowLayout {
                        Layout.fillWidth: true

                        Text {
                            text: qsTr("运行日志")
                            color: hostPage.textMain
                            font.pixelSize: 12
                            font.bold: true
                        }

                        Item { Layout.fillWidth: true }

                        Button {
                            text: hostPage.showLog ? qsTr("收起") : qsTr("展开")
                            flat: true
                            focusPolicy: Qt.NoFocus
                            palette.buttonText: hostPage.accent
                            font.pixelSize: 11
                            onClicked: hostPage.showLog = !hostPage.showLog
                        }
                    }

                    ScrollView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        visible: hostPage.showLog
                        clip: true

                        TextArea {
                            readOnly: true
                            text: Host.logText
                            color: "#9aa0b5"
                            font.pixelSize: 10
                            font.family: "monospace"
                            wrapMode: TextArea.WrapAnywhere
                            selectByMouse: true
                            background: Rectangle { color: hostPage.bgInner; radius: 6 }
                        }
                    }
                }
            }
        }
    }

    Dialog {
        id: toast
        property alias text: toastLabel.text
        modal: false
        anchors.centerIn: parent
        width: 320
        standardButtons: Dialog.Ok

        contentItem: Text {
            id: toastLabel
            color: hostPage.textMain
            wrapMode: Text.WordWrap
            font.pixelSize: 13
        }

        background: Rectangle {
            radius: 12
            color: hostPage.bgCard
            border.color: "#2b2f3d"
        }
    }
}
