import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Doodle 1.0

ApplicationWindow {
    id: win
    visible: true
    width: 1280
    height: 820
    minimumWidth: 640
    minimumHeight: 480
    title: "Doodle"
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool typingFocused: askDialog.opened || renameDialog.opened

    // Window-scoped keyboard shortcuts (disabled while a dialog is open)
    Shortcut { sequences: [StandardKey.Undo]; enabled: !typingFocused; onActivated: backend.undo() }
    Shortcut { sequences: [StandardKey.Redo, "Ctrl+Shift+Z"]; enabled: !typingFocused; onActivated: backend.redo() }
    Shortcut { sequence: "D"; enabled: !typingFocused && !backend.presenting; onActivated: openAskDialog() }
    Shortcut { sequence: "P"; enabled: !typingFocused; onActivated: backend.togglePresent() }
    Shortcut { sequence: "0"; enabled: !typingFocused; onActivated: backend.setZoom(1.0) }
    Shortcut { sequence: "1"; enabled: !typingFocused && !backend.presenting; onActivated: backend.setTool("pen") }
    Shortcut { sequence: "2"; enabled: !typingFocused && !backend.presenting; onActivated: backend.setTool("fine") }
    Shortcut { sequence: "3"; enabled: !typingFocused && !backend.presenting; onActivated: backend.setTool("marker") }
    Shortcut { sequence: "4"; enabled: !typingFocused && !backend.presenting; onActivated: backend.setTool("eraser") }
    Shortcut { sequence: "5"; enabled: !typingFocused && !backend.presenting; onActivated: backend.setTool("laser") }
    Shortcut {
        sequence: "Escape"
        onActivated: {
            if (backend.busy) backend.interruptAsk()
            else if (backend.presenting) backend.togglePresent()
            else if (askDialog.opened) askDialog.close()
            else if (renameDialog.opened) renameDialog.close()
        }
    }
    Shortcut { sequence: "Ctrl+Q"; onActivated: Qt.quit() }

    function openAskDialog() {
        backend.identifyAgents()
        askDialog.open()
        promptField.forceActiveFocus()
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Top header bar
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 50
            visible: !backend.presenting
            color: Qt.rgba(theme.background.r, theme.background.g, theme.background.b, 0.96)

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.12)
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                spacing: 10

                Text {
                    text: "Doodle"
                    color: theme.accent
                    font.pixelSize: 16
                    font.bold: true
                }

                ToolButton {
                    text: backend.name
                    font.pixelSize: 14
                    Material.roundedScale: theme.radius
                    onClicked: {
                        renameField.text = backend.name
                        renameDialog.open()
                        renameField.forceActiveFocus()
                    }
                }

                Item { Layout.fillWidth: true }

                Button {
                    id: drawBtn
                    text: backend.agentsEnabled ? "Draw (D)" : "Quick draw (D)"
                    enabled: !backend.busy
                    leftPadding: 14
                    rightPadding: 14
                    background: Rectangle {
                        radius: Math.min(6, theme.radius)
                        color: drawBtn.enabled
                               ? (drawBtn.pressed ? Qt.darker(theme.accent, 1.15) : theme.accent)
                               : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.16)
                    }
                    contentItem: Text {
                        text: drawBtn.text
                        color: drawBtn.enabled ? theme.accentForeground : theme.foreground
                        font.pixelSize: 13
                        font.bold: true
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    onClicked: openAskDialog()
                }

                Rectangle {
                    radius: Math.min(4, theme.radius)
                    color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.08)
                    implicitHeight: 28
                    implicitWidth: statusRow.implicitWidth + 16
                    RowLayout {
                        id: statusRow
                        anchors.centerIn: parent
                        spacing: 6
                        Rectangle {
                            Layout.preferredWidth: 8
                            Layout.preferredHeight: 8
                            radius: 4
                            color: backend.saveFailed ? theme.warn : theme.green
                        }
                        Text {
                            text: backend.statusText
                            color: theme.foreground
                            font.pixelSize: 12
                        }
                    }
                }

                ToolButton {
                    text: "Export"
                    Material.roundedScale: theme.radius
                    onClicked: exportMenu.open()
                    Menu {
                        id: exportMenu
                        y: parent.height
                        MenuItem { text: "PNG image"; onTriggered: backend.exportPng() }
                        MenuItem { text: "SVG drawing"; onTriggered: backend.exportSvg() }
                    }
                }

                ToolButton {
                    text: "Present"
                    Material.roundedScale: theme.radius
                    onClicked: backend.togglePresent()
                }

                ToolButton {
                    text: "⋯"
                    font.pixelSize: 18
                    Material.roundedScale: theme.radius
                    onClicked: moreMenu.open()
                    Menu {
                        id: moreMenu
                        y: parent.height
                        MenuItem {
                            text: backend.paper === "night" ? "Light paper" : "Tokyo Night"
                            onTriggered: backend.togglePaper()
                        }
                        MenuItem {
                            text: "Clear ink"
                            onTriggered: backend.clearInk()
                        }
                        MenuSeparator {}
                        MenuItem {
                            text: "Close Doodle"
                            onTriggered: Qt.quit()
                        }
                    }
                }
            }
        }

        // Main drawing canvas
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            BoardCanvas {
                id: canvas
                anchors.fill: parent
                anchors.margins: backend.presenting ? 0 : 14
                bridge: backend
            }

            // Streaming / drawing busy banner
            Rectangle {
                visible: backend.busy
                anchors.top: parent.top
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.topMargin: 12
                radius: Math.min(8, theme.radius)
                color: Qt.rgba(theme.background.r, theme.background.g, theme.background.b, 0.94)
                border.color: theme.accent
                border.width: 1
                implicitHeight: 40
                implicitWidth: busyRow.implicitWidth + 24

                RowLayout {
                    id: busyRow
                    anchors.centerIn: parent
                    spacing: 12
                    Text {
                        text: backend.busyText
                        color: theme.foreground
                        font.pixelSize: 13
                    }
                    Button {
                        text: "Stop"
                        Material.roundedScale: theme.radius
                        onClicked: backend.interruptAsk()
                    }
                }
            }

            // Toast notification
            Rectangle {
                visible: backend.noticeText.length > 0
                anchors.bottom: parent.bottom
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottomMargin: 14
                radius: Math.min(6, theme.radius)
                color: Qt.rgba(theme.background.r, theme.background.g, theme.background.b, 0.94)
                border.color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.2)
                implicitHeight: 34
                implicitWidth: noticeLabel.implicitWidth + 24
                Text {
                    id: noticeLabel
                    anchors.centerIn: parent
                    text: backend.noticeText
                    color: theme.foreground
                    font.pixelSize: 13
                }
            }
        }

        // Bottom tool tray
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 58
            visible: !backend.presenting
            color: Qt.rgba(theme.background.r, theme.background.g, theme.background.b, 0.96)

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                height: 1
                color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.12)
            }

            RowLayout {
                anchors.centerIn: parent
                spacing: 12

                // Undo / Redo
                RowLayout {
                    spacing: 4
                    ToolButton {
                        text: "Undo"
                        enabled: backend.canUndo
                        Material.roundedScale: theme.radius
                        onClicked: backend.undo()
                    }
                    ToolButton {
                        text: "Redo"
                        enabled: backend.canRedo
                        Material.roundedScale: theme.radius
                        onClicked: backend.redo()
                    }
                }

                Rectangle { Layout.preferredWidth: 1; Layout.preferredHeight: 24; color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.16) }

                // 5 Tools
                RowLayout {
                    spacing: 4
                    Repeater {
                        model: [
                            { id: "pen", label: "Pen" },
                            { id: "fine", label: "Fine" },
                            { id: "marker", label: "Marker" },
                            { id: "eraser", label: "Eraser" },
                            { id: "laser", label: "Laser" }
                        ]
                        Button {
                            id: toolBtn
                            required property var modelData
                            readonly property bool active: backend.tool === modelData.id
                            text: modelData.label
                            leftPadding: 10
                            rightPadding: 10
                            background: Rectangle {
                                radius: Math.min(6, theme.radius)
                                color: toolBtn.active
                                       ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.22)
                                       : (toolBtn.hovered ? Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.08) : "transparent")
                                border.width: toolBtn.active ? 1 : 0
                                border.color: theme.accent
                            }
                            contentItem: Text {
                                text: toolBtn.text
                                color: toolBtn.active ? theme.accent : theme.foreground
                                font.pixelSize: 13
                                font.bold: toolBtn.active
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                            onClicked: backend.setTool(modelData.id)
                        }
                    }
                }

                Rectangle { Layout.preferredWidth: 1; Layout.preferredHeight: 24; color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.16) }

                // 6 Ink colours
                RowLayout {
                    spacing: 8
                    Repeater {
                        model: backend.paletteColors
                        Rectangle {
                            required property int index
                            required property string modelData
                            width: 24
                            height: 24
                            radius: 12
                            color: modelData
                            border.width: backend.colorIndex === index && backend.tool !== "eraser" ? 2.5 : 1
                            border.color: backend.colorIndex === index && backend.tool !== "eraser"
                                          ? theme.accent : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.25)
                            MouseArea {
                                anchors.fill: parent
                                onClicked: backend.setColorIndex(index)
                            }
                        }
                    }
                }

                Rectangle { Layout.preferredWidth: 1; Layout.preferredHeight: 24; color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.16) }

                // Width selector
                ToolButton {
                    text: backend.strokeWidth + " px"
                    enabled: backend.tool !== "laser"
                    Material.roundedScale: theme.radius
                    onClicked: widthMenu.open()
                    Menu {
                        id: widthMenu
                        y: -height
                        Repeater {
                            model: backend.widthOptions
                            MenuItem {
                                required property int index
                                required property int modelData
                                text: modelData + " px"
                                onTriggered: backend.setStrokeWidthIndex(index)
                            }
                        }
                    }
                }

                // Zoom / Fit
                ToolButton {
                    text: Math.round(backend.zoom * 100) + "%"
                    Material.roundedScale: theme.radius
                    onClicked: backend.setZoom(1.0)
                }
            }
        }
    }

    // Rename dialog
    Dialog {
        id: renameDialog
        title: "Board name"
        modal: true
        anchors.centerIn: parent
        standardButtons: Dialog.Ok | Dialog.Cancel
        Material.roundedScale: theme.radius
        onAccepted: backend.setName(renameField.text)

        TextField {
            id: renameField
            width: 300
            maximumLength: 40
            placeholderText: "Untitled"
            onAccepted: renameDialog.accept()
        }
    }

    // Quick draw / Streaming agent dialog
    Dialog {
        id: askDialog
        title: backend.agentsEnabled ? "Draw on this device or with an agent" : "Draw on this device"
        modal: true
        anchors.centerIn: parent
        width: Math.min(540, win.width - 40)
        Material.roundedScale: theme.radius

        property string selectedEngine: "offline"
        property string selectedModel: ""
        property string selectedMode: "add"
        property int selectedSeconds: 1

        onOpened: {
            selectedEngine = backend.agentBackend
            selectedSeconds = selectedEngine === "offline" ? 1 : 10
        }

        ColumnLayout {
            width: parent.width
            spacing: 10

            RowLayout {
                visible: backend.agentsEnabled
                Layout.fillWidth: true
                spacing: 8
                Text { text: "Draw with"; color: theme.foreground; font.pixelSize: 13 }
                ComboBox {
                    id: engineCombo
                    Layout.fillWidth: true
                    model: backend.agentChoices
                    textRole: "label"
                    Material.roundedScale: theme.radius
                    onActivated: function(idx) {
                        var item = backend.agentChoices[idx]
                        askDialog.selectedEngine = item.id
                        askDialog.selectedModel = ""
                        askDialog.selectedSeconds = item.id === "offline" ? 1 : 10
                        if (item.id !== "offline") backend.requestModels(item.id)
                    }
                }
            }

            RowLayout {
                visible: backend.agentsEnabled && askDialog.selectedEngine !== "offline"
                Layout.fillWidth: true
                spacing: 8
                Text { text: "Model"; color: theme.foreground; font.pixelSize: 13 }
                ComboBox {
                    id: modelCombo
                    Layout.fillWidth: true
                    model: backend.modelChoices
                    textRole: "label"
                    Material.roundedScale: theme.radius
                    onActivated: function(idx) {
                        askDialog.selectedModel = backend.modelChoices[idx].id
                    }
                }
            }

            TextArea {
                id: promptField
                Layout.fillWidth: true
                Layout.preferredHeight: 84
                wrapMode: TextEdit.Wrap
                placeholderText: askDialog.selectedEngine === "offline"
                                 ? "Draw a blue circle on the left and a green star on the right…"
                                 : "Draw a sailboat crossing a moonlit bay…"
                Keys.onReturnPressed: function(ev) {
                    if (!(ev.modifiers & Qt.ShiftModifier)) {
                        ev.accepted = true
                        submitPrompt()
                    }
                }
            }

            RowLayout {
                visible: askDialog.selectedEngine === "offline"
                spacing: 6
                Repeater {
                    model: ["Blue circle", "Green arrow", "Rocket", "Omarchy logo"]
                    Button {
                        required property string modelData
                        text: modelData
                        flat: true
                        Material.roundedScale: theme.radius
                        onClicked: {
                            promptField.text = "Draw " + (modelData === "Omarchy logo" ? "the " : "a ") + modelData.toLowerCase()
                            promptField.forceActiveFocus()
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                ComboBox {
                    visible: backend.hasInk
                    model: ["Add to sketch", "Replace ink"]
                    Material.roundedScale: theme.radius
                    onActivated: function(idx) { askDialog.selectedMode = idx === 0 ? "add" : "replace" }
                }
                Item { Layout.fillWidth: true }
                Text { text: "Draw in"; color: theme.foreground; font.pixelSize: 13 }
                ComboBox {
                    model: [1, 3, 5, 10, 15, 30]
                    currentIndex: askDialog.selectedEngine === "offline" ? 0 : 3
                    Material.roundedScale: theme.radius
                    onActivated: function(idx) { askDialog.selectedSeconds = model[idx] }
                }
            }

            Text {
                visible: backend.askStatus.length > 0
                text: backend.askStatus
                color: theme.warn
                font.pixelSize: 12
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }

            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                Button {
                    text: "Cancel"
                    flat: true
                    Material.roundedScale: theme.radius
                    onClicked: askDialog.close()
                }
                Button {
                    id: submitBtn
                    text: "Draw"
                    enabled: promptField.text.trim().length > 0 && !backend.busy
                    leftPadding: 16
                    rightPadding: 16
                    background: Rectangle {
                        radius: Math.min(6, theme.radius)
                        color: submitBtn.enabled ? theme.accent : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.16)
                    }
                    contentItem: Text {
                        text: submitBtn.text
                        color: submitBtn.enabled ? theme.accentForeground : theme.foreground
                        font.bold: true
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    onClicked: submitPrompt()
                }
            }
        }

        function submitPrompt() {
            if (promptField.text.trim().length === 0 || backend.busy) return
            var pinned = askDialog.selectedEngine !== "offline" && askDialog.selectedEngine !== backend.agentBackend
            backend.submitAsk(
                askDialog.selectedEngine,
                pinned,
                askDialog.selectedModel,
                promptField.text,
                askDialog.selectedSeconds,
                askDialog.selectedMode
            )
            promptField.text = ""
            askDialog.close()
        }
    }
}
