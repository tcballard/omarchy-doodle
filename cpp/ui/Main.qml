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

    // Exact Doodle derived palette matching web/app.css
    readonly property color surfaceColor: Qt.rgba(
        theme.background.r * 0.92 + theme.foreground.r * 0.08,
        theme.background.g * 0.92 + theme.foreground.g * 0.08,
        theme.background.b * 0.92 + theme.foreground.b * 0.08, 1.0)
    readonly property color lineColor: Qt.rgba(
        theme.background.r * 0.78 + theme.foreground.r * 0.22,
        theme.background.g * 0.78 + theme.foreground.g * 0.22,
        theme.background.b * 0.78 + theme.foreground.b * 0.22, 1.0)
    readonly property color hoverColor: Qt.rgba(
        theme.background.r * 0.80 + theme.accent.r * 0.20,
        theme.background.g * 0.80 + theme.accent.g * 0.20,
        theme.background.b * 0.80 + theme.accent.b * 0.20, 1.0)
    readonly property color mutedColor: Qt.rgba(
        theme.foreground.r * 0.73 + theme.background.r * 0.27,
        theme.foreground.g * 0.73 + theme.background.g * 0.27,
        theme.foreground.b * 0.73 + theme.background.b * 0.27, 1.0)
    readonly property color metalColor: Qt.rgba(
        theme.foreground.r * 0.80 + theme.accent.r * 0.20,
        theme.foreground.g * 0.80 + theme.accent.g * 0.20,
        theme.foreground.b * 0.80 + theme.accent.b * 0.20, 1.0)

    readonly property bool typingFocused: askDialog.opened || renameDialog.opened

    function svgIcon(pathD, col, strokeW) {
        var c = col.toString()
        var sw = strokeW || 1.8
        var svg = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="' + c +
                  '" stroke-width="' + sw + '" stroke-linecap="round" stroke-linejoin="round"><path d="' + pathD + '"/></svg>'
        return "data:image/svg+xml;utf8," + encodeURIComponent(svg)
    }

    function brandSvg() {
        var c = theme.accent.toString()
        var svg = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 36 30" fill="none" stroke="' + c +
                  '" stroke-width="4" stroke-linejoin="round" stroke-linecap="round"><path d="M3 21 13 6 10 24 25 6 21 24 33 10"/></svg>'
        return "data:image/svg+xml;utf8," + encodeURIComponent(svg)
    }

    function penSvg(kind) {
        var ac = theme.accent.toString()
        var mu = mutedColor.toString()
        var tx = theme.foreground.toString()
        var me = metalColor.toString()
        var ln = lineColor.toString()
        var wn = theme.warn.toString()
        var bg = theme.background.toString()
        var metal = '<linearGradient id="m"><stop stop-color="' + mu + '"/><stop offset=".28" stop-color="' + tx +
                    '"/><stop offset=".62" stop-color="' + me + '"/><stop offset="1" stop-color="' + mu + '"/></linearGradient>'
        var fill = 'fill="url(#m)"'
        var body = ""
        if (kind === "fine") {
            body = '<path d="M16 18V4h4v14" fill="' + ac + '"/><path d="M14 10h8v7l4 10v44H10V27l4-10Z" ' + fill +
                   '/><path d="M10 31h16v6H10z" fill="' + ac + '"/>'
        } else if (kind === "pen") {
            body = '<path d="M8 29 16 4q2-4 4 0l8 25v42H8Z" ' + fill +
                   '/><path d="M12.6 15 16 4q2-4 4 0l3.4 11Z M8 30h20v7H8z" fill="' + ac +
                   '"/><path d="M8 28h20" stroke="' + ln + '"/>'
        } else if (kind === "marker") {
            body = '<path d="M9 22V10l18-6v18" fill="' + ac +
                   '"/><path d="M7 17h22v9l3 5v40H4V31l3-5Z" ' + fill +
                   '/><path d="M4 32h28v11H4z" fill="' + ac + '"/><path d="M8 26h20" stroke="' + ln + '"/>'
        } else if (kind === "eraser") {
            body = '<rect x="5" y="5" width="26" height="54" rx="6" fill="' + wn +
                   '"/><path d="M8 20V11q0-3 3-3h14" stroke="' + tx + '" fill="none"/><path d="M4 25h28v46H4Z" ' + fill +
                   '/><path d="M4 26h28v4H4z" fill="' + ln + '"/>'
        } else {
            body = '<path stroke="' + wn + '" stroke-width="3" stroke-linecap="round" d="M18 3v17M7 8l3 3m16 0 3-3"/>' +
                   '<rect x="10" y="16" width="16" height="18" rx="4" fill="' + mu + '"/>' +
                   '<rect x="8" y="22" width="20" height="54" rx="5" ' + fill + '/>' +
                   '<circle cx="18" cy="36" r="4.5" fill="' + bg + '"/><circle cx="18" cy="36" r="3" fill="' + wn + '"/>'
        }
        return "data:image/svg+xml;utf8," + encodeURIComponent(
            '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 36 71"><defs>' + metal + '</defs>' + body + '</svg>')
    }

    // Window-scoped keyboard shortcuts (matching web/app.js)
    Shortcut { sequences: [StandardKey.Undo]; enabled: !typingFocused; onActivated: backend.undo() }
    Shortcut { sequences: [StandardKey.Redo, "Ctrl+Shift+Z"]; enabled: !typingFocused; onActivated: backend.redo() }
    Shortcut { sequence: "D"; enabled: !typingFocused && !backend.presenting; onActivated: win.openAskDialog() }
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
        if (backend.busy) return
        askDialog.userPickedEngine = false
        backend.identifyAgents()
        askDialog.open()
        promptField.forceActiveFocus()
    }

    // Main canvas fills between header (62px) and footer (94px), or full screen in Present mode
    BoardCanvas {
        id: canvas
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.topMargin: backend.presenting ? 0 : 62
        anchors.bottomMargin: backend.presenting ? 0 : 94
        bridge: backend
    }

    // Top Header (62px, matching web/index.html + web/app.css)
    Rectangle {
        id: headerBar
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: 62
        visible: !backend.presenting
        color: theme.background

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 1
            color: Qt.rgba(win.lineColor.r, win.lineColor.g, win.lineColor.b, 0.65)
        }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 24
            anchors.rightMargin: 15
            spacing: 4

            Image {
                source: win.brandSvg()
                sourceSize.width: 31
                sourceSize.height: 26
                Layout.preferredWidth: 31
                Layout.preferredHeight: 26
                Layout.rightMargin: 8
            }

            Text {
                text: "Doodle"
                color: theme.foreground
                font.pixelSize: 17
                font.bold: true
            }

            Rectangle {
                Layout.preferredWidth: 1
                Layout.preferredHeight: 22
                Layout.leftMargin: 16
                Layout.rightMargin: 6
                color: win.lineColor
            }

            Button {
                id: nameBtn
                text: backend.name
                flat: true
                background: Rectangle {
                    radius: 10
                    color: nameBtn.hovered ? win.hoverColor : "transparent"
                }
                contentItem: Text {
                    text: nameBtn.text
                    color: win.mutedColor
                    font.pixelSize: 14
                    font.weight: Font.Medium
                    elide: Text.ElideRight
                    verticalAlignment: Text.AlignVCenter
                }
                onClicked: {
                    renameField.text = backend.name
                    renameDialog.open()
                    renameField.forceActiveFocus()
                }
            }

            Item { Layout.fillWidth: true }

            // Quick draw / Voice draw button (matching #ask in web/app.css)
            Button {
                id: askBtn
                text: "Quick draw"
                enabled: !backend.busy
                leftPadding: 11
                rightPadding: 11
                Layout.preferredHeight: 46
                Layout.rightMargin: 8
                background: Rectangle {
                    radius: 10
                    color: askBtn.pressed ? win.lineColor : (askBtn.hovered ? win.hoverColor : "transparent")
                }
                contentItem: RowLayout {
                    spacing: 8
                    Image {
                        source: win.svgIcon("M3 10v4m4-8v12m5-15v18m5-15v12m4-8v4", theme.accent, 1.9)
                        sourceSize.width: 22
                        sourceSize.height: 22
                        Layout.preferredWidth: 22
                        Layout.preferredHeight: 22
                    }
                    Text {
                        text: askBtn.text
                        color: theme.accent
                        font.pixelSize: 14
                        font.weight: Font.Medium
                    }
                }
                onClicked: win.openAskDialog()
            }

            // Connection status indicator
            RowLayout {
                spacing: 8
                Layout.leftMargin: 6
                Layout.rightMargin: 8
                Rectangle {
                    Layout.preferredWidth: 7
                    Layout.preferredHeight: 7
                    radius: 4
                    color: backend.saveFailed ? theme.warn : theme.green
                }
                Text {
                    text: backend.statusText
                    color: win.mutedColor
                    font.pixelSize: 12
                    font.family: "monospace"
                }
            }

            Rectangle {
                Layout.preferredWidth: 1
                Layout.preferredHeight: 22
                Layout.leftMargin: 6
                Layout.rightMargin: 6
                color: win.lineColor
            }

            // Export
            Button {
                id: exportBtn
                Layout.preferredHeight: 46
                leftPadding: 11
                rightPadding: 11
                background: Rectangle {
                    radius: 10
                    color: exportBtn.pressed ? win.lineColor : (exportBtn.hovered ? win.hoverColor : "transparent")
                }
                contentItem: RowLayout {
                    spacing: 8
                    Image {
                        source: win.svgIcon("M12 3v12m-5-5 5 5 5-5M4 15v5h16v-5", theme.accent, 1.8)
                        sourceSize.width: 22
                        sourceSize.height: 22
                        Layout.preferredWidth: 22
                        Layout.preferredHeight: 22
                    }
                    Text {
                        text: "Export"
                        color: theme.foreground
                        font.pixelSize: 14
                        font.weight: Font.Medium
                    }
                }
                onClicked: exportMenu.open()
                Menu {
                    id: exportMenu
                    y: exportBtn.height + 4
                    MenuItem { text: "PNG image"; onTriggered: backend.exportPng() }
                    MenuItem { text: "SVG drawing"; onTriggered: backend.exportSvg() }
                }
            }

            // Present
            Button {
                id: presentBtn
                Layout.preferredWidth: 46
                Layout.preferredHeight: 46
                padding: 0
                background: Rectangle {
                    radius: 10
                    color: presentBtn.pressed ? win.lineColor : (presentBtn.hovered ? win.hoverColor : "transparent")
                }
                contentItem: Item {
                    Image {
                        anchors.centerIn: parent
                        width: 22; height: 22
                        source: win.svgIcon("M4 9V4h5m6 0h5v5m0 6v5h-5m-6 0H4v-5", theme.accent, 1.8)
                        sourceSize.width: 22; sourceSize.height: 22
                    }
                }
                onClicked: backend.togglePresent()
            }

            // More menu
            Button {
                id: moreBtn
                Layout.preferredWidth: 46
                Layout.preferredHeight: 46
                padding: 0
                background: Rectangle {
                    radius: 10
                    color: moreBtn.pressed ? win.lineColor : (moreBtn.hovered ? win.hoverColor : "transparent")
                }
                contentItem: Item {
                    Image {
                        anchors.centerIn: parent
                        width: 22; height: 22
                        source: win.svgIcon("M5 12h.1m6.9 0h.1m6.9 0h.1", theme.accent, 3.5)
                        sourceSize.width: 22; sourceSize.height: 22
                    }
                }
                onClicked: moreMenu.open()
                Menu {
                    id: moreMenu
                    y: moreBtn.height + 4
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

    // Floating Busy / Streaming Banner (matching #busy in web/app.css)
    Rectangle {
        visible: backend.busy
        anchors.top: parent.top
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.topMargin: 74
        z: 4
        radius: 15
        color: win.surfaceColor
        border.color: win.lineColor
        border.width: 1
        implicitHeight: 44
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
                id: stopBtn
                text: "Stop"
                flat: true
                background: Rectangle {
                    radius: 10
                    color: stopBtn.hovered ? win.hoverColor : "transparent"
                }
                contentItem: Text {
                    text: stopBtn.text
                    color: theme.warn
                    font.pixelSize: 13
                    font.weight: Font.Medium
                }
                onClicked: backend.interruptAsk()
            }
        }
    }

    // Floating Toast Notice (matching #notice in web/app.css)
    Rectangle {
        visible: backend.noticeText.length > 0
        anchors.top: parent.top
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.topMargin: 74
        z: 5
        radius: 12
        color: win.surfaceColor
        border.color: win.lineColor
        border.width: 1
        implicitHeight: 42
        implicitWidth: noticeLabel.implicitWidth + 32
        Text {
            id: noticeLabel
            anchors.centerIn: parent
            text: backend.noticeText
            color: theme.foreground
            font.pixelSize: 13
        }
    }

    // Floating Bottom Footer (3 rounded .pad pills matching web/index.html + web/app.css)
    Item {
        id: footerBar
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 94
        visible: !backend.presenting

        // Left Pad: Undo / Redo
        Rectangle {
            anchors.left: parent.left
            anchors.leftMargin: 20
            anchors.verticalCenter: parent.verticalCenter
            radius: 16
            color: win.surfaceColor
            border.color: win.lineColor
            border.width: 1
            implicitHeight: 54
            implicitWidth: undoRow.implicitWidth + 8

            RowLayout {
                id: undoRow
                anchors.centerIn: parent
                spacing: 2

                Button {
                    id: undoBtn
                    enabled: backend.canUndo
                    Layout.preferredWidth: 46
                    Layout.preferredHeight: 46
                    padding: 0
                    opacity: enabled ? 1.0 : 0.35
                    background: Rectangle { radius: 10; color: undoBtn.hovered && undoBtn.enabled ? win.hoverColor : "transparent" }
                    contentItem: Item {
                        Image {
                            anchors.centerIn: parent
                            width: 22; height: 22
                            source: win.svgIcon("M9 5 3 11l6 6M4 11h11a5 5 0 0 1 0 10h-3", theme.accent, 1.8)
                            sourceSize.width: 22; sourceSize.height: 22
                        }
                    }
                    onClicked: backend.undo()
                }

                Button {
                    id: redoBtn
                    enabled: backend.canRedo
                    Layout.preferredWidth: 46
                    Layout.preferredHeight: 46
                    padding: 0
                    opacity: enabled ? 1.0 : 0.35
                    background: Rectangle { radius: 10; color: redoBtn.hovered && redoBtn.enabled ? win.hoverColor : "transparent" }
                    contentItem: Item {
                        Image {
                            anchors.centerIn: parent
                            width: 22; height: 22
                            source: win.svgIcon("M15 5l6 6-6 6m5-6H9a5 5 0 0 0 0 10h3", theme.accent, 1.8)
                            sourceSize.width: 22; sourceSize.height: 22
                        }
                    }
                    onClicked: backend.redo()
                }
            }
        }

        // Center Pad (#tray): 5 illustrated SVG pens | 6 colour dots | width dot
        Rectangle {
            anchors.centerIn: parent
            radius: 16
            color: win.surfaceColor
            border.color: win.lineColor
            border.width: 1
            height: 66
            width: trayRow.implicitWidth + 18

            RowLayout {
                id: trayRow
                anchors.centerIn: parent
                height: parent.height
                spacing: 2

                // 5 Illustrated Pens
                RowLayout {
                    spacing: 2
                    Layout.fillHeight: true
                    Repeater {
                        model: ["pen", "fine", "marker", "eraser", "laser"]
                        Item {
                            id: penSlot
                            required property string modelData
                            readonly property bool active: backend.tool === modelData
                            Layout.preferredWidth: 46
                            Layout.preferredHeight: 64
                            clip: true

                            Rectangle {
                                anchors.fill: parent
                                radius: 6
                                gradient: Gradient {
                                    GradientStop { position: 0.0; color: "transparent" }
                                    GradientStop {
                                        position: 1.0
                                        color: penSlot.active
                                               ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.22)
                                               : "transparent"
                                    }
                                }
                            }

                            Image {
                                anchors.horizontalCenter: parent.horizontalCenter
                                y: penSlot.active ? 3 : 15
                                width: 35
                                height: 69
                                opacity: penSlot.active ? 1.0 : 0.82
                                source: win.penSvg(penSlot.modelData)
                                sourceSize.width: 35
                                sourceSize.height: 69
                                Behavior on y { NumberAnimation { duration: 140; easing.type: Easing.OutCubic } }
                            }

                            Rectangle {
                                visible: penSlot.active
                                anchors.horizontalCenter: parent.horizontalCenter
                                anchors.bottom: parent.bottom
                                width: parent.width * 0.85
                                height: 3
                                radius: 2
                                color: theme.accent
                            }

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: backend.setTool(penSlot.modelData)
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.preferredWidth: 1
                    Layout.preferredHeight: 32
                    Layout.leftMargin: 6
                    Layout.rightMargin: 6
                    color: win.lineColor
                }

                // 6 Ink Colours
                RowLayout {
                    spacing: 2
                    Repeater {
                        model: backend.paletteColors
                        Item {
                            id: colorSlot
                            required property int index
                            required property string modelData
                            readonly property bool selected: backend.tool !== "eraser" && backend.colorIndex === index
                            Layout.preferredWidth: 40
                            Layout.preferredHeight: 46

                            // Outer selection ring matching web/app.css outline-offset: 3px
                            Rectangle {
                                visible: colorSlot.selected
                                anchors.centerIn: parent
                                width: 33
                                height: 33
                                radius: 17
                                color: "transparent"
                                border.width: 2
                                border.color: colorSlot.modelData
                            }

                            Rectangle {
                                anchors.centerIn: parent
                                width: 25
                                height: 25
                                radius: 13
                                color: colorSlot.modelData
                                border.width: 1
                                border.color: win.lineColor
                            }

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: backend.setColorIndex(colorSlot.index)
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.preferredWidth: 1
                    Layout.preferredHeight: 32
                    Layout.leftMargin: 6
                    Layout.rightMargin: 6
                    color: win.lineColor
                }

                // Width Dot Button (matching #width in web/app.js)
                Button {
                    id: widthBtn
                    enabled: backend.tool !== "laser"
                    Layout.preferredWidth: 46
                    Layout.preferredHeight: 46
                    opacity: enabled ? 1.0 : 0.35
                    background: Rectangle { radius: 10; color: widthBtn.hovered && widthBtn.enabled ? win.hoverColor : "transparent" }
                    contentItem: Item {
                        Rectangle {
                            anchors.centerIn: parent
                            readonly property real dotSize: Math.min(24, 4 + Math.sqrt(backend.strokeWidth) * 3)
                            width: dotSize
                            height: dotSize
                            radius: dotSize / 2
                            color: theme.foreground
                        }
                    }
                    onClicked: widthMenu.open()
                    Menu {
                        id: widthMenu
                        y: -height - 6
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
            }
        }

        // Right Pad: Zoom % + Fit
        Rectangle {
            anchors.right: parent.right
            anchors.rightMargin: 20
            anchors.verticalCenter: parent.verticalCenter
            radius: 16
            color: win.surfaceColor
            border.color: win.lineColor
            border.width: 1
            implicitHeight: 54
            implicitWidth: zoomRow.implicitWidth + 8

            RowLayout {
                id: zoomRow
                anchors.centerIn: parent
                spacing: 0

                Button {
                    id: zoomBtn
                    text: Math.round(backend.zoom * 100) + "%"
                    Layout.preferredHeight: 46
                    leftPadding: 10
                    rightPadding: 6
                    background: Rectangle { radius: 10; color: zoomBtn.hovered ? win.hoverColor : "transparent" }
                    contentItem: Text {
                        text: zoomBtn.text
                        color: win.mutedColor
                        font.pixelSize: 13
                        font.family: "monospace"
                        verticalAlignment: Text.AlignVCenter
                    }
                    onClicked: zoomMenu.open()
                    Menu {
                        id: zoomMenu
                        y: -height - 6
                        MenuItem { text: "Fit board"; onTriggered: backend.setZoom(1.0) }
                        MenuItem { text: "150%"; onTriggered: backend.setZoom(1.5) }
                        MenuItem { text: "200%"; onTriggered: backend.setZoom(2.0) }
                        MenuItem { text: "300%"; onTriggered: backend.setZoom(3.0) }
                    }
                }

                Button {
                    id: fitBtn
                    Layout.preferredWidth: 46
                    Layout.preferredHeight: 46
                    padding: 0
                    background: Rectangle { radius: 10; color: fitBtn.hovered ? win.hoverColor : "transparent" }
                    contentItem: Item {
                        Image {
                            anchors.centerIn: parent
                            width: 22; height: 22
                            source: win.svgIcon("M3 8V4h4m10 0h4v4m0 8v4h-4M7 20H3v-4m5-7h8v6H8z", theme.accent, 1.8)
                            sourceSize.width: 22; sourceSize.height: 22
                        }
                    }
                    onClicked: backend.setZoom(1.0)
                }
            }
        }
    }

    // Rename Dialog
    Dialog {
        id: renameDialog
        title: "Board name"
        modal: true
        anchors.centerIn: parent
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: backend.setName(renameField.text)

        TextField {
            id: renameField
            width: 300
            maximumLength: 40
            placeholderText: "Untitled"
            onAccepted: renameDialog.accept()
        }
    }

    // Quick Draw / Streaming Agent Dialog (matching #askBox in web/index.html + web/ask.js)
    Dialog {
        id: askDialog
        title: selectedEngine === "offline" ? "Draw on this device" : "Draw with an agent"
        modal: true
        anchors.centerIn: parent
        width: Math.min(540, win.width - 40)

        property string selectedEngine: "offline"
        property string selectedModel: ""
        property string selectedMode: "add"
        property int selectedSeconds: 1
        property bool userPickedEngine: false

        function syncEngineFromBackend() {
            if (userPickedEngine) return
            var target = backend.agentsEnabled ? backend.agentBackend : "offline"
            if (!target) target = "offline"
            selectedEngine = target
            selectedModel = ""
            selectedSeconds = (target === "offline") ? 1 : 10
            speedCombo.currentIndex = (target === "offline") ? 0 : 3
            for (var i = 0; i < backend.agentChoices.length; ++i) {
                if (backend.agentChoices[i].id === target) {
                    engineCombo.currentIndex = i
                    break
                }
            }
        }

        function submitPrompt() {
            var txt = promptField.text.trim()
            if (txt.length === 0 || backend.busy) return
            var eng = selectedEngine || "offline"
            var secs = selectedSeconds
            if (eng !== "offline" && secs < 3) secs = 10
            var pinned = (eng !== "offline" && eng !== backend.agentBackend)
            backend.submitAsk(
                eng,
                pinned,
                eng === "offline" ? "" : selectedModel,
                txt,
                secs,
                selectedMode
            )
            promptField.text = ""
            askDialog.close()
        }

        onOpened: syncEngineFromBackend()

        Connections {
            target: backend
            function onAssistantChanged() {
                if (askDialog.opened) askDialog.syncEngineFromBackend()
            }
        }

        ColumnLayout {
            width: parent.width
            spacing: 10

            RowLayout {
                visible: backend.agentsEnabled
                Layout.fillWidth: true
                spacing: 8
                Text { text: "Draw with"; color: win.mutedColor; font.pixelSize: 13 }
                ComboBox {
                    id: engineCombo
                    Layout.fillWidth: true
                    model: backend.agentChoices
                    textRole: "label"
                    onActivated: function(idx) {
                        var item = backend.agentChoices[idx]
                        askDialog.userPickedEngine = true
                        askDialog.selectedEngine = item.id
                        askDialog.selectedModel = ""
                        askDialog.selectedSeconds = (item.id === "offline") ? 1 : 10
                        speedCombo.currentIndex = (item.id === "offline") ? 0 : 3
                        if (item.id !== "offline") backend.requestModels(item.id)
                    }
                }
            }

            RowLayout {
                visible: backend.agentsEnabled && askDialog.selectedEngine !== "offline"
                Layout.fillWidth: true
                spacing: 8
                Text { text: "Model"; color: win.mutedColor; font.pixelSize: 13 }
                ComboBox {
                    id: modelCombo
                    Layout.fillWidth: true
                    model: backend.modelChoices
                    textRole: "label"
                    onActivated: function(idx) {
                        askDialog.selectedModel = backend.modelChoices[idx].id
                    }
                }
            }

            TextArea {
                id: promptField
                objectName: "promptField"
                Layout.fillWidth: true
                Layout.preferredHeight: 88
                wrapMode: TextEdit.Wrap
                font.pixelSize: 15
                placeholderText: askDialog.selectedEngine === "offline"
                                 ? "Draw a blue circle on the left and a green star on the right…"
                                 : "Draw a sailboat crossing a moonlit bay…"
                Keys.onReturnPressed: function(ev) {
                    if (!(ev.modifiers & Qt.ShiftModifier)) {
                        ev.accepted = true
                        askDialog.submitPrompt()
                    }
                }
            }

            RowLayout {
                visible: askDialog.selectedEngine === "offline"
                spacing: 6
                Repeater {
                    model: ["Blue circle", "Green arrow", "Rocket", "Omarchy logo"]
                    Button {
                        id: ideaBtn
                        required property string modelData
                        text: modelData
                        leftPadding: 12
                        rightPadding: 12
                        background: Rectangle {
                            radius: 10
                            color: ideaBtn.hovered ? win.lineColor : win.hoverColor
                        }
                        contentItem: Text {
                            text: ideaBtn.text
                            color: theme.accent
                            font.pixelSize: 13
                            font.weight: Font.Medium
                        }
                        onClicked: {
                            promptField.text = "Draw " + (ideaBtn.modelData === "Omarchy logo" ? "the " : "a ") + ideaBtn.modelData.toLowerCase()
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
                    onActivated: function(idx) { askDialog.selectedMode = idx === 0 ? "add" : "replace" }
                }
                Item { Layout.fillWidth: true }
                Text { text: "Draw in"; color: win.mutedColor; font.pixelSize: 13 }
                ComboBox {
                    id: speedCombo
                    model: ["1s", "3s", "5s", "10s", "15s", "30s"]
                    property var speedVals: [1, 3, 5, 10, 15, 30]
                    currentIndex: 0
                    onActivated: function(idx) { askDialog.selectedSeconds = speedVals[idx] }
                }
            }

            Text {
                text: askDialog.selectedEngine === "offline"
                      ? "Shapes, arrows, a rocket or the Omarchy wordmark. Everything stays on this device."
                      : "The selected agent receives your words" + (backend.hasInk && askDialog.selectedMode === "add" ? " and an ink preview." : ".")
                color: win.mutedColor
                font.pixelSize: 12
                wrapMode: Text.Wrap
                Layout.fillWidth: true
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
                spacing: 10
                Item { Layout.fillWidth: true }
                Button {
                    id: cancelBtn
                    text: "Cancel"
                    leftPadding: 14
                    rightPadding: 14
                    background: Rectangle {
                        radius: 10
                        color: cancelBtn.hovered ? win.hoverColor : "transparent"
                    }
                    contentItem: Text {
                        text: cancelBtn.text
                        color: theme.foreground
                        font.pixelSize: 14
                    }
                    onClicked: askDialog.close()
                }
                Button {
                    id: submitBtn
                    objectName: "submitBtn"
                    text: "Draw"
                    enabled: promptField.text.trim().length > 0 && !backend.busy
                    leftPadding: 18
                    rightPadding: 18
                    background: Rectangle {
                        radius: 10
                        color: submitBtn.enabled
                               ? (submitBtn.pressed ? Qt.darker(theme.accent, 1.15) : theme.accent)
                               : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.16)
                    }
                    contentItem: Text {
                        text: submitBtn.text
                        color: submitBtn.enabled ? theme.accentForeground : win.mutedColor
                        font.pixelSize: 14
                        font.bold: true
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    onClicked: askDialog.submitPrompt()
                }
            }
        }
    }
}
