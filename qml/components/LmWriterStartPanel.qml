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
    required property bool fileDropEnabled
    signal documentRequested(url target)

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

    component LauncherButton: LmButton {
        id: launcher
        required property string iconFile
        icon.source: "../assets/classic/colibre/"
                     + (LmTheme.effectiveDark ? "dark/" : "light/") + iconFile
        implicitHeight: Math.max(LmTheme.controlHeight,
                                 implicitContentHeight + topPadding + bottomPadding)
        contentItem: RowLayout {
            spacing: LmTheme.spacing
            readonly property bool truncated: launcherLabel.truncated
            Image {
                objectName: "startWriterLauncherIcon"
                Layout.preferredWidth: 32
                Layout.preferredHeight: 32
                source: launcher.icon.source
                fillMode: Image.PreserveAspectFit
            }
            Text {
                id: launcherLabel
                Layout.fillWidth: true
                text: launcher.text
                color: LmTheme.text
                font: launcher.labelFont
                elide: Text.ElideRight
            }
        }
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
            LauncherButton {
                id: openFile
                classicStyle: root.classicStyle
                objectName: "startWriterOpenFile"
                Layout.fillWidth: true
                iconFile: "start-open-file.png"
                text: qsTr("Open File")
                Keys.onReturnPressed: click()
                Keys.onEnterPressed: click()
                onClicked: root.openFileRequested()
            }
            LauncherButton {
                classicStyle: root.classicStyle
                objectName: "startWriterNewDocument"
                Layout.fillWidth: true
                iconFile: "start-new-writer.png"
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
            border.color: recentList.activeFocus || fileDropArea.containsDrag
                ? (root.classicStyle?.controlFocus ?? LmTheme.accent)
                : (root.classicStyle?.controlBorder ?? LmTheme.border)
            border.width: recentList.activeFocus || fileDropArea.containsDrag ? LmTheme.focusWidth : 1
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
                GridView {
                    id: recentList
                    objectName: "startWriterRecentList"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    cellWidth: Math.min(width, 156)
                    cellHeight: 156
                    // Release the empty view's Tab stop after focus has left.
                    activeFocusOnTab: count > 0 || activeFocus
                    keyNavigationEnabled: true
                    Accessible.role: Accessible.List
                    Accessible.name: qsTr("Recent Documents")
                    model: root.recentDocuments.entries
                    Label {
                        parent: recentList
                        objectName: "startWriterEmptyHistoryHint"
                        anchors.centerIn: parent
                        width: Math.max(0, parent.width - 2 * LmTheme.pageMargin)
                        visible: recentList.count === 0 && !root.recentDocuments.storageError
                        text: qsTr("Drop an ODT or DOCX file here, or use Open File or Writer Document.")
                        color: LmTheme.text
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                    }
                    DropArea {
                        id: fileDropArea
                        parent: recentList
                        anchors.fill: parent
                        enabled: root.fileDropEnabled && !root.recentActionsOpen
                        function canOpen(event) {
                            return (event.supportedActions & Qt.CopyAction) !== 0
                                && event.hasUrls && event.urls.length === 1
                                && documentSession.canOpenDroppedWriterDocument(event.urls[0])
                        }
                        onEntered: drag => {
                            if (canOpen(drag))
                                drag.accept(Qt.CopyAction)
                            else
                                drag.accepted = false
                        }
                        onDropped: drop => {
                            if (!enabled || !canOpen(drop)) {
                                drop.accepted = false
                                return
                            }
                            drop.accept(Qt.CopyAction)
                            root.documentRequested(drop.urls[0])
                        }
                    }
                    function openCurrent() {
                        const entry = root.recentDocuments.entries[currentIndex]
                        if (entry?.available)
                            root.documentRequested(entry.url)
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
                    delegate: Item {
                        id: card
                        required property var modelData
                        required property int index
                        readonly property bool current: GridView.isCurrentItem
                        width: recentList.cellWidth
                        height: recentList.cellHeight
                        HoverHandler { id: cardHover }
                        ItemDelegate {
                            id: recentCard
                            objectName: "startWriterRecentCard-" + card.index
                            anchors.fill: parent
                            anchors.margins: LmTheme.spacing / 2
                            text: card.modelData.displayName
                            enabled: card.modelData.available
                            highlighted: card.current && recentList.activeFocus
                            activeFocusOnTab: false
                            Accessible.role: Accessible.ListItem
                            Accessible.name: text
                            Accessible.selected: card.current
                            ToolTip.text: text
                            ToolTip.visible: hovered && cardName.truncated
                            onClicked: root.documentRequested(card.modelData.url)
                            background: Rectangle {
                                color: recentCard.highlighted ? LmTheme.selected
                                    : cardHover.hovered ? (root.classicStyle?.controlHover ?? LmTheme.elevated)
                                    : "transparent"
                                border.color: recentCard.highlighted
                                    ? (root.classicStyle?.controlFocus ?? LmTheme.accent) : "transparent"
                            }
                            contentItem: Column {
                                spacing: LmTheme.spacing
                                Image {
                                    objectName: "startWriterRecentIcon-" + card.index
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    width: Math.min(96, parent.width)
                                    height: Math.min(width, parent.height * 0.6)
                                    fillMode: Image.PreserveAspectFit
                                    opacity: recentCard.enabled ? 1 : 0.55
                                    // The fixed icon represents the file type. Loading the
                                    // Start Center does not read the document for a preview.
                                    source: "../assets/classic/colibre/"
                                        + (LmTheme.effectiveDark ? "dark/" : "light/") + "start-writer128.png"
                                    Accessible.ignored: true
                                }
                                Label {
                                    id: cardName
                                    objectName: "startWriterRecentName-" + card.index
                                    width: parent.width
                                    text: recentCard.text
                                    color: recentCard.enabled ? LmTheme.text : LmTheme.muted
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignTop
                                    wrapMode: Text.Wrap
                                    maximumLineCount: 2
                                    elide: Text.ElideRight
                                    Accessible.ignored: true
                                }
                            }
                        }
                        LmButton {
                            objectName: "startWriterRecentRemove-" + card.index
                            anchors.top: recentCard.top
                            anchors.right: recentCard.right
                            classicStyle: root.classicStyle
                            text: "×"
                            flatWhenIdle: true
                            focusPolicy: Qt.NoFocus
                            visible: cardHover.hovered || (card.current && recentList.activeFocus)
                            Accessible.name: qsTr("Remove %1 from Recent Documents").arg(card.modelData.displayName)
                            ToolTip.text: Accessible.name
                            ToolTip.visible: hovered
                            onClicked: recentList.removeEntry(card.modelData.url, card.index)
                        }
                    }
                }
            }
        }
    }
}
