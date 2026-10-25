import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
Rectangle {
    id: root
    objectName: "classicSidebar"
    property int deck: 0
    signal collapseRequested()
    signal commentNavigationRequested(string commentId)
    signal commentDeletionRequested(string commentId)
    signal redlineNavigationRequested(string redlineId)
    signal redlineDecisionRequested(string redlineId, bool accept)
    signal redlineBulkDecisionRequested(bool accept)
    signal paragraphStyleApplicationRequested(string styleName)
    signal paragraphStyleCreationRequested()
    signal paragraphStyleDeletionRequested(string styleName)
    color: LmTheme.surface; border.color: LmTheme.border

    // LibreOffice 25.8.3.2 Sidebar.xcu deck titles. The numeric values are
    // the bounded Qt panel identities, not UNO command or protocol values.
    function deckTitle() {
        switch (root.deck) {
        case 0: return qsTranslate("LibreOfficeSidebar", "Properties")
        case 1: return qsTranslate("LibreOfficeSidebar", "Styles")
        case 3: return qsTranslate("LibreOfficeSidebar", "Navigator")
        case 4: return qsTranslate("LibreOfficeSidebar", "Comments")
        case 5: return qsTranslate("LibreOfficeSidebar", "Manage Changes")
        }
        return ""
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        Rectangle {
            id: titleBar
            objectName: "classicSidebarTitleBar"
            Layout.fillWidth: true
            Layout.minimumHeight: LmTheme.controlHeight
            Layout.preferredHeight: LmTheme.controlHeight
            Layout.maximumHeight: LmTheme.controlHeight
            color: LmTheme.elevated
            border.color: LmTheme.border
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: LmTheme.spacing
                spacing: 4
                Text {
                    id: deckTitleLabel
                    objectName: "classicSidebarDeckTitle"
                    Layout.fillWidth: true
                    text: root.deckTitle()
                    color: LmTheme.text
                    font.pixelSize: LmTheme.bodySize
                    font.bold: true
                    elide: Text.ElideRight
                    Accessible.name: text
                    Accessible.role: Accessible.StaticText
                }
                LmButton {
                    objectName: "classicSidebarClose"
                    implicitWidth: LmTheme.controlHeight
                    implicitHeight: LmTheme.controlHeight
                    text: "×"
                    Accessible.name: qsTranslate("LibreOfficeSidebar", "Close Sidebar Deck")
                    ToolTip.visible: hovered
                    ToolTip.text: Accessible.name
                    onClicked: root.collapseRequested()
                }
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.margins: 12
            spacing: LmTheme.spacing
        RowLayout {
            visible: root.deck === 0
            LmButton { text: "B"; enabled: commandRegistry.get("writer.bold").enabled; checked: commandRegistry.get("writer.bold").checked; onClicked: commandRegistry.trigger("writer.bold"); Accessible.name: qsTr("Bold · live") }
            LmButton { text: "I"; enabled: commandRegistry.get("writer.italic").enabled; checked: commandRegistry.get("writer.italic").checked; onClicked: commandRegistry.trigger("writer.italic"); Accessible.name: qsTr("Italic · live") }
        }
        Item {
            visible: root.deck === 0
            Layout.fillHeight: visible
        }
        ColumnLayout {
            visible: root.deck === 1
            Layout.fillWidth: true; Layout.fillHeight: true
            spacing: 4
            RowLayout {
                Layout.fillWidth: true; spacing: 2
                LmButton {
                    objectName: "classicStylesParagraphFamily"
                    text: "¶"; checked: true
                    Accessible.name: qsTr("Paragraph Styles")
                    ToolTip.visible: hovered; ToolTip.text: Accessible.name
                }
                Repeater {
                    model: [qsTr("Character Styles"), qsTr("Frame Styles"), qsTr("Page Styles"), qsTr("List Styles"), qsTr("Table Styles")]
                    delegate: LmButton {
                        required property string modelData
                        text: "·"; enabled: false
                        Accessible.name: qsTr("%1 — not implemented").arg(modelData)
                        ToolTip.visible: hovered; ToolTip.text: Accessible.name
                    }
                }
                Item { Layout.fillWidth: true }
                LmButton {
                    objectName: "classicStylesActions"
                    text: "+"; enabled: commandRegistry.get("writer.createParagraphStyle").enabled
                    Accessible.name: qsTr("New Style from Selection")
                    ToolTip.visible: hovered; ToolTip.text: Accessible.name
                    onClicked: root.paragraphStyleCreationRequested()
                }
            }
            Text {
                Layout.fillWidth: true
                text: qsTr("Paragraph Styles · All Styles")
                color: LmTheme.text; font.pixelSize: LmTheme.smallSize
            }
            Text {
                objectName: "classicStylesError"
                Layout.fillWidth: true
                visible: documentSession.styleCatalogueError !== "" ||
                         documentSession.paragraphStyleDeletionError !== ""
                text: documentSession.paragraphStyleDeletionError ||
                      documentSession.styleCatalogueError
                color: LmTheme.error; font.pixelSize: LmTheme.smallSize
                wrapMode: Text.WordWrap
            }
            ListView {
                id: paragraphStyleList
                objectName: "classicParagraphStyleList"
                Layout.fillWidth: true; Layout.fillHeight: true
                clip: true; reuseItems: true
                model: documentSession.paragraphStyles
                Accessible.name: qsTr("Style List")
                delegate: ItemDelegate {
                    id: styleRow
                    required property string modelData
                    required property int index
                    width: ListView.view.width
                    objectName: "classicParagraphStyle-" + index
                    text: modelData
                    enabled: documentSession.ready
                    focusPolicy: Qt.StrongFocus
                    highlighted: commandRegistry.get("writer.paragraphStyle").stateObserved &&
                                 !commandRegistry.get("writer.paragraphStyle").indeterminate &&
                                 commandRegistry.get("writer.paragraphStyle").value === modelData
                    Accessible.name: modelData
                    Accessible.description: highlighted
                        ? qsTr("Current paragraph style; double-click to apply")
                        : qsTr("Double-click to apply paragraph style")
                    onClicked: paragraphStyleList.currentIndex = index
                    Keys.onReturnPressed: event => {
                        if (!event.isAutoRepeat &&
                                commandRegistry.get("writer.paragraphStyle").enabled)
                            root.paragraphStyleApplicationRequested(modelData)
                        event.accepted = true
                    }
                    Keys.onEnterPressed: event => {
                        if (!event.isAutoRepeat &&
                                commandRegistry.get("writer.paragraphStyle").enabled)
                            root.paragraphStyleApplicationRequested(modelData)
                        event.accepted = true
                    }
                    Keys.onPressed: event => {
                        if (event.key === Qt.Key_Menu ||
                                (event.key === Qt.Key_F10 &&
                                 (event.modifiers & Qt.ShiftModifier))) {
                            paragraphStyleList.currentIndex = index
                            styleMenu.popup()
                            event.accepted = true
                        }
                    }
                    TapHandler {
                        acceptedButtons: Qt.LeftButton
                        onDoubleTapped: {
                            paragraphStyleList.currentIndex = styleRow.index
                            if (commandRegistry.get("writer.paragraphStyle").enabled)
                                root.paragraphStyleApplicationRequested(styleRow.modelData)
                        }
                    }
                    TapHandler {
                        acceptedButtons: Qt.RightButton
                        onTapped: {
                            paragraphStyleList.currentIndex = styleRow.index
                            styleRow.forceActiveFocus()
                            styleMenu.popup()
                        }
                    }
                    Menu {
                        id: styleMenu
                        objectName: "classicParagraphStyleMenu-" + styleRow.index
                        MenuItem {
                            objectName: "classicParagraphStyleNew-" + styleRow.index
                            text: qsTr("New…")
                            Accessible.name: text
                            enabled: commandRegistry.get("writer.createParagraphStyle").enabled
                            onTriggered: root.paragraphStyleCreationRequested()
                        }
                        MenuItem {
                            objectName: "classicParagraphStyleEdit-" + styleRow.index
                            text: qsTr("Edit Style… — not implemented")
                            Accessible.name: text
                            enabled: false
                        }
                        MenuItem {
                            objectName: "classicParagraphStyleDelete-" + styleRow.index
                            text: qsTr("Delete…")
                            Accessible.name: text
                            enabled: documentSession.paragraphStyleDeletionAvailable
                            onTriggered: root.paragraphStyleDeletionRequested(styleRow.modelData)
                        }
                    }
                }
                ScrollBar.vertical: ScrollBar {}
            }
        }
        LmNavigator {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.deck === 3
            session: documentSession
        }
        ColumnLayout {
            visible: root.deck === 4; Layout.fillWidth: true; Layout.fillHeight: true; spacing: LmTheme.spacing
            Text {
                objectName: "classicCommentsError"; Layout.fillWidth: true
                visible: documentSession.commentCatalogueError !== "" || documentSession.commentNavigationError !== "" || documentSession.commentDeletionError !== ""
                text: documentSession.commentDeletionError || documentSession.commentNavigationError || documentSession.commentCatalogueError
                color: LmTheme.error; font.pixelSize: LmTheme.smallSize; wrapMode: Text.WordWrap
            }
            Text {
                objectName: "classicCommentsEmpty"; Layout.fillWidth: true
                visible: documentSession.ready && documentSession.commentCatalogueError === "" && documentSession.comments.length === 0
                text: qsTr("No comments in this document.")
                color: LmTheme.muted; font.pixelSize: LmTheme.smallSize; wrapMode: Text.WordWrap
            }
            ListView {
                id: commentList; objectName: "classicCommentsList"
                Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                model: documentSession.comments; reuseItems: true
                delegate: RowLayout {
                    id: commentRow
                    required property var modelData; required property int index
                    width: ListView.view.width
                    spacing: 4
                    LmButton {
                        id: commentButton
                        objectName: "classicComment-" + commentRow.modelData.id
                        Layout.fillWidth: true
                        text: qsTr("%1%2: %3").arg(commentRow.modelData.resolved ? "✓ " : "").arg(commentRow.modelData.author || qsTr("Unknown author")).arg(commentRow.modelData.text)
                        checked: documentSession.selectedCommentId === commentRow.modelData.id
                        enabled: documentSession.ready && !documentSession.commentNavigationPending && !documentSession.commentDeletionPending
                        Accessible.name: qsTr("Go to comment by %1: %2").arg(commentRow.modelData.author || qsTr("Unknown author")).arg(commentRow.modelData.text)
                        ToolTip.visible: hovered; ToolTip.text: text
                        onClicked: root.commentNavigationRequested(commentRow.modelData.id)
                    }
                    LmButton {
                        objectName: "classicCommentDelete-" + commentRow.modelData.id
                        text: "×"
                        enabled: documentSession.commentDeletionContextAvailable
                        Accessible.name: qsTr("Delete comment by %1: %2").arg(commentRow.modelData.author || qsTr("Unknown author")).arg(commentRow.modelData.text)
                        ToolTip.visible: hovered; ToolTip.text: qsTr("Delete comment")
                        onClicked: root.commentDeletionRequested(commentRow.modelData.id)
                    }
                }
                ScrollBar.vertical: ScrollBar {}
            }
        }
        ColumnLayout {
            visible: root.deck === 5; Layout.fillWidth: true; Layout.fillHeight: true; spacing: LmTheme.spacing
            Text {
                objectName: "classicRedlinesError"; Layout.fillWidth: true
                visible: documentSession.redlineCatalogueError !== "" || documentSession.redlineNavigationError !== "" || documentSession.redlineDecisionError !== ""
                text: documentSession.redlineDecisionError || documentSession.redlineNavigationError || documentSession.redlineCatalogueError
                color: LmTheme.error; font.pixelSize: LmTheme.smallSize; wrapMode: Text.WordWrap
            }
            Text {
                objectName: "classicRedlinesEmpty"; Layout.fillWidth: true
                visible: documentSession.ready && documentSession.redlineCatalogueError === "" && documentSession.redlines.length === 0
                text: qsTr("No tracked changes in this document.")
                color: LmTheme.muted; font.pixelSize: LmTheme.smallSize; wrapMode: Text.WordWrap
            }
            ListView {
                id: redlineList; objectName: "classicRedlinesList"
                Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                model: documentSession.redlines; reuseItems: true
                delegate: ColumnLayout {
                    id: redlineRow
                    required property var modelData; required property int index
                    width: ListView.view.width; spacing: 3
                    LmButton {
                        objectName: "classicRedline-" + redlineRow.modelData.id
                        Layout.fillWidth: true
                        text: qsTr("%1 · %2").arg(redlineRow.modelData.author || qsTr("Unknown author")).arg(redlineRow.modelData.description)
                        checked: documentSession.selectedRedlineId === redlineRow.modelData.id
                        enabled: documentSession.redlineNavigationAvailable
                        Accessible.name: qsTr("Go to tracked change by %1: %2").arg(redlineRow.modelData.author || qsTr("Unknown author")).arg(redlineRow.modelData.description)
                        ToolTip.visible: hovered; ToolTip.text: text
                        onClicked: root.redlineNavigationRequested(redlineRow.modelData.id)
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        LmButton {
                            objectName: "classicRedlineAccept-" + redlineRow.modelData.id
                            Layout.fillWidth: true; text: qsTr("Accept")
                            enabled: documentSession.redlineDecisionAvailable && documentSession.selectedRedlineId === redlineRow.modelData.id
                            Accessible.name: qsTr("Accept tracked change: %1").arg(redlineRow.modelData.description)
                            onClicked: root.redlineDecisionRequested(redlineRow.modelData.id, true)
                        }
                        LmButton {
                            objectName: "classicRedlineReject-" + redlineRow.modelData.id
                            Layout.fillWidth: true; text: qsTr("Reject")
                            enabled: documentSession.redlineDecisionAvailable && documentSession.selectedRedlineId === redlineRow.modelData.id
                            Accessible.name: qsTr("Reject tracked change: %1").arg(redlineRow.modelData.description)
                            onClicked: root.redlineDecisionRequested(redlineRow.modelData.id, false)
                        }
                    }
                }
                ScrollBar.vertical: ScrollBar {}
            }
            RowLayout {
                Layout.fillWidth: true
                LmButton {
                    objectName: "classicRedlineAcceptAll"
                    Layout.fillWidth: true
                    text: qsTr("Accept All")
                    enabled: documentSession.redlineBulkDecisionAvailable
                    Accessible.name: qsTr("Accept all tracked changes")
                    ToolTip.visible: hovered; ToolTip.text: Accessible.name
                    onClicked: root.redlineBulkDecisionRequested(true)
                }
                LmButton {
                    objectName: "classicRedlineRejectAll"
                    Layout.fillWidth: true
                    text: qsTr("Reject All")
                    enabled: documentSession.redlineBulkDecisionAvailable
                    Accessible.name: qsTr("Reject all tracked changes")
                    ToolTip.visible: hovered; ToolTip.text: Accessible.name
                    onClicked: root.redlineBulkDecisionRequested(false)
                }
            }
        }
        }
    }
}
