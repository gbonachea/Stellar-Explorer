import QtQuick
import StellarExplorer 1.0

Item {
    id: root
    width: 625
    height: 525
    focus: true

    property int page: 0
    property bool showHidden
    property bool showThumbnails
    property bool autoExec
    property bool systemFileIcons
    property string viewMode
    property string accent: "#0078d7"
    property color savedAccent: "#0078d7"
    property string qtVersion
    readonly property bool validAccent: /^#[0-9a-fA-F]{6}$/.test(accent)
    readonly property color previewAccent: validAccent ? accent : savedAccent

    function tone(base) { return frame.tone(base, previewAccent) }
    function tabImage(active) {
        return "image://stellar-theme/tab-" + (active ? "active" : "idle")
            + ".svg/" + previewAccent.toString().slice(1)
    }

    Component.onCompleted: {
        const values = settingsDialog.preferences()
        showHidden = values.show_hidden
        showThumbnails = values.show_thumbnails
        autoExec = values.auto_exec
        systemFileIcons = values.system_file_icons
        viewMode = values.view_mode
        if (/^#[0-9a-fA-F]{6}$/.test(values.accent_color)) {
            savedAccent = values.accent_color
            accent = values.accent_color
        }
        extensions.text = values.exec_extensions
        qtVersion = values.qt_version
    }

    Keys.onEscapePressed: settingsDialog.cancel()

    component Label: Text {
        color: "#f6f4ff"
        font.pixelSize: 15
        verticalAlignment: Text.AlignVCenter
    }

    component Action: Rectangle {
        id: action
        property string label
        property string icon
        property bool selected: false
        property bool tab: false
        property bool swatch: false
        signal clicked()
        implicitWidth: icon.length ? 36 : buttonText.implicitWidth + 26
        implicitHeight: 35
        radius: action.tab ? 0 : 9
        color: action.tab ? "transparent" : root.tone(action.selected ? "#743ee9"
               : hover.containsMouse ? "#554798" : "#392d76")
        border.color: root.tone(action.activeFocus ? "#e5caff" : "#7462b5")
        border.width: action.tab ? 0 : 1
        opacity: enabled ? 1 : 0.5
        activeFocusOnTab: true
        Accessible.role: Accessible.Button
        Accessible.name: label
        Accessible.onPressAction: action.clicked()
        BorderImage {
            anchors.fill: parent
            visible: action.tab
            source: root.tabImage(action.selected)
            border.left: 28
            border.right: 28
        }
        Image {
            anchors.centerIn: parent
            width: 19
            height: 19
            source: action.icon ? "qrc:/icons/line/" + action.icon + ".svg" : ""
        }
        Label {
            id: buttonText
            anchors.centerIn: parent
            visible: !action.icon && (!action.swatch || action.selected)
            text: action.swatch ? "✓" : action.label
            font.weight: action.selected ? Font.DemiBold : Font.Normal
        }
        MouseArea {
            id: hover
            anchors.fill: parent
            hoverEnabled: true
            onClicked: action.clicked()
        }
        Keys.onSpacePressed: clicked()
        Keys.onReturnPressed: clicked()
    }

    component Toggle: Item {
        id: toggle
        property string label
        property bool checked
        signal toggled()
        height: 35
        activeFocusOnTab: true
        Accessible.role: Accessible.CheckBox
        Accessible.name: label
        Accessible.checkable: true
        Accessible.checked: checked
        Accessible.onToggleAction: toggle.toggled()
        Label { height: parent.height; text: toggle.label }
        Rectangle {
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            width: 42
            height: 22
            radius: 11
            color: root.tone(toggle.checked ? "#8143ef" : "#35316b")
            border.color: root.tone(toggle.activeFocus ? "#e5caff" : "#8072c2")
            Rectangle {
                x: toggle.checked ? parent.width - width - 3 : 3
                anchors.verticalCenter: parent.verticalCenter
                width: 16
                height: 16
                radius: 8
                color: toggle.checked ? "#ffffff" : "#beb8dc"
            }
        }
        MouseArea { anchors.fill: parent; onClicked: toggle.toggled() }
        Keys.onSpacePressed: toggled()
    }

    component Card: Rectangle {
        width: parent.width
        radius: 13
        color: root.tone("#9e202d69")
        border.color: root.tone("#635fb2")
    }

    component Field: Rectangle {
        id: field
        property alias text: input.text
        property string label
        signal edited(string value)
        height: 34
        radius: 8
        color: root.tone("#9c354581")
        border.color: root.tone(input.activeFocus ? "#c8b0ff" : "#7979c0")
        TextInput {
            id: input
            anchors.fill: parent
            anchors.leftMargin: 10
            anchors.rightMargin: 10
            color: "#f6f4ff"
            selectionColor: root.tone("#6039e5")
            font.pixelSize: 14
            verticalAlignment: Text.AlignVCenter
            selectByMouse: true
            clip: true
            activeFocusOnTab: true
            Accessible.name: field.label
            onTextEdited: field.edited(text)
        }
    }

    component SwatchGradient: Gradient {
        id: swatchGradient
        property color sample
        GradientStop { position: 0; color: frame.tone("#743ee9", swatchGradient.sample) }
        GradientStop { position: 1; color: frame.tone("#242065", swatchGradient.sample) }
    }

    ExplorerFrame { id: frame; anchors.fill: parent; accent: root.previewAccent }

    Item {
        id: header
        width: parent.width
        height: 67
        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.OpenHandCursor
            onPressed: settingsDialog.moveWindow()
        }
        Row {
            x: 20
            anchors.verticalCenter: parent.verticalCenter
            spacing: 12
            Image {
                anchors.verticalCenter: parent.verticalCenter
                width: 30
                height: 30
                source: "qrc:/icons/line/gear.svg"
            }
            Column {
                Label { text: "Ajustes"; font.pixelSize: 23; font.weight: Font.DemiBold }
                Label { text: "Personaliza Stellar Explorer"; font.pixelSize: 13; color: "#cbc8f2" }
            }
        }
        Action {
            anchors.right: parent.right
            anchors.rightMargin: 14
            anchors.verticalCenter: parent.verticalCenter
            icon: "close"
            label: "Cerrar ajustes"
            color: root.tone("#443883")
            onClicked: settingsDialog.cancel()
        }
    }

    Row {
        id: pages
        x: 17
        anchors.top: header.bottom
        spacing: -3
        Repeater {
            model: ["General", "Temas", "Acerca de"]
            delegate: Action {
                required property int index
                required property string modelData
                width: 135
                height: 39
                label: modelData
                tab: true
                selected: root.page === index
                onClicked: root.page = index
            }
        }
    }

    Rectangle {
        anchors.top: pages.bottom
        anchors.bottom: footer.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: 15
        anchors.rightMargin: 15
        anchors.bottomMargin: 1
        radius: 13
        color: root.tone("#58142a61")
        border.color: root.tone("#7673c7")

        Column {
            anchors.fill: parent
            anchors.margins: 13
            spacing: 11
            visible: root.page === 0
            Card {
                height: 158
                Column {
                    anchors.fill: parent
                    anchors.margins: 13
                    spacing: 3
                    Label { text: "Visualización"; font.pixelSize: 17; font.weight: Font.DemiBold }
                    Toggle {
                        width: parent.width
                        label: "Mostrar archivos ocultos"
                        checked: root.showHidden
                        onToggled: root.showHidden = !root.showHidden
                    }
                    Toggle {
                        width: parent.width
                        label: "Mostrar miniaturas de imágenes"
                        checked: root.showThumbnails
                        onToggled: root.showThumbnails = !root.showThumbnails
                    }
                    Row {
                        spacing: 8
                        Label { height: 34; width: 95; text: "Tipo de vista" }
                        Repeater {
                            model: ["Lista", "Iconos", "Iconos grandes"]
                            delegate: Action {
                                required property string modelData
                                height: 32
                                label: modelData
                                selected: root.viewMode === modelData
                                onClicked: root.viewMode = modelData
                            }
                        }
                    }
                }
            }
            Card {
                height: 130
                Column {
                    anchors.fill: parent
                    anchors.margins: 13
                    spacing: 5
                    Label { text: "Permisos"; font.pixelSize: 17; font.weight: Font.DemiBold }
                    Toggle {
                        width: parent.width
                        label: "Dar permisos de ejecución automáticamente a scripts"
                        checked: root.autoExec
                        onToggled: root.autoExec = !root.autoExec
                    }
                    Item {
                        width: parent.width
                        height: 34
                        Label {
                            id: extensionsLabel
                            height: parent.height
                            text: "Extensiones ejecutables"
                        }
                        Field {
                            id: extensions
                            anchors.left: extensionsLabel.right
                            anchors.leftMargin: 12
                            anchors.right: parent.right
                            label: extensionsLabel.text
                        }
                    }
                }
            }
        }

        Column {
            anchors.fill: parent
            anchors.margins: 13
            spacing: 11
            visible: root.page === 1
            Card {
                height: 112
                Column {
                    anchors.fill: parent
                    anchors.margins: 13
                    spacing: 8
                    Label { text: "Color de acento"; font.pixelSize: 17; font.weight: Font.DemiBold }
                    Row {
                        spacing: 9
                        Field {
                            width: 105
                            label: "Color de acento en formato hexadecimal"
                            text: root.accent
                            onEdited: value => root.accent = value
                        }
                        Rectangle {
                            width: 34
                            height: 34
                            radius: 8
                            border.color: root.tone("#7979c0")
                            gradient: SwatchGradient { sample: root.previewAccent }
                            Accessible.name: "Vista previa del color actual"
                        }
                        Repeater {
                            model: ["#0078d7", "#434aed", "#7844ed", "#b346da", "#29abd1", "#23a789"]
                            delegate: Action {
                                required property string modelData
                                width: 33
                                gradient: SwatchGradient { sample: modelData }
                                label: modelData
                                swatch: true
                                selected: root.accent.toLowerCase() === modelData
                                onClicked: root.accent = modelData
                            }
                        }
                    }
                    Label {
                        text: root.validAccent ? "Guarda los cambios para aplicar el color al explorador."
                                               : "Usa un color con el formato #RRGGBB."
                        color: root.validAccent ? "#cbc8f2" : "#ffc6da"
                        font.pixelSize: 13
                    }
                }
            }
            Card {
                height: 116
                Column {
                    anchors.fill: parent
                    anchors.margins: 13
                    spacing: 8
                    Label { text: "Iconos de archivos y carpetas"; font.pixelSize: 17; font.weight: Font.DemiBold }
                    Row {
                        spacing: 8
                        Action {
                            label: "Estelar"
                            selected: !root.systemFileIcons
                            onClicked: root.systemFileIcons = false
                        }
                        Action {
                            label: "Del sistema"
                            selected: root.systemFileIcons
                            onClicked: root.systemFileIcons = true
                        }
                    }
                    Label {
                        text: "Los botones y controles de la ventana conservan sus iconos."
                        color: "#cbc8f2"
                        font.pixelSize: 13
                    }
                }
            }
        }

        Column {
            visible: root.page === 2
            anchors.centerIn: parent
            spacing: 9
            Image {
                anchors.horizontalCenter: parent.horizontalCenter
                width: 82
                height: 82
                source: "qrc:/icons/stellar-folder.svg"
            }
            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Stellar Explorer"
                font.pixelSize: 27
                font.weight: Font.DemiBold
            }
            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Gestor de archivos para Linux"
                color: "#cbc8f2"
            }
            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Versión 2.0 · Qt " + root.qtVersion
                color: "#cbc8f2"
            }
            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "© 2026"
                color: "#cbc8f2"
            }
            Action {
                anchors.horizontalCenter: parent.horizontalCenter
                label: "GitHub"
                onClicked: Qt.openUrlExternally("https://github.com/gbonachea/Stellar-Explorer")
            }
        }
    }

    Item {
        id: footer
        anchors.bottom: parent.bottom
        width: parent.width
        height: 62
        Row {
            anchors.right: parent.right
            anchors.rightMargin: 17
            anchors.verticalCenter: parent.verticalCenter
            spacing: 10
            Action { label: "Cancelar"; onClicked: settingsDialog.cancel() }
            Action {
                label: "Guardar"
                selected: true
                enabled: root.validAccent
                onClicked: settingsDialog.savePreferences({
                    show_hidden: root.showHidden,
                    show_thumbnails: root.showThumbnails,
                    view_mode: root.viewMode,
                    auto_exec: root.autoExec,
                    system_file_icons: root.systemFileIcons,
                    exec_extensions: extensions.text,
                    accent_color: root.accent
                })
            }
        }
    }
}
