import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
Rectangle {
    id: root
    objectName: "classicSidebar"
    property int deck: 0
    signal commentNavigationRequested(string commentId)
    color: LmTheme.surface; border.color: LmTheme.border
    ColumnLayout {
        anchors.fill: parent; anchors.margins: 12; spacing: LmTheme.spacing
        Text { Layout.fillWidth: true; text: LmTheme.tr("SIDEBAR · REFERENCE", "侧边栏 · 参考布局"); color: LmTheme.muted; font.pixelSize: LmTheme.smallSize; wrapMode: Text.WordWrap }
        Flow {
            Layout.fillWidth: true; spacing: 4
            Repeater {
                model: [LmTheme.tr("Properties","属性"), LmTheme.tr("Styles","样式"), LmTheme.tr("Gallery","图库"), LmTheme.tr("Navigator","导航器"), LmTheme.tr("Comments","批注")]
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
                visible: documentSession.commentCatalogueError !== "" || documentSession.commentNavigationError !== ""
                text: documentSession.commentNavigationError || documentSession.commentCatalogueError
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
                delegate: LmButton {
                    required property var modelData; required property int index
                    objectName: "classicComment-" + modelData.id
                    width: ListView.view.width
                    text: (modelData.resolved ? "✓ " : "") + (modelData.author || LmTheme.tr("Unknown author", "未知作者")) + ": " + modelData.text
                    enabled: documentSession.ready && !documentSession.commentNavigationPending
                    Accessible.name: LmTheme.tr("Go to comment by ", "转到批注，作者：") + (modelData.author || LmTheme.tr("Unknown author", "未知作者")) + ": " + modelData.text
                    ToolTip.visible: hovered; ToolTip.text: text
                    onClicked: root.commentNavigationRequested(modelData.id)
                }
                ScrollBar.vertical: ScrollBar {}
            }
        }
        Text { id: message; Layout.fillWidth: true; Layout.fillHeight: true; visible: root.deck !== 3 && root.deck !== 1 && root.deck !== 4; wrapMode: Text.WordWrap; text: LmTheme.tr("Paragraph, style collection and gallery editing await verified command parameters. No unsupported UNO command is sent.", "段落、样式集合与图库编辑等待命令参数验证，尚未实现。"); color: LmTheme.muted; font.pixelSize: LmTheme.bodySize }
    }
}
