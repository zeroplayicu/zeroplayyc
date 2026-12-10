import QtQuick 2.9
import QtQuick.Controls 2.2
import QtQuick.Layouts 1.3
import QtQuick.Window 2.2
import QtQuick.Controls.Material 2.2

import ComputerManager 1.0
import SdlGamepadKeyNavigation 1.0
import Zeroplay 1.0
import "."

// zeroplay 控制端首页：账号登录 + 我的设备列表
Item {
    id: home
    objectName: qsTr("我的设备")
    readonly property bool zeroHeader: true
    focus: true
    activeFocusOnTab: true

    property string pendingAddr: ""
    property string pendingName: ""

    // 0 = 我的设备（控制别人）  1 = 本机被控（被别人控）
    // 被控模式启动（ZEROPLAY_HOST_MODE=1）时直接打开被控页
    property int tab: Host.startOnHostPage ? 1 : 0

    readonly property color bgDeep: "#15161b"
    readonly property color bgCard: "#1e2029"
    readonly property color bgCardHover: "#262a36"
    readonly property color accent: "#5b7cfa"
    readonly property color accent2: "#8b5cf6"
    readonly property color textMain: "#f2f4f8"
    readonly property color textSub: "#8b90a3"
    readonly property color okGreen: "#3ecf8e"

    // 连接结果处理
    // 统一连接入口：键盘回车与鼠标点击都走这里
    function connectIndex(index) {
        if (index < 0 || index >= Account.deviceCount) {
            return
        }
        var d = Account.devices[index]

        if (!d.online) {
            connectError.text = qsTr("「%1」当前离线").arg(d.name)
            connectError.open()
            return
        }
        if (!d.ctrl) {
            connectError.text = qsTr("「%1」不是电脑被控端，无法远程桌面").arg(d.name)
            connectError.open()
            return
        }

        var addr = Account.deviceAddress(index)
        if (addr === "") {
            connectError.text = qsTr("「%1」还没有上报可直连地址。\n请确认被控端已启动 zeroplay 服务。").arg(d.name)
            connectError.open()
            return
        }

        home.pendingAddr = addr
        home.pendingName = d.name
        ComputerManager.addNewHostManually(addr)
    }

    Connections {
        target: ComputerManager

        function onComputerAddCompleted(success, detectedPortBlocking) {
            if (home.pendingAddr === "") {
                return
            }
            var addr = home.pendingAddr
            home.pendingAddr = ""

            if (success) {
                StackView.view.push("qrc:/gui/PcView.qml")
            } else {
                connectError.text = qsTr("无法连接到「%1」。\n请确认被控端已开机、Sunshine 服务正在运行，且两台设备在同一网络或已开启转发。").arg(home.pendingName)
                connectError.open()
            }
        }
    }

    // 登录/登出状态变化时刷新
    Connections {
        target: Account

        function onLoginSucceeded() {
            Account.refresh()
        }

        function onLoginFailed(error) {
            loginError.text = error
            loginError.open()
        }
    }

    Timer {
        id: refreshTimer
        interval: 15000
        repeat: true
        running: Account.loggedIn && home.visible
        onTriggered: Account.refresh()
    }

    Rectangle {
        anchors.fill: parent
        color: home.bgDeep
    }

    // ===== 顶部品牌栏 =====
    Rectangle {
        id: topBar
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: 64
        color: "#191b22"

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 1
            color: "#282b36"
        }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 24
            anchors.rightMargin: 20
            spacing: 14

            // 品牌标记
            Rectangle {
                width: 34
                height: 34
                radius: 9
                gradient: Gradient {
                    GradientStop { position: 0.0; color: home.accent }
                    GradientStop { position: 1.0; color: home.accent2 }
                }
                Text {
                    anchors.centerIn: parent
                    text: "Z"
                    color: "white"
                    font.pixelSize: 20
                    font.bold: true
                }
            }

            ColumnLayout {
                spacing: 0
                Text {
                    text: "zeroplay"
                    color: home.textMain
                    font.pixelSize: 17
                    font.bold: true
                }
                Text {
                    text: qsTr("远程控制")
                    color: home.textSub
                    font.pixelSize: 11
                }
            }

            Item { Layout.fillWidth: true }

            // 控制端 / 被控端 双身份切换
            RowLayout {
                spacing: 4
                visible: Account.loggedIn

                Repeater {
                    model: [qsTr("我的设备"), qsTr("本机被控")]

                    delegate: Rectangle {
                        width: tabLabel.implicitWidth + 30
                        height: 32
                        radius: 16
                        color: home.tab === index ? "#262b3a" : "transparent"

                        Text {
                            id: tabLabel
                            anchors.centerIn: parent
                            text: modelData
                            color: home.tab === index ? home.textMain : home.textSub
                            font.pixelSize: 13
                            font.bold: home.tab === index
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: home.tab = index
                        }
                    }
                }

                Rectangle {
                    width: 1
                    height: 18
                    color: "#2b2f3d"
                    Layout.leftMargin: 6
                    Layout.rightMargin: 6
                }
            }

            // 局域网主机入口
            Button {
                text: qsTr("局域网主机")
                flat: true
                focusPolicy: Qt.NoFocus
                palette.buttonText: home.textSub
                onClicked: StackView.view.push("qrc:/gui/PcView.qml")
            }

            // 设置
            Button {
                text: qsTr("设置")
                flat: true
                focusPolicy: Qt.NoFocus
                palette.buttonText: home.textSub
                onClicked: StackView.view.push("qrc:/gui/SettingsView.qml")
            }

            // 账号区
            RowLayout {
                spacing: 8
                visible: Account.loggedIn

                Rectangle {
                    width: 8
                    height: 8
                    radius: 4
                    color: Account.busy ? "#f0b429" : home.okGreen
                }

                Text {
                    text: Account.userName
                    color: home.textMain
                    font.pixelSize: 13
                }

                Button {
                    text: qsTr("退出")
                    flat: true
                    palette.buttonText: home.textSub
                    onClicked: logoutConfirm.open()
                }
            }
        }
    }

    // ===== 未登录：登录卡片 =====
    Item {
        id: loginPane
        property bool registerMode: false
        Component.onCompleted: userField.forceActiveFocus()
        anchors.top: topBar.bottom
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        visible: !Account.loggedIn

        Rectangle {
            anchors.centerIn: parent
            width: 380
            height: loginCol.implicitHeight + 72
            radius: 16
            color: home.bgCard
            border.color: "#2b2f3d"
            border.width: 1

            ColumnLayout {
                id: loginCol
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 36
                spacing: 14

                Text {
                    text: loginPane.registerMode ? qsTr("创建 zeroplay 账号") : qsTr("登录 zeroplay 账号")
                    color: home.textMain
                    font.pixelSize: 20
                    font.bold: true
                    Layout.alignment: Qt.AlignHCenter
                }

                Text {
                    text: loginPane.registerMode
                          ? qsTr("用户名 3-20 位字母或数字，密码至少 6 位")
                          : qsTr("登录后即可看到你账号下的全部设备")
                    color: home.textSub
                    font.pixelSize: 12
                    Layout.alignment: Qt.AlignHCenter
                }

                Item { height: 6 }

                TextField {
                    id: userField
                    Layout.fillWidth: true
                    placeholderText: qsTr("用户名")
                    selectByMouse: true
                    font.pixelSize: 14
                    background: Rectangle {
                        radius: 8
                        color: "#14151b"
                        border.color: userField.activeFocus ? home.accent : "#2b2f3d"
                        border.width: 1
                    }
                    Keys.onReturnPressed: passField.forceActiveFocus()
                }

                TextField {
                    id: passField
                    Layout.fillWidth: true
                    placeholderText: qsTr("密码")
                    echoMode: TextInput.Password
                    selectByMouse: true
                    font.pixelSize: 14
                    background: Rectangle {
                        radius: 8
                        color: "#14151b"
                        border.color: passField.activeFocus ? home.accent : "#2b2f3d"
                        border.width: 1
                    }
                    Keys.onReturnPressed: doLogin()
                }

                TextField {
                    id: serverField
                    Layout.fillWidth: true
                    text: Account.serverUrl
                    placeholderText: qsTr("服务器地址")
                    selectByMouse: true
                    font.pixelSize: 12
                    color: home.textSub
                    background: Rectangle {
                        radius: 8
                        color: "#14151b"
                        border.color: serverField.activeFocus ? home.accent : "#2b2f3d"
                        border.width: 1
                    }
                    onEditingFinished: Account.serverUrl = text
                }

                Button {
                    Layout.fillWidth: true
                    Layout.topMargin: 6
                    height: 42
                    enabled: !Account.busy && userField.text.length > 0 && passField.text.length > 0
                    onClicked: loginPane.registerMode ? doRegister() : doLogin()

                    background: Rectangle {
                        radius: 8
                        color: parent.enabled ? home.accent : "#33384a"
                    }

                    contentItem: Text {
                        text: Account.busy
                              ? (loginPane.registerMode ? qsTr("创建中…") : qsTr("登录中…"))
                              : (loginPane.registerMode ? qsTr("注 册") : qsTr("登 录"))
                        color: "white"
                        font.pixelSize: 14
                        font.bold: true
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: loginPane.registerMode ? qsTr("已有账号？去登录") : qsTr("还没有账号？立即注册")
                    color: home.accent
                    font.pixelSize: 12
                    font.underline: true

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            Account.clearError()
                            loginPane.registerMode = !loginPane.registerMode
                        }
                    }
                }

                Text {
                    visible: Account.errorText.length > 0
                    text: Account.errorText
                    color: "#ff6b6b"
                    font.pixelSize: 12
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
            }
        }

        function doLogin() {
            Account.serverUrl = serverField.text
            Account.login(userField.text, passField.text)
        }

        function doRegister() {
            Account.serverUrl = serverField.text
            Account.registerAccount(userField.text, passField.text)
        }

        Keys.onReturnPressed: doLogin()

        onVisibleChanged: if (visible) userField.forceActiveFocus()
    }

    // ===== 已登录：设备列表 =====
    Item {
        id: devicePane
        anchors.top: topBar.bottom
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        visible: Account.loggedIn && home.tab === 0

        ColumnLayout {
            anchors.fill: parent
            anchors.leftMargin: 28
            anchors.rightMargin: 28
            anchors.topMargin: 20
            spacing: 12

            RowLayout {
                Layout.fillWidth: true

                Text {
                    text: qsTr("我的设备")
                    color: home.textMain
                    font.pixelSize: 18
                    font.bold: true
                }

                Text {
                    text: Account.deviceCount > 0 ? qsTr("%1 台").arg(Account.deviceCount) : ""
                    color: home.textSub
                    font.pixelSize: 12
                }

                Item { Layout.fillWidth: true }

                BusyIndicator {
                    running: Account.busy
                    visible: Account.busy
                    width: 20
                    height: 20
                }

                Button {
                    text: qsTr("刷新")
                    flat: true
                    palette.buttonText: home.accent
                    onClicked: Account.refresh()
                }
            }

            // 空状态
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true
                visible: Account.deviceCount === 0

                ColumnLayout {
                    anchors.centerIn: parent
                    spacing: 8

                    Rectangle {
                        width: 64
                        height: 64
                        radius: 32
                        color: "#20222c"
                        Layout.alignment: Qt.AlignHCenter

                        Rectangle {
                            anchors.centerIn: parent
                            anchors.verticalCenterOffset: -3
                            width: 26
                            height: 18
                            radius: 3
                            color: "transparent"
                            border.color: "#4a5064"
                            border.width: 2

                            Rectangle {
                                anchors.horizontalCenter: parent.horizontalCenter
                                anchors.top: parent.bottom
                                anchors.topMargin: 2
                                width: 10
                                height: 2
                                color: "#4a5064"
                            }
                        }
                    }

                    Text {
                        text: Account.busy ? qsTr("正在加载设备…") : qsTr("还没有设备")
                        color: home.textMain
                        font.pixelSize: 15
                        Layout.alignment: Qt.AlignHCenter
                    }

                    Text {
                        text: qsTr("在被控电脑上运行 zeroplay 被控端\n并登录同一账号即可出现在这里")
                        color: home.textSub
                        font.pixelSize: 12
                        horizontalAlignment: Text.AlignHCenter
                        Layout.alignment: Qt.AlignHCenter
                    }
                }
            }

            GridView {
                id: deviceGrid
                Layout.fillWidth: true
                Layout.fillHeight: true
                visible: Account.deviceCount > 0
                cellWidth: 268
                cellHeight: 158
                clip: true
                focus: true
                boundsBehavior: Flickable.StopAtBounds
                currentIndex: Account.deviceCount > 0 ? 0 : -1

                model: Account.devices

                Keys.onReturnPressed: home.connectIndex(currentIndex)
                Keys.onEnterPressed: home.connectIndex(currentIndex)

                delegate: Item {
                    width: deviceGrid.cellWidth
                    height: deviceGrid.cellHeight

                    Rectangle {
                        id: card
                        anchors.fill: parent
                        anchors.margins: 6
                        radius: 12
                        color: (hoverArea.containsMouse || deviceGrid.currentIndex === index)
                               ? home.bgCardHover : home.bgCard
                        border.color: deviceGrid.currentIndex === index
                                      ? home.accent
                                      : (hoverArea.containsMouse ? "#3d4256" : "#282c38")
                        border.width: deviceGrid.currentIndex === index ? 1.6 : 1

                        Behavior on color { ColorAnimation { duration: 120 } }

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 14
                            spacing: 6

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 10

                                // 设备图标：纯几何绘制，不依赖 emoji 字体
                                Rectangle {
                                    width: 38
                                    height: 38
                                    radius: 10
                                    color: modelData.online ? "#243247" : "#23252e"

                                    Rectangle {
                                        id: screenBody
                                        anchors.centerIn: parent
                                        anchors.verticalCenterOffset: modelData.os === "android" ? 0 : -3
                                        width: modelData.os === "android" ? 12 : 21
                                        height: modelData.os === "android" ? 20 : 14
                                        radius: 2
                                        color: "transparent"
                                        border.width: 1.6
                                        border.color: modelData.online ? "#7d9bff" : "#5a6070"

                                        Rectangle {
                                            anchors.fill: parent
                                            anchors.margins: 2.5
                                            radius: 1
                                            color: modelData.online ? "#5b7cfa" : "#3a3f4d"
                                            opacity: 0.55
                                        }
                                    }

                                    Rectangle {
                                        visible: modelData.os !== "android"
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        anchors.top: screenBody.bottom
                                        anchors.topMargin: 2
                                        width: 9
                                        height: 1.6
                                        radius: 0.8
                                        color: modelData.online ? "#7d9bff" : "#5a6070"
                                    }
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 1

                                    Text {
                                        Layout.fillWidth: true
                                        text: modelData.name
                                        color: home.textMain
                                        font.pixelSize: 14
                                        font.bold: true
                                        elide: Text.ElideRight
                                    }

                                    Text {
                                        text: Account.deviceOsText(index)
                                        color: home.textSub
                                        font.pixelSize: 11
                                    }
                                }

                                // 在线状态点
                                Rectangle {
                                    width: 8
                                    height: 8
                                    radius: 4
                                    color: modelData.online ? home.okGreen : "#4a4f60"
                                }
                            }

                            Item { Layout.fillHeight: true }

                            RowLayout {
                                Layout.fillWidth: true

                                Text {
                                    text: Account.deviceCodeText(index)
                                    color: modelData.online ? home.textMain : home.textSub
                                    font.pixelSize: 16
                                    font.family: "monospace"
                                    font.letterSpacing: 1
                                }

                                Item { Layout.fillWidth: true }

                                Rectangle {
                                    width: 62
                                    height: 28
                                    radius: 6
                                    color: modelData.online && modelData.ctrl
                                           ? (hoverArea.containsMouse ? "#6d8bff" : home.accent)
                                           : "#2c303c"

                                    Text {
                                        anchors.centerIn: parent
                                        text: !modelData.online ? qsTr("离线")
                                              : (modelData.ctrl ? qsTr("连接") : qsTr("不可控"))
                                        color: "white"
                                        font.pixelSize: 12
                                        font.bold: true
                                    }
                                }
                            }
                        }

                        MouseArea {
                            id: hoverArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                deviceGrid.currentIndex = index
                                home.connectIndex(index)
                            }
                        }
                    }
                }
            }

            Text {
                Layout.fillWidth: true
                text: Account.statusText
                color: home.textSub
                font.pixelSize: 11
                elide: Text.ElideRight
            }
        }
    }

    // ===== 本机被控（同一个程序的另一半身份） =====
    Loader {
        id: hostPane
        anchors.top: topBar.bottom
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        visible: Account.loggedIn && home.tab === 1
        active: Account.loggedIn && home.tab === 1
        source: "qrc:/gui/ZeroHostView.qml"
    }

    // 账号状态同步给被控模块：登录后自动开启被控、登出自动关闭
    function syncHost() {
        Host.serverUrl = Account.serverUrl
        Host.token = Account.token
        Host.syncWithAccount()
    }

    Connections {
        target: Account
        function onAccountChanged() { home.syncHost() }
    }

    Component.onCompleted: syncHost()

    // ===== 对话框 =====
    Dialog {
        id: connectError
        property alias text: connectErrorLabel.text
        modal: true
        anchors.centerIn: parent
        width: 380
        standardButtons: Dialog.Ok

        contentItem: Text {
            id: connectErrorLabel
            color: home.textMain
            wrapMode: Text.WordWrap
            font.pixelSize: 13
        }

        background: Rectangle {
            radius: 12
            color: home.bgCard
            border.color: "#2b2f3d"
        }
    }

    Dialog {
        id: loginError
        property alias text: loginErrorLabel.text
        modal: true
        anchors.centerIn: parent
        width: 340
        standardButtons: Dialog.Ok

        contentItem: Text {
            id: loginErrorLabel
            color: "#ff8080"
            wrapMode: Text.WordWrap
            font.pixelSize: 13
        }

        background: Rectangle {
            radius: 12
            color: home.bgCard
            border.color: "#2b2f3d"
        }
    }

    Dialog {
        id: logoutConfirm
        modal: true
        anchors.centerIn: parent
        title: qsTr("退出登录")
        width: 320
        standardButtons: Dialog.Yes | Dialog.No

        contentItem: Text {
            text: qsTr("确定要退出当前账号吗？")
            color: home.textMain
            font.pixelSize: 13
        }

        background: Rectangle {
            radius: 12
            color: home.bgCard
            border.color: "#2b2f3d"
        }

        onAccepted: Account.logout()
    }
}
