import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
Rectangle {
    id: root
    objectName: "classicSidebar"
    property int deck: 0
    signal commentNavigationRequested(string commentId)
    signal commentDeletionRequested(string commentId)
    signal redlineNavigationRequested(string redlineId)
    signal redlineDecisionRequested(string redlineId, bool accept)
    signal redlineBulkDecisionRequested(bool accept)
    color: LmTheme.surface; border.color: LmTheme.border
    ColumnLayout {
        anchors.fill: parent; anchors.margins: 12; spacing: LmTheme.spacing
        Text { Layout.fillWidth: true; text: LmTheme.tr("SIDEBAR · REFERENCE", "侧边栏 · 参考布局"); color: LmTheme.muted; font.pixelSize: LmTheme.smallSize; wrapMode: Text.WordWrap }
        Flow {
            Layout.fillWidth: true; spacing: 4
            Repeater {
                model: [LmTheme.tr("Properties","属性"), LmTheme.tr("Styles","样式"), LmTheme.tr("Gallery","图库"), LmTheme.tr("Navigator","导航器"), LmTheme.tr("Comments","批注"), LmTheme.tr("Manage Changes","管理修订")]
                delegate: LmButton { required property int index; required property string modelData; objectName: "classicSidebarDeck-" + index; text: modelData; checked: root.deck === index; onClicked: root.deck = index }
            }
        }
        Text { Layout.fillWidth: true; text: LmTheme.tr("Reference decks. Only marked commands use the Writer session.", "参考面板，仅已标注命令连接 Writer 会话。"); color: LmTheme.muted; font.pixelSize: LmTheme.smallSize; wrapMode: Text.WordWrap }
        RowLayout {
            visible: root.deck === 0
            LmButton { text: "B"; enabled: commandRegistry.get("writer.bold").enabled; checked: commandRegistry.get("writer.bold").checked; onClicked: commandRegistry.trigger("writer.bold"); Accessible.name: LmTheme.tr("Bold · live", "加粗 · 真实命令") }
            LmButton { text: "I"; enabled: commandRegistry.get("writer.italic").enabled; checked: commandRegistry.get("writer.italic").checked; onClicked: commandRegistry.trigger("writer.italic"); Accessible.name: LmTheme.tr("Italic · live", "斜体 · 真实命令") }
        }
        LmButton { visible: root.deck === 1; Layout.fillWidth: true; text: LmTheme.tr("Heading 1 · live command", "标题 1 · 真实命令"); enabled: commandRegistry.get("writer.heading1").enabled; onClicked: commandRegistry.trigger("writer.heading1") }
        LmInspector { Layout.fillWidth: true; Layout.fillHeight: true; visible: root.deck === 1 }
        LmNavigator { objectName: "classicNavigator"; Layout.fillWidth: true; Layout.fillHeight: true; visible: root.deck === 3; entries: [LmTheme.tr("Fixture: Introduction","样例：简介"), LmTheme.tr("Fixture: Working notes","样例：工作笔记")]; onEntryActivated: function(index) { message.text = LmTheme.tr("Fixture heading ","样例标题 ") + (index+1) } }
        ColumnLayout {
            visible: root.deck === 4; Layout.fillWidth: true; Layout.fillHeight: true; spacing: LmTheme.spacing
            Text { Layout.fillWidth: true; text: LmTheme.tr("Comments", "批注"); color: LmTheme.text; font.pixelSize: LmTheme.bodySize; font.bold: true }
            Text {
                objectName: "classicCommentsError"; Layout.fillWidth: true
                visible: documentSession.commentCatalogueError !== "" || documentSession.commentNavigationError !== "" || documentSession.commentDeletionError !== ""
                text: documentSession.commentDeletionError || documentSession.commentNavigationError || documentSession.commentCatalogueError
                color: LmTheme.error; font.pixelSize: LmTheme.smallSize; wrapMode: Text.WordWrap
            }
            Text {
                objectName: "classicCommentsEmpty"; Layout.fillWidth: true
                visible: documentSession.ready && documentSession.commentCatalogueError === "" && documentSession.comments.length === 0
                text: LmTheme.tr("No comments in this document.", "此文档中没有批注。")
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
                        text: (commentRow.modelData.resolved ? "✓ " : "") + (commentRow.modelData.author || LmTheme.tr("Unknown author", "未知作者")) + ": " + commentRow.modelData.text
                        checked: documentSession.selectedCommentId === commentRow.modelData.id
                        enabled: documentSession.ready && !documentSession.commentNavigationPending && !documentSession.commentDeletionPending
                        Accessible.name: LmTheme.tr("Go to comment by ", "转到批注，作者：") + (commentRow.modelData.author || LmTheme.tr("Unknown author", "未知作者")) + ": " + commentRow.modelData.text
                        ToolTip.visible: hovered; ToolTip.text: text
                        onClicked: root.commentNavigationRequested(commentRow.modelData.id)
                    }
                    LmButton {
                        objectName: "classicCommentDelete-" + commentRow.modelData.id
                        text: "×"
                        enabled: documentSession.commentDeletionContextAvailable
                        Accessible.name: LmTheme.tr("Delete comment by ", "删除批注，作者：") + (commentRow.modelData.author || LmTheme.tr("Unknown author", "未知作者")) + ": " + commentRow.modelData.text
                        ToolTip.visible: hovered; ToolTip.text: LmTheme.tr("Delete comment", "删除批注")
                        onClicked: root.commentDeletionRequested(commentRow.modelData.id)
                    }
                }
                ScrollBar.vertical: ScrollBar {}
            }
        }
        ColumnLayout {
            visible: root.deck === 5; Layout.fillWidth: true; Layout.fillHeight: true; spacing: LmTheme.spacing
            Text { Layout.fillWidth: true; text: LmTheme.tr("Manage Changes", "管理修订"); color: LmTheme.text; font.pixelSize: LmTheme.bodySize; font.bold: true }
            Text {
                objectName: "classicRedlinesError"; Layout.fillWidth: true
                visible: documentSession.redlineCatalogueError !== "" || documentSession.redlineNavigationError !== "" || documentSession.redlineDecisionError !== ""
                text: documentSession.redlineDecisionError || documentSession.redlineNavigationError || documentSession.redlineCatalogueError
                color: LmTheme.error; font.pixelSize: LmTheme.smallSize; wrapMode: Text.WordWrap
            }
            Text {
                objectName: "classicRedlinesEmpty"; Layout.fillWidth: true
                visible: documentSession.ready && documentSession.redlineCatalogueError === "" && documentSession.redlines.length === 0
                text: LmTheme.tr("No tracked changes in this document.", "此文档中没有修订。")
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
                        text: (redlineRow.modelData.author || LmTheme.tr("Unknown author", "未知作者")) + " · " + redlineRow.modelData.description
                        checked: documentSession.selectedRedlineId === redlineRow.modelData.id
                        enabled: documentSession.redlineNavigationAvailable
                        Accessible.name: LmTheme.tr("Go to tracked change by ", "转到修订，作者：") + (redlineRow.modelData.author || LmTheme.tr("Unknown author", "未知作者")) + ": " + redlineRow.modelData.description
                        ToolTip.visible: hovered; ToolTip.text: text
                        onClicked: root.redlineNavigationRequested(redlineRow.modelData.id)
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        LmButton {
                            objectName: "classicRedlineAccept-" + redlineRow.modelData.id
                            Layout.fillWidth: true; text: LmTheme.tr("Accept", "接受")
                            enabled: documentSession.redlineDecisionAvailable && documentSession.selectedRedlineId === redlineRow.modelData.id
                            Accessible.name: LmTheme.tr("Accept tracked change", "接受修订") + ": " + redlineRow.modelData.description
                            onClicked: root.redlineDecisionRequested(redlineRow.modelData.id, true)
                        }
                        LmButton {
                            objectName: "classicRedlineReject-" + redlineRow.modelData.id
                            Layout.fillWidth: true; text: LmTheme.tr("Reject", "拒绝")
                            enabled: documentSession.redlineDecisionAvailable && documentSession.selectedRedlineId === redlineRow.modelData.id
                            Accessible.name: LmTheme.tr("Reject tracked change", "拒绝修订") + ": " + redlineRow.modelData.description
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
                    text: LmTheme.tr("Accept All", "全部接受")
                    enabled: documentSession.redlineBulkDecisionAvailable
                    Accessible.name: LmTheme.tr("Accept all tracked changes", "接受全部修订")
                    ToolTip.visible: hovered; ToolTip.text: Accessible.name
                    onClicked: root.redlineBulkDecisionRequested(true)
                }
                LmButton {
                    objectName: "classicRedlineRejectAll"
                    Layout.fillWidth: true
                    text: LmTheme.tr("Reject All", "全部拒绝")
                    enabled: documentSession.redlineBulkDecisionAvailable
                    Accessible.name: LmTheme.tr("Reject all tracked changes", "拒绝全部修订")
                    ToolTip.visible: hovered; ToolTip.text: Accessible.name
                    onClicked: root.redlineBulkDecisionRequested(false)
                }
            }
        }
        Text { id: message; Layout.fillWidth: true; Layout.fillHeight: true; visible: root.deck !== 3 && root.deck !== 1 && root.deck !== 4 && root.deck !== 5; wrapMode: Text.WordWrap; text: LmTheme.tr("Paragraph, style collection and gallery editing await verified command parameters. No unsupported UNO command is sent.", "段落、样式集合与图库编辑等待命令参数验证，尚未实现。"); color: LmTheme.muted; font.pixelSize: LmTheme.bodySize }
    }
}
