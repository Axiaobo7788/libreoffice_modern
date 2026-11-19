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

    function focusOpenFile() {
        openFile.forceActiveFocus(Qt.OtherFocusReason)
    }

    Component.onCompleted: recentDocuments.refreshAvailability()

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
                Label {
                    text: qsTr("Recent Documents")
                    color: LmTheme.text
                    font.bold: true
                }
                ListView {
                    id: recentList
                    objectName: "startWriterRecentList"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    activeFocusOnTab: count > 0
                    keyNavigationEnabled: true
                    Accessible.role: Accessible.List
                    Accessible.name: qsTr("Recent Documents")
                    model: root.recentDocuments.entries
                    function openCurrent() {
                        const entry = root.recentDocuments.entries[currentIndex]
                        if (entry?.available)
                            root.recentDocumentRequested(entry.url)
                    }
                    Keys.onReturnPressed: openCurrent()
                    Keys.onEnterPressed: openCurrent()
                    Keys.onSpacePressed: openCurrent()
                    ScrollBar.vertical: ScrollBar {}
                    delegate: ItemDelegate {
                        required property var modelData
                        width: recentList.width
                        text: modelData.displayName
                        enabled: modelData.available
                        highlighted: ListView.isCurrentItem && recentList.activeFocus
                        activeFocusOnTab: false
                        Accessible.role: Accessible.ListItem
                        Accessible.name: text
                        Accessible.selected: ListView.isCurrentItem
                        onClicked: root.recentDocumentRequested(modelData.url)
                    }
                }
            }
        }
    }
}
