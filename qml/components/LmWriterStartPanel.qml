pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    required property var recentDocuments
    property LmClassicStyle classicStyle: null
    signal openFileRequested()
    signal newWriterRequested()
    signal recentDocumentRequested(url target)

    readonly property bool compact: width < 560
    readonly property bool recentActionsOpen: actionsMenu.visible

    function focusOpenFile() {
        openFile.forceActiveFocus(Qt.OtherFocusReason)
    }

    function focusRecentOrOpenFile() {
        if (recentList.count > 0)
            recentList.forceActiveFocus(Qt.ShortcutFocusReason)
        else
            root.focusOpenFile()
    }

    GridLayout {
        anchors.fill: parent
        anchors.margins: LmTheme.pageMargin
        columns: root.compact ? 1 : 2
        columnSpacing: LmTheme.spacing * 2
        rowSpacing: LmTheme.spacing

        ColumnLayout {
            Layout.alignment: Qt.AlignTop
            Layout.fillWidth: root.compact
            Layout.preferredWidth: 232
            LmButton {
                id: openFile
                classicStyle: root.classicStyle
                objectName: "startWriterOpenFile"
                Layout.fillWidth: true
                text: qsTr("Open File")
                Keys.onReturnPressed: click()
                Keys.onEnterPressed: click()
                onClicked: root.openFileRequested()
            }
            LmButton {
                classicStyle: root.classicStyle
                objectName: "startWriterNewDocument"
                Layout.fillWidth: true
                text: qsTr("Writer Document")
                Keys.onReturnPressed: click()
                Keys.onEnterPressed: click()
                onClicked: root.newWriterRequested()
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: root.classicStyle?.field ?? LmTheme.surface
            border.color: recentList.activeFocus
                ? (root.classicStyle?.controlFocus ?? LmTheme.accent)
                : (root.classicStyle?.controlBorder ?? LmTheme.border)
            border.width: recentList.activeFocus ? LmTheme.focusWidth : 1
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: LmTheme.spacing
                RowLayout {
                    Layout.fillWidth: true
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("Recent Documents")
                        color: LmTheme.text
                        font.bold: true
                        elide: Text.ElideRight
                    }
                    LmButton {
                        id: recentActions
                        classicStyle: root.classicStyle
                        objectName: "startWriterRecentActions"
                        text: "☰"
                        checked: actionsMenu.visible
                        Accessible.name: qsTr("Actions")
                        ToolTip.text: Accessible.name
                        ToolTip.visible: hovered && !actionsMenu.visible
                        onClicked: {
                            const anchor = mapToItem(null, width, height)
                            actionsMenu.popup(Qt.point(Math.max(4, anchor.x - actionsMenu.width), anchor.y))
                        }
                        onVisibleChanged: if (!visible) actionsMenu.close()
                    }
                    Menu {
                        id: actionsMenu
                        objectName: "startWriterRecentActionsMenu"
                        parent: Overlay.overlay
                        width: 240
                        contentItem: ListView {
                            implicitHeight: contentHeight
                            model: actionsMenu.contentModel
                            currentIndex: actionsMenu.currentIndex
                            interactive: false
                            focus: true
                            // Qt Menu otherwise closes on the modifier press
                            // before the F in Alt+F arrives. The pinned Start
                            // Center keeps this separate actions menu open.
                            Keys.onPressed: event => {
                                if (event.key === Qt.Key_Alt)
                                    event.accepted = true
                            }
                        }
                        onClosed: if (recentActions.visible) recentActions.forceActiveFocus()
                        MenuItem {
                            objectName: "startWriterClearRecentDocuments"
                            text: qsTr("Clear Recent Documents")
                            enabled: root.recentDocuments.count > 0 || !!root.recentDocuments.storageError
                            onTriggered: root.recentDocuments.clear()
                        }
                        MenuItem {
                            objectName: "startWriterClearUnavailable"
                            text: qsTr("Clear Unavailable Files")
                            enabled: root.recentDocuments.count > 0
                            onTriggered: root.recentDocuments.clearUnavailable()
                        }
                    }
                }
                Label {
                    Layout.fillWidth: true
                    visible: text.length > 0
                    text: root.recentDocuments.storageError
                    color: LmTheme.error
                    wrapMode: Text.WordWrap
                }
                ListView {
                    id: recentList
                    objectName: "startWriterRecentList"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    // Release the empty list's Tab stop after focus has left.
                    activeFocusOnTab: count > 0 || activeFocus
                    keyNavigationEnabled: true
                    Accessible.role: Accessible.List
                    Accessible.name: qsTr("Recent Documents")
                    model: root.recentDocuments.entries
                    function openCurrent() {
                        const entry = root.recentDocuments.entries[currentIndex]
                        if (entry?.available)
                            root.recentDocumentRequested(entry.url)
                    }
                    function removeEntry(url, index) {
                        if (!root.recentDocuments.removeDocument(url))
                            return
                        if (root.recentDocuments.count === 0) {
                            root.focusOpenFile()
                        } else {
                            currentIndex = Math.min(index, root.recentDocuments.count - 1)
                            forceActiveFocus()
                        }
                    }
                    Keys.onReturnPressed: openCurrent()
                    Keys.onEnterPressed: openCurrent()
                    Keys.onSpacePressed: openCurrent()
                    Keys.onDeletePressed: {
                        const entry = root.recentDocuments.entries[currentIndex]
                        if (entry)
                            removeEntry(entry.url, currentIndex)
                    }
                    ScrollBar.vertical: ScrollBar {}
                    delegate: RowLayout {
                        id: row
                        required property var modelData
                        required property int index
                        readonly property bool current: ListView.isCurrentItem
                        width: recentList.width
                        spacing: 0
                        HoverHandler { id: rowHover }
                        ItemDelegate {
                            Layout.fillWidth: true
                            text: row.modelData.displayName
                            enabled: row.modelData.available
                            highlighted: row.current && recentList.activeFocus
                            activeFocusOnTab: false
                            Accessible.role: Accessible.ListItem
                            Accessible.name: text
                            Accessible.selected: row.current
                            onClicked: root.recentDocumentRequested(row.modelData.url)
                        }
                        LmButton {
                            objectName: "startWriterRecentRemove-" + row.index
                            classicStyle: root.classicStyle
                            text: "×"
                            flatWhenIdle: true
                            focusPolicy: Qt.NoFocus
                            visible: rowHover.hovered || (row.current && recentList.activeFocus)
                            Accessible.name: qsTr("Remove %1 from Recent Documents").arg(row.modelData.displayName)
                            ToolTip.text: Accessible.name
                            ToolTip.visible: hovered
                            onClicked: recentList.removeEntry(row.modelData.url, row.index)
                        }
                    }
                }
            }
        }
    }
}
