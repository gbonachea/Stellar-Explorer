import QtQuick
import StellarExplorer 1.0

Item {
    id: root
    focus: true
    readonly property color textColor: "#f7f6ff"
    readonly property color accent: explorer.accent
    readonly property int railWidth: Math.min(288, Math.round(width * 0.23))
    property Item hoveredButton: null

    function line(name) { return "qrc:/icons/line/" + name + ".svg" }
    function tone(base) { return frame.tone(base, accent) }
    function tabImage(active) {
        return "image://stellar-theme/tab-" + (active ? "active" : "idle")
            + ".svg/" + accent.toString().slice(1)
    }
    function folder(name) {
        return name === "folder" ? "qrc:/icons/stellar-folder.svg"
                                 : "qrc:/icons/folders/" + name + ".svg"
    }
    function glyph(name) {
        const symbols = {
            "área de trabalho": "desktop", "desktop": "desktop", "escritorio": "desktop",
            "descargas": "download", "downloads": "download", "documentos": "document",
            "documents": "document", "imagens": "picture", "imágenes": "picture",
            "pictures": "picture", "modelos": "box", "músicas": "music", "música": "music",
            "music": "music", "público": "people", "public": "people", "vídeos": "video",
            "videos": "video", "virtualbox vms": "layers"
        }
        return symbols[name.toLowerCase()] || "folder"
    }

    component Caption: Text {
        color: root.textColor
        font.pixelSize: 16
        verticalAlignment: Text.AlignVCenter
    }

    component Button: Rectangle {
        id: button
        property string icon
        property string label
        property string symbol
        signal clicked()
        width: 42
        height: 36
        radius: 9
        color: mouse.containsMouse ? root.tone("#7265bd") : "transparent"
        Accessible.role: Accessible.Button
        Accessible.name: label
        Image {
            anchors.centerIn: parent
            width: 23
            height: 23
            source: button.icon ? root.line(button.icon) : ""
        }
        Caption {
            anchors.centerIn: parent
            text: button.symbol
            font.pixelSize: 25
            visible: text.length > 0
        }
        MouseArea {
            id: mouse
            anchors.fill: parent
            hoverEnabled: true
            onEntered: {
                if (!button.label.length) return
                root.hoveredButton = button
                buttonTooltip.visible = false
                tooltipDelay.restart()
            }
            onExited: {
                if (root.hoveredButton !== button) return
                root.hoveredButton = null
                tooltipDelay.stop()
                buttonTooltip.visible = false
            }
            onPressed: {
                tooltipDelay.stop()
                buttonTooltip.visible = false
            }
            onClicked: button.clicked()
        }
    }

    component Place: Rectangle {
        id: place
        property string title
        property string glyph
        property bool active: false
        signal clicked()
        width: parent.width
        height: 38
        radius: 8
        color: placeMouse.containsMouse ? root.tone("#47429b") : "transparent"
        gradient: active ? selectionGradient : null
        Row {
            x: 28
            anchors.verticalCenter: parent.verticalCenter
            spacing: 18
            Image { width: 24; height: 24; source: root.line(place.glyph) }
            Caption { height: 24; text: place.title; font.pixelSize: 17 }
        }
        MouseArea {
            id: placeMouse
            anchors.fill: parent
            hoverEnabled: true
            onClicked: place.clicked()
        }
    }

    Gradient {
        id: selectionGradient
        orientation: Gradient.Horizontal
        GradientStop { position: 0; color: root.tone("#5727d9") }
        GradientStop { position: 1; color: root.tone("#a347f5") }
    }

    ExplorerFrame {
        id: frame
        anchors.fill: parent
        radius: explorer.maximized ? 0 : 21
        accent: root.accent
    }

    Item {
        id: header
        x: 14
        width: parent.width - 28
        height: 57

        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.OpenHandCursor
            onPressed: explorer.moveWindow()
            onDoubleClicked: explorer.command("toggle-maximize")
        }

        Row {
            id: brand
            x: 10
            anchors.verticalCenter: parent.verticalCenter
            spacing: 12
            Image { width: 36; height: 36; source: root.folder("folder") }
            Caption { height: 36; text: "Stellar Explorer"; font.pixelSize: 22; font.weight: Font.DemiBold }
        }

        Flickable {
            id: strip
            x: Math.max(brand.width + 22, Math.min(root.width * 0.182, 273))
            width: Math.min(tabRow.width, controls.x - x - 8)
            height: parent.height
            contentWidth: tabRow.width
            contentHeight: height
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            Row {
                id: tabRow
                y: 7
                spacing: -3
                Repeater {
                    model: explorer.tabs
                    delegate: Item {
                        id: tab
                        required property int index
                        required property var modelData
                        readonly property bool active: index === explorer.activeTab
                        width: tab.index === 0 ? 224 : 215
                        height: 50
                        BorderImage {
                            anchors.fill: parent
                            source: root.tabImage(tab.active)
                            border.left: 32
                            border.right: 30
                        }
                        MouseArea { anchors.fill: parent; onClicked: explorer.activateTab(tab.index) }
                        Image {
                            x: 28
                            anchors.verticalCenter: parent.verticalCenter
                            width: 29
                            height: 29
                            source: tab.modelData.icon === "folder" ? root.folder("folder") : root.line(tab.modelData.icon)
                        }
                        Caption {
                            id: tabLabel
                            x: 68
                            width: tab.width - x - 43
                            anchors.verticalCenter: parent.verticalCenter
                            text: tab.modelData.label
                            elide: Text.ElideRight
                        }
                        Button {
                            x: tab.width - 46
                            anchors.verticalCenter: parent.verticalCenter
                            width: 31
                            height: 30
                            icon: "close"
                            label: "Cerrar pestaña"
                            visible: explorer.tabs.length > 1
                            onClicked: explorer.closeTab(tab.index)
                        }
                    }
                }
                Button {
                    y: 5
                    width: 48
                    radius: 18
                    color: root.tone("#995a43aa")
                    border.color: root.tone("#7664be")
                    symbol: "+"
                    label: "Nueva pestaña"
                    onClicked: explorer.addTab(explorer.path === "trash://" ? explorer.places[0].path : explorer.path)
                }
            }
            Connections {
                target: explorer
                function onLocationChanged() {
                    const tab = tabRow.children[explorer.activeTab]
                    if (!tab) return
                    if (tab.x < strip.contentX) strip.contentX = tab.x
                    else if (tab.x + tab.width > strip.contentX + strip.width)
                        strip.contentX = tab.x + tab.width - strip.width
                }
            }
        }

        Row {
            id: controls
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            spacing: 8
            Button { symbol: "−"; label: "Minimizar"; onClicked: explorer.command("minimize") }
            Button { symbol: explorer.maximized ? "❐" : "□"; label: "Maximizar o restaurar"; onClicked: explorer.command("toggle-maximize") }
            Button { icon: "close"; label: "Cerrar"; onClicked: explorer.command("close") }
        }
    }

    Rectangle {
        id: toolbar
        anchors.top: header.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 0
        height: 64
        radius: 17
        color: root.tone("#55272569")
        border.color: root.tone("#705ba5")

        Rectangle {
            id: navigation
            x: 15
            anchors.verticalCenter: parent.verticalCenter
            width: previous.width
            height: 38
            radius: 12
            color: root.tone("#3f5293")
            border.color: root.tone("#6e79cd")
            Row {
                id: previous
                Repeater {
                    model: [["back", "Atrás"], ["forward", "Adelante"], ["up", "Subir"]]
                    delegate: Button {
                        required property var modelData
                        width: root.width > 1000 ? 48 : 35
                        height: 38
                        icon: modelData[0]
                        label: modelData[1]
                        onClicked: explorer.command(icon)
                    }
                }
            }
        }

        Rectangle {
            id: addressFrame
            anchors.left: navigation.right
            anchors.right: tools.left
            anchors.leftMargin: 12
            anchors.rightMargin: 12
            anchors.verticalCenter: parent.verticalCenter
            height: 38
            radius: 11
            color: root.tone("#52334b91")
            border.color: root.tone(address.activeFocus ? "#c2b4ff" : "#8691d6")
            TextInput {
                id: address
                anchors.fill: parent
                anchors.leftMargin: 13
                anchors.rightMargin: 13
                verticalAlignment: Text.AlignVCenter
                color: root.textColor
                selectionColor: root.tone("#6039e5")
                font.pixelSize: 17
                text: explorer.path
                selectByMouse: true
                clip: true
                onAccepted: { explorer.navigate(text); root.forceActiveFocus() }
                Connections {
                    target: explorer
                    function onLocationChanged() { address.text = explorer.path }
                }
            }
        }

        Row {
            id: tools
            anchors.right: parent.right
            anchors.rightMargin: 12
            anchors.verticalCenter: parent.verticalCenter
            Repeater {
                model: [["plus", "Nueva pestaña"], ["folder", "Carpeta nueva"], ["rename", "Renombrar"],
                        ["delete", "Eliminar"], ["document", "Copiar"], ["cut", "Cortar"],
                        ["paste", "Pegar"], ["refresh", "Refrescar"], ["gear", "Ajustes"]]
                delegate: Button {
                    required property var modelData
                    width: root.width > 1000 ? 43 : 29
                    icon: modelData[0]
                    label: modelData[1]
                    onClicked: {
                        if (icon === "plus") explorer.addTab(explorer.path === "trash://" ? explorer.places[0].path : explorer.path)
                        else explorer.command(icon === "gear" ? "settings" : icon)
                    }
                }
            }
        }
    }

    Rectangle {
        id: searchBox
        anchors.top: toolbar.bottom
        anchors.topMargin: 8
        anchors.right: parent.right
        anchors.rightMargin: 12
        width: 240
        height: 37
        radius: 11
        color: root.tone("#4944679a")
        border.color: root.tone("#8b80ce")
        Image {
            x: 12
            anchors.verticalCenter: parent.verticalCenter
            width: 22
            height: 22
            source: root.line("search")
        }
        Caption {
            x: 46
            height: parent.height
            text: "Buscar en esta carpeta…"
            visible: search.text.length === 0
            color: "#d0d0ed"
            font.pixelSize: 15
        }
        TextInput {
            id: search
            anchors.fill: parent
            anchors.leftMargin: 45
            anchors.rightMargin: 11
            enabled: !explorer.trash
            verticalAlignment: Text.AlignVCenter
            color: root.textColor
            selectionColor: root.tone("#6039e5")
            font.pixelSize: 15
            clip: true
            selectByMouse: true
            onTextEdited: explorer.search(text)
            Connections {
                target: explorer
                function onLocationChanged() { search.text = explorer.filter }
            }
        }
    }

    Rectangle {
        id: rail
        x: 11
        width: root.railWidth
        anchors.top: searchBox.bottom
        anchors.topMargin: 6
        anchors.bottom: footer.top
        radius: 13
        color: root.tone("#64242a75")
        border.color: root.tone("#6067bc")
        Flickable {
            id: sideScroll
            anchors.fill: parent
            anchors.margins: 8
            clip: true
            contentHeight: side.height
            boundsBehavior: Flickable.StopAtBounds
            Column {
                id: side
                width: parent.width
                property bool favoritesOpen: true
                property bool storageOpen: true
                Caption {
                    x: 12
                    width: side.width - x
                    height: 35
                    text: (side.favoritesOpen ? "⌄" : "›") + "   Favoritos"
                    font.pixelSize: 18
                    MouseArea { anchors.fill: parent; onClicked: side.favoritesOpen = !side.favoritesOpen }
                }
                Repeater {
                    model: side.favoritesOpen ? explorer.places : []
                    delegate: Place {
                        required property var modelData
                        title: modelData.label
                        glyph: modelData.icon
                        active: explorer.path === modelData.path
                        onClicked: explorer.navigate(modelData.path)
                    }
                }
                Item { width: 1; height: 10 }
                Rectangle { width: parent.width; height: 1; color: root.tone("#5360a1") }
                Caption {
                    x: 12
                    width: side.width - x
                    height: 40
                    text: (side.storageOpen ? "⌄" : "›") + "   Almacenamiento"
                    font.pixelSize: 18
                    MouseArea { anchors.fill: parent; onClicked: side.storageOpen = !side.storageOpen }
                }
                Repeater {
                    model: side.storageOpen ? explorer.storage : []
                    delegate: Item {
                        id: disk
                        required property var modelData
                        width: side.width
                        height: 71
                        Image {
                            x: 29; y: 21; width: 24; height: 24
                            source: root.line("disk")
                        }
                        Column {
                            x: 76
                            width: parent.width - x - 7
                            spacing: 4
                            Caption { text: disk.modelData.label; width: parent.width; elide: Text.ElideRight }
                            Rectangle {
                                width: parent.width
                                height: 10
                                radius: 5
                                color: root.tone("#6b65bb")
                                Rectangle {
                                    width: parent.width * disk.modelData.ratio
                                    height: parent.height
                                    radius: 5
                                    color: root.tone("#50e9f3")
                                }
                            }
                            Caption { text: disk.modelData.usage; font.pixelSize: 13 }
                        }
                        MouseArea { anchors.fill: parent; onClicked: explorer.navigate(disk.modelData.path) }
                    }
                }
                Place {
                    visible: side.storageOpen
                    height: visible ? 38 : 0
                    title: "Dispositivos"
                    glyph: "server"
                    onClicked: explorer.command("devices")
                }
                Place {
                    id: network
                    visible: side.storageOpen
                    height: visible ? 38 : 0
                    title: "Red"
                    glyph: "network"
                    onClicked: explorer.command("network")
                }
                Item { width: 1; height: Math.max(12, sideScroll.height - network.y - network.height - 108) }
                Rectangle { width: parent.width; height: 1; color: root.tone("#5360a1") }
                Place { height: 53; title: "Papelera"; glyph: "delete"; active: explorer.trash; onClicked: explorer.navigate("trash://") }
                Rectangle { width: parent.width; height: 1; color: root.tone("#5360a1") }
                Place { height: 53; title: "Ajustes"; glyph: "gear"; onClicked: explorer.command("settings") }
            }
        }
    }

    Rectangle {
        id: panel
        anchors.left: rail.right
        anchors.leftMargin: 8
        anchors.right: parent.right
        anchors.rightMargin: 11
        anchors.top: rail.top
        anchors.bottom: footer.top
        anchors.bottomMargin: 5
        color: root.tone("#33203476")
        border.color: root.tone("#7274c4")
        radius: 13
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            onClicked: mouse => {
                grid.keyboardRow = -1
                explorer.select(-1, false, false)
                if (mouse.button === Qt.RightButton) {
                    const pos = mapToItem(root, mouse.x, mouse.y)
                    explorer.menu(-1, pos.x, pos.y)
                }
            }
        }
        DropArea {
            anchors.fill: parent
            enabled: !explorer.trash
            onEntered: drag => { drag.accepted = drag.hasUrls }
            onDropped: drop => {
                const point = mapToItem(grid.contentItem, drop.x, drop.y)
                const row = grid.indexAt(point.x, point.y)
                if (drop.hasUrls && explorer.dropFiles(drop.urls, row, drop.proposedAction === Qt.MoveAction))
                    drop.acceptProposedAction()
            }
        }
        GridView {
            id: grid
            anchors.fill: parent
            anchors.margins: 12
            clip: true
            model: explorer.entries
            cellWidth: explorer.listMode ? width : Math.max(116, explorer.iconSize + 67)
            cellHeight: explorer.listMode ? Math.max(28, explorer.iconSize + 8) : explorer.iconSize + 56
            boundsBehavior: Flickable.StopAtBounds
            property int keyboardRow: -1
            Keys.onPressed: event => {
                const count = explorer.entries.length
                if (count === 0) return
                if (grid.keyboardRow < 0) {
                    explorer.select(0, false, false)
                    grid.keyboardRow = 0
                    grid.currentIndex = 0
                    grid.positionViewAtIndex(0, GridView.Contain)
                    event.accepted = true
                    return
                }
                let row = grid.keyboardRow
                const columns = Math.max(1, Math.floor(grid.width / grid.cellWidth))
                let next = row
                switch (event.key) {
                case Qt.Key_Left:     next = Math.max(0, row - 1); break
                case Qt.Key_Right:    next = Math.min(count - 1, row + 1); break
                case Qt.Key_Up:       next = Math.max(0, row - columns); break
                case Qt.Key_Down:     next = Math.min(count - 1, row + columns); break
                case Qt.Key_Home:     next = 0; break
                case Qt.Key_End:      next = count - 1; break
                case Qt.Key_PageUp:   next = Math.max(0, row - columns * 3); break
                case Qt.Key_PageDown: next = Math.min(count - 1, row + columns * 3); break
                default: return
                }
                const toggle = (event.modifiers & Qt.ControlModifier) !== 0
                const range = (event.modifiers & Qt.ShiftModifier) !== 0
                explorer.select(next, toggle, range)
                grid.keyboardRow = next
                grid.currentIndex = next
                grid.positionViewAtIndex(next, GridView.Contain)
                event.accepted = true
            }
            Component.onCompleted: {
                grid.forceActiveFocus()
                grid.currentIndex = -1
            }
            Connections {
                target: explorer
                function onLocationChanged() {
                    grid.keyboardRow = -1
                    grid.currentIndex = -1
                    grid.positionViewAtBeginning()
                }
            }
            delegate: Item {
                id: entry
                required property int index
                required property var modelData
                width: grid.cellWidth
                height: grid.cellHeight
                Rectangle {
                    anchors.fill: parent
                    anchors.margins: 3
                    radius: 10
                    color: explorer.selectedRows.indexOf(entry.index) >= 0 ? root.tone("#946039e5")
                         : fileMouse.containsMouse ? root.tone("#524d70c0") : "transparent"
                }
                Image {
                    id: fileIcon
                    width: explorer.iconSize
                    height: width
                    x: explorer.listMode ? 6 : (parent.width - width) / 2
                    y: explorer.listMode ? 4 : 2
                    fillMode: Image.PreserveAspectFit
                    sourceSize.width: width
                    sourceSize.height: height
                    source: entry.modelData.folder && !explorer.systemFileIcons
                            ? root.folder(root.glyph(entry.modelData.name))
                            : "image://fileicons/" + (explorer.systemFileIcons ? "system/" : "original/")
                                + encodeURIComponent(entry.modelData.file)
                }
                Caption {
                    x: explorer.listMode ? fileIcon.width + 14 : 5
                    y: explorer.listMode ? 0 : fileIcon.height - 3
                    width: parent.width - x - 5
                    height: explorer.listMode ? parent.height : 31
                    horizontalAlignment: explorer.listMode ? Text.AlignLeft : Text.AlignHCenter
                    text: entry.modelData.name
                    elide: Text.ElideMiddle
                    font.pixelSize: 17
                }
                Item {
                    id: dragItem
                    Connections {
                        target: fileMouse.drag
                        function onActiveChanged() {
                            if (fileMouse.drag.active) fileMouse.wasDragged = true
                        }
                    }
                }
                MouseArea {
                    id: fileMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    property bool wasDragged: false
                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                    drag.target: explorer.trash ? null : dragItem
                    onPressed: mouse => {
                        grid.forceActiveFocus()
                        grid.currentIndex = entry.index
                        grid.keyboardRow = entry.index
                        wasDragged = false
                        const selected = explorer.selectedRows.indexOf(entry.index) >= 0
                        const toggle = (mouse.modifiers & Qt.ControlModifier) !== 0
                        const range = (mouse.modifiers & Qt.ShiftModifier) !== 0
                        if (!selected || toggle || range) explorer.select(entry.index, toggle, range)
                    }
                    onReleased: mouse => {
                        if (!wasDragged || mouse.button !== Qt.LeftButton) return
                        const viewport = mapToItem(grid, mouse.x, mouse.y)
                        if (!grid.contains(viewport)) return
                        const point = mapToItem(grid.contentItem, mouse.x, mouse.y)
                        const row = grid.indexAt(point.x, point.y)
                        if (row >= 0 && explorer.dropSelection(row))
                            explorer.select(-1, false, false)
                    }
                    onClicked: mouse => {
                        if (mouse.button === Qt.RightButton) {
                            const pos = mapToItem(root, mouse.x, mouse.y)
                            explorer.menu(entry.index, pos.x, pos.y)
                        } else if (!(mouse.modifiers & (Qt.ControlModifier | Qt.ShiftModifier))) {
                            explorer.select(entry.index, false, false)
                        }
                    }
                    onDoubleClicked: mouse => {
                        if (mouse.button === Qt.LeftButton) explorer.open(entry.index)
                    }
                }
            }
        }
    }

    Item {
        id: footer
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 36
        Caption {
            id: status
            x: 17
            width: parent.width - 335
            height: parent.height
            elide: Text.ElideRight
            color: "#c3c5ef"
            font.pixelSize: 13
            Connections { target: explorer; function onMessage(text) { status.text = text } }
        }
        Row {
            anchors.right: parent.right
            anchors.rightMargin: 19
            anchors.verticalCenter: parent.verticalCenter
            spacing: 12
            Caption { text: "Tamaño de iconos:"; height: 22; font.pixelSize: 15 }
            Item {
                id: slider
                width: 137
                height: 22
                readonly property real fraction: (explorer.iconSize - 16) / 112
                Rectangle { y: 8; width: parent.width; height: 7; radius: 4; color: root.tone("#796ec4") }
                Rectangle { y: 8; width: slider.width * slider.fraction; height: 7; radius: 4; color: root.tone("#56c8f8") }
                Rectangle {
                    x: slider.fraction * (slider.width - width)
                    y: 3
                    width: 17
                    height: 17
                    radius: 9
                    color: "white"
                    border.color: root.tone("#a874ff")
                }
                MouseArea {
                    anchors.fill: parent
                    function setSize(x) {
                        explorer.iconSize = Math.round(16 + Math.max(0, Math.min(1, x / width)) * 112)
                    }
                    onPressed: mouse => setSize(mouse.x)
                    onPositionChanged: mouse => { if (pressed) setSize(mouse.x) }
                }
            }
        }
    }

    MouseArea {
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        width: 20
        height: 20
        cursorShape: Qt.SizeFDiagCursor
        visible: !explorer.maximized
        onPressed: explorer.resizeWindow(Qt.RightEdge | Qt.BottomEdge)
    }

    Timer {
        id: tooltipDelay
        interval: 450
        onTriggered: buttonTooltip.visible = root.hoveredButton !== null
    }

    Rectangle {
        id: buttonTooltip
        readonly property point buttonTop: root.hoveredButton
            ? root.hoveredButton.mapToItem(root, root.hoveredButton.width / 2, 0)
            : Qt.point(0, 0)
        readonly property real buttonBottom: buttonTop.y + (root.hoveredButton ? root.hoveredButton.height : 0)
        x: Math.max(8, Math.min(root.width - width - 8, buttonTop.x - width / 2))
        y: buttonBottom + height + 7 <= root.height ? buttonBottom + 7 : buttonTop.y - height - 7
        width: tooltipText.implicitWidth + 20
        height: tooltipText.implicitHeight + 12
        z: 10
        visible: false
        radius: 7
        color: root.tone("#252059")
        border.color: root.tone("#9186db")
        Caption {
            id: tooltipText
            anchors.centerIn: parent
            font.pixelSize: 14
            text: root.hoveredButton ? root.hoveredButton.label : ""
        }
    }

    readonly property bool textEditing: address.activeFocus || search.activeFocus

    Shortcut { sequence: "Ctrl+T"; onActivated: explorer.addTab(explorer.trash ? explorer.places[0].path : explorer.path) }
    Shortcut { sequence: "Ctrl+W"; onActivated: explorer.closeTab(explorer.activeTab) }
    Shortcut { sequence: "Ctrl+L"; onActivated: { address.forceActiveFocus(); address.selectAll() } }
    Shortcut { sequence: "Ctrl+F"; onActivated: search.forceActiveFocus() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: explorer.command("close") }
    Shortcut { sequence: "F5"; onActivated: explorer.command("refresh") }
    Shortcut { sequence: "Alt+Left"; onActivated: explorer.command("back") }
    Shortcut { sequence: "Alt+Right"; onActivated: explorer.command("forward") }
    Shortcut { sequence: "Alt+Up"; onActivated: explorer.command("up") }
    Shortcut { sequence: "Alt+Home"; onActivated: explorer.navigate(explorer.places[0].path) }
    Shortcut { sequence: "Ctrl+A"; enabled: !root.textEditing; onActivated: explorer.selectAll() }
    Shortcut { sequence: "Ctrl+C"; enabled: !root.textEditing; onActivated: explorer.command("document") }
    Shortcut { sequence: "Ctrl+X"; enabled: !root.textEditing; onActivated: explorer.command("cut") }
    Shortcut { sequence: "Ctrl+V"; enabled: !root.textEditing; onActivated: explorer.command("paste") }
    Shortcut { sequence: "F2"; enabled: !root.textEditing; onActivated: explorer.command("rename") }
    Shortcut { sequence: "Delete"; enabled: !root.textEditing; onActivated: explorer.command("delete") }
    Shortcut { sequence: "Shift+Delete"; enabled: !root.textEditing; onActivated: explorer.command("delete-permanent") }
    Shortcut { sequence: "Backspace"; enabled: !root.textEditing; onActivated: explorer.command("up") }
    Shortcut { sequence: "Return"; enabled: !root.textEditing; onActivated: explorer.openSelection() }
    Shortcut { sequence: "Enter"; enabled: !root.textEditing; onActivated: explorer.openSelection() }
    Shortcut { sequence: "Ctrl+Shift+N"; enabled: !root.textEditing && !explorer.trash; onActivated: explorer.command("folder") }
    Shortcut { sequence: "Ctrl+H"; onActivated: explorer.command("toggle-hidden") }

}
