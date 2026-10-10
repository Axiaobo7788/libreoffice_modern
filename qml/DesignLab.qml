import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "components"
Item {
    id: root
    property int scenario: 0
    property bool navigatorOpen: false
    property bool inspectorOpen: false
    property bool classicInspectorOpen: false
    property string fixtureFont: "Liberation Serif"
    property color fixtureColor: LmTheme.text
    property string fixtureMessage: ""
    readonly property var scenarios: [LmTheme.tr("Editing", "普通编辑"), LmTheme.tr("Selection", "文本选区"), LmTheme.tr("Image", "图片上下文"), LmTheme.tr("Table", "表格上下文"), LmTheme.tr("Panels", "导航与检查器"), LmTheme.tr("Palette", "命令搜索"), LmTheme.tr("Menus & dialogs", "菜单与对话框"), LmTheme.tr("Touch", "窄屏与触控"), "Classic Reference"]
    signal paletteRequested()
    signal menuRequested()
    signal dialogRequested()
    objectName: "designLab"
    ColumnLayout {
        anchors.fill: parent; anchors.margins: LmTheme.pageMargin; spacing: LmTheme.spacing
        LmNotification {
            Layout.fillWidth: true
            text: LmTheme.tr("UI DESIGN FIXTURES · This sample is separate from the live Writer document. Font/color, image/table and navigator interactions below change fixtures only.", "UI 设计样例 · 下方内容与真实 Writer 文档分离。字体、颜色、图片、表格和导航交互只改变设计样例。")
        }
        Flow {
            visible: root.scenario !== 8
            Layout.fillWidth: true; spacing: LmTheme.spacing
            Repeater {
                model: root.scenarios.slice(0,8)
                delegate: LmButton { required property string modelData; required property int index; objectName: "scenario-" + index; text: modelData; checked: root.scenario === index; onClicked: root.scenario = index }
            }
        }
        Flow {
            visible: root.scenario !== 8
            Layout.fillWidth: true; spacing: LmTheme.spacing
            LmFontPicker { id: fixtureFontPicker; objectName: "fixtureFontPicker"; visible: root.scenario < 2; model: ["Liberation Serif", "Liberation Sans", "DejaVu Sans"]; currentIndex: model.indexOf(root.fixtureFont); onActivated: root.fixtureFont = currentText }
            LmColorPicker { objectName: "fixtureColorPicker"; visible: root.scenario < 2; selectedColor: root.fixtureColor; onColorSelected: function(value) { root.fixtureColor = value } }
            LmButton { objectName: "fixtureSelectionButton"; visible: root.scenario === 1; text: LmTheme.tr("Select fixture text", "选择样例文本"); onClicked: { sample.forceActiveFocus(); sample.select(0, Math.min(40, sample.length)) } }
            LmButton { visible: root.scenario === 2; text: LmTheme.tr("Crop · NOT IMPLEMENTED", "裁剪 · 尚未实现"); enabled: false }
            LmButton { visible: root.scenario === 2; text: LmTheme.tr("Wrap · NOT IMPLEMENTED", "环绕 · 尚未实现"); enabled: false }
            LmButton { visible: root.scenario === 3; text: LmTheme.tr("Insert row · NOT IMPLEMENTED", "插入行 · 尚未实现"); enabled: false }
            LmButton { visible: root.scenario === 3; text: LmTheme.tr("Borders · NOT IMPLEMENTED", "边框 · 尚未实现"); enabled: false }
            LmButton { visible: root.scenario === 4; objectName: "fixtureNavigatorToggle"; text: LmTheme.tr("Navigator", "导航器"); checked: root.navigatorOpen; onClicked: root.navigatorOpen = !root.navigatorOpen }
            LmButton { visible: root.scenario === 4; objectName: "fixtureInspectorToggle"; text: LmTheme.tr("Inspector", "检查器"); checked: root.inspectorOpen; onClicked: root.inspectorOpen = !root.inspectorOpen }
            LmButton { visible: root.scenario === 5; text: LmTheme.tr("Open real command palette", "打开真实命令搜索"); onClicked: root.paletteRequested() }
            LmButton { visible: root.scenario === 6; text: LmTheme.tr("Open real command menu", "打开真实命令菜单"); onClicked: root.menuRequested() }
            LmButton { visible: root.scenario === 6; text: LmTheme.tr("Dialog specimen", "对话框样例"); onClicked: root.dialogRequested() }
            LmSplitButton { visible: root.scenario === 7; text: LmTheme.tr("Fixture action", "样例操作"); onTriggered: root.fixtureMessage = LmTheme.tr("Primary fixture action activated", "已执行样例主操作"); onMenuRequested: specimenPopover.open() }
            LmButton { visible: root.scenario === 7; text: LmTheme.tr("Disabled", "不可用"); enabled: false }
            LmButton { visible: root.scenario === 7; text: LmTheme.tr("Checked", "已选中"); checked: true }
        }
        RowLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; spacing: LmTheme.spacing
            LmClassicSidebar { Layout.preferredWidth: LmTheme.panelWidth; Layout.fillHeight: true; visible: root.scenario === 8 && root.classicInspectorOpen }
            LmNavigator {
                objectName: "fixtureNavigator"; Layout.preferredWidth: Math.min(220, root.width * 0.3); Layout.fillHeight: true
                visible: root.scenario === 4 && root.navigatorOpen && root.width >= 600
                entries: [LmTheme.tr("1 Overview", "1 概述"), LmTheme.tr("2 Working together", "2 协作"), LmTheme.tr("3 Next steps", "3 下一步")]
                onEntryActivated: function(index) { root.fixtureMessage = LmTheme.tr("Fixture heading ", "样例标题 ") + (index + 1) }
            }
            Rectangle {
                objectName: "fixtureCanvas"; Layout.fillWidth: true; Layout.fillHeight: true
                color: LmTheme.surface; border.color: LmTheme.border; clip: true
                ScrollView {
                    anchors.fill: parent; anchors.margins: LmTheme.pageMargin
                    contentWidth: availableWidth
                    ColumnLayout {
                        width: parent.width; spacing: LmTheme.pageMargin
                        Text { text: LmTheme.tr("A clear space for ideas", "让想法清晰呈现"); color: LmTheme.text; font.pixelSize: LmTheme.headingSize; font.bold: true; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                        Text { text: LmTheme.tr("Design scenario: ", "设计场景：") + root.scenarios[root.scenario]; color: LmTheme.muted; font.pixelSize: LmTheme.smallSize; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                        TextArea {
                            id: sample; objectName: "fixtureText";
                            KeyNavigation.priority: KeyNavigation.BeforeItem
                            KeyNavigation.tab: fixtureFontPicker
                            KeyNavigation.backtab: fixtureFontPicker
                            Layout.fillWidth: true; Layout.preferredHeight: 180
                            text: LmTheme.tr("This editable text is a UI fixture. It is not stored in LibreOffice. The document remains the focus; tools appear when needed and side panels stay under your control.\n\nKeep commands discoverable through menus, search and keyboard shortcuts.", "这段可编辑文本是 UI 设计样例，不会写入 LibreOffice 文档。文档内容始终是焦点，工具按上下文出现，侧面板由用户主动控制。\n\n菜单、搜索和键盘快捷键共同提供命令入口。")
                            color: root.fixtureColor; selectionColor: LmTheme.selected; selectedTextColor: LmTheme.text
                            font.family: root.fixtureFont; font.pixelSize: LmTheme.bodySize; wrapMode: TextEdit.WordWrap
                            Accessible.name: LmTheme.tr("Editable design fixture, not a Writer document", "可编辑设计样例，非 Writer 文档")
                            background: Rectangle { color: LmTheme.surface; border.color: sample.activeFocus ? LmTheme.accent : "transparent"; border.width: LmTheme.focusWidth }
                        }
                        Rectangle {
                            visible: root.scenario === 2; Layout.fillWidth: true; Layout.preferredHeight: 140
                            color: LmTheme.elevated; border.color: LmTheme.accent; border.width: LmTheme.focusWidth; radius: LmTheme.radius
                            Text { anchors.centerIn: parent; width: parent.width - 24; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap; text: LmTheme.tr("Selected image fixture\nContext commands change; the Inspector stays collapsed.", "已选中的图片样例\n上下文命令变化，检查器保持收起。"); color: LmTheme.text }
                        }
                        GridLayout {
                            visible: root.scenario === 3; Layout.fillWidth: true; columns: 3; columnSpacing: 0; rowSpacing: 0
                            Repeater { model: 9; delegate: Rectangle { required property int index; Layout.fillWidth: true; Layout.preferredHeight: LmTheme.rowHeight; color: index < 3 ? LmTheme.selected : LmTheme.surface; border.color: LmTheme.border; Text { anchors.centerIn: parent; text: LmTheme.tr("Cell ", "单元格 ") + (parent.index + 1); color: LmTheme.text; font.pixelSize: LmTheme.smallSize } } }
                        }
                        LmNotification { Layout.fillWidth: true; visible: root.fixtureMessage !== ""; text: root.fixtureMessage; severity: "success" }
                        Text { visible: root.scenario === 4 && root.width < 600; Layout.fillWidth: true; wrapMode: Text.WordWrap; color: LmTheme.muted; text: LmTheme.tr("On narrow screens, optional panels use the application drawer. Tap Inspector in the shell to inspect this presentation.", "窄屏的可选面板采用应用抽屉。点击顶部检查器查看此布局。") }
                        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: LmTheme.muted; font.pixelSize: LmTheme.smallSize; text: LmTheme.tr("LIVE COMMANDS: use Document mode for actual LibreOffice input and formatting. The shell menu/palette operate on that live document, not this fixture.", "真实命令：在文档模式中验证 LibreOffice 输入与格式。应用菜单与命令搜索作用于真实文档，不作用于此样例。") }
                    }
                }
            }
            Rectangle {
                Layout.preferredWidth: Math.min(220, root.width * 0.3); Layout.fillHeight: true; visible: root.scenario === 4 && root.inspectorOpen && root.width >= 600; color: LmTheme.surface; border.color: LmTheme.border
                ColumnLayout { anchors.fill: parent; anchors.margins: LmTheme.pageMargin; Text { Layout.fillWidth: true; text: LmTheme.tr("Inspector · fixture", "检查器 · 样例"); color: LmTheme.text; wrapMode: Text.WordWrap } LmFontPicker { objectName: "fixtureInspectorFontPicker"; Layout.fillWidth: true; model: ["Liberation Serif", "Liberation Sans", "DejaVu Sans"]; currentIndex: model.indexOf(root.fixtureFont); onActivated: root.fixtureFont = currentText } LmColorPicker { selectedColor: root.fixtureColor; onColorSelected: function(value) { root.fixtureColor = value } } Item { Layout.fillHeight: true } }
            }
        }
    }
    LmPopover { id: specimenPopover; anchors.centerIn: parent; width: Math.min(300, root.width - 32); contentItem: Text { text: LmTheme.tr("Popover fixture: Escape and outside click dismiss. No Writer command is executed.", "弹出层样例：按 Escape 或点击外部关闭。不执行 Writer 命令。"); color: LmTheme.text; wrapMode: Text.WordWrap } }
}
