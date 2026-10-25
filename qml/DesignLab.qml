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
    readonly property var scenarios: [qsTr("Editing"), qsTr("Selection"), qsTr("Image"), qsTr("Table"), qsTr("Panels"), qsTr("Palette"), qsTr("Menus & dialogs"), qsTr("Touch"), "Classic Reference"]
    signal paletteRequested()
    signal menuRequested()
    signal dialogRequested()
    objectName: "designLab"
    ColumnLayout {
        anchors.fill: parent; anchors.margins: LmTheme.pageMargin; spacing: LmTheme.spacing
        LmNotification {
            Layout.fillWidth: true
            text: qsTr("UI DESIGN FIXTURES · This sample is separate from the live Writer document. Font/color, image/table and navigator interactions below change fixtures only.")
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
            LmButton { objectName: "fixtureSelectionButton"; visible: root.scenario === 1; text: qsTr("Select fixture text"); onClicked: { sample.forceActiveFocus(); sample.select(0, Math.min(40, sample.length)) } }
            LmButton { visible: root.scenario === 2; text: qsTr("Crop · NOT IMPLEMENTED"); enabled: false }
            LmButton { visible: root.scenario === 2; text: qsTr("Wrap · NOT IMPLEMENTED"); enabled: false }
            LmButton { visible: root.scenario === 3; text: qsTr("Insert row · NOT IMPLEMENTED"); enabled: false }
            LmButton { visible: root.scenario === 3; text: qsTr("Borders · NOT IMPLEMENTED"); enabled: false }
            LmButton { visible: root.scenario === 4; objectName: "fixtureNavigatorToggle"; text: qsTr("Navigator"); checked: root.navigatorOpen; onClicked: root.navigatorOpen = !root.navigatorOpen }
            LmButton { visible: root.scenario === 4; objectName: "fixtureInspectorToggle"; text: qsTr("Inspector"); checked: root.inspectorOpen; onClicked: root.inspectorOpen = !root.inspectorOpen }
            LmButton { visible: root.scenario === 5; text: qsTr("Open real command palette"); onClicked: root.paletteRequested() }
            LmButton { visible: root.scenario === 6; text: qsTr("Open real command menu"); onClicked: root.menuRequested() }
            LmButton { visible: root.scenario === 6; text: qsTr("Dialog specimen"); onClicked: root.dialogRequested() }
            LmSplitButton { visible: root.scenario === 7; text: qsTr("Fixture action"); onTriggered: root.fixtureMessage = qsTr("Primary fixture action activated"); onMenuRequested: specimenPopover.open() }
            LmButton { visible: root.scenario === 7; text: qsTr("Disabled"); enabled: false }
            LmButton { visible: root.scenario === 7; text: qsTr("Checked"); checked: true }
        }
        RowLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; spacing: LmTheme.spacing
            Rectangle {
                objectName: "fixtureNavigator"
                Layout.preferredWidth: Math.min(220, root.width * 0.3)
                Layout.fillHeight: true
                visible: root.scenario === 4 && root.navigatorOpen &&
                         root.width >= 600
                color: LmTheme.surface
                border.color: LmTheme.border
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: LmTheme.pageMargin
                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Navigator · fixture")
                        color: LmTheme.muted
                        font.pixelSize: LmTheme.smallSize
                    }
                    Repeater {
                        model: [qsTr("1 Overview"),
                                qsTr("2 Working together"),
                                qsTr("3 Next steps")]
                        delegate: LmButton {
                            required property string modelData
                            required property int index
                            Layout.fillWidth: true
                            text: modelData
                            onClicked: root.fixtureMessage =
                                qsTr("Fixture heading %1").arg(index + 1)
                        }
                    }
                    Item { Layout.fillHeight: true }
                }
            }
            Rectangle {
                objectName: "fixtureCanvas"; Layout.fillWidth: true; Layout.fillHeight: true
                color: LmTheme.surface; border.color: LmTheme.border; clip: true
                ScrollView {
                    anchors.fill: parent; anchors.margins: LmTheme.pageMargin
                    contentWidth: availableWidth
                    ColumnLayout {
                        width: parent.width; spacing: LmTheme.pageMargin
                        Text { text: qsTr("A clear space for ideas"); color: LmTheme.text; font.pixelSize: LmTheme.headingSize; font.bold: true; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                        Text { text: qsTr("Design scenario: %1").arg(root.scenarios[root.scenario]); color: LmTheme.muted; font.pixelSize: LmTheme.smallSize; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                        TextArea {
                            id: sample; objectName: "fixtureText";
                            KeyNavigation.priority: KeyNavigation.BeforeItem
                            KeyNavigation.tab: fixtureFontPicker
                            KeyNavigation.backtab: fixtureFontPicker
                            Layout.fillWidth: true; Layout.preferredHeight: 180
                            text: qsTr("This editable text is a UI fixture. It is not stored in LibreOffice. The document remains the focus; tools appear when needed and side panels stay under your control.\n\nKeep commands discoverable through menus, search and keyboard shortcuts.")
                            color: root.fixtureColor; selectionColor: LmTheme.selected; selectedTextColor: LmTheme.text
                            font.family: root.fixtureFont; font.pixelSize: LmTheme.bodySize; wrapMode: TextEdit.WordWrap
                            Accessible.name: qsTr("Editable design fixture, not a Writer document")
                            background: Rectangle { color: LmTheme.surface; border.color: sample.activeFocus ? LmTheme.accent : "transparent"; border.width: LmTheme.focusWidth }
                        }
                        Rectangle {
                            visible: root.scenario === 2; Layout.fillWidth: true; Layout.preferredHeight: 140
                            color: LmTheme.elevated; border.color: LmTheme.accent; border.width: LmTheme.focusWidth; radius: LmTheme.radius
                            Text { anchors.centerIn: parent; width: parent.width - 24; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap; text: qsTr("Selected image fixture\nContext commands change; the Inspector stays collapsed."); color: LmTheme.text }
                        }
                        GridLayout {
                            visible: root.scenario === 3; Layout.fillWidth: true; columns: 3; columnSpacing: 0; rowSpacing: 0
                            Repeater { model: 9; delegate: Rectangle { required property int index; Layout.fillWidth: true; Layout.preferredHeight: LmTheme.rowHeight; color: index < 3 ? LmTheme.selected : LmTheme.surface; border.color: LmTheme.border; Text { anchors.centerIn: parent; text: qsTr("Cell %1").arg(parent.index + 1); color: LmTheme.text; font.pixelSize: LmTheme.smallSize } } }
                        }
                        LmNotification { Layout.fillWidth: true; visible: root.fixtureMessage !== ""; text: root.fixtureMessage; severity: "success" }
                        Text { visible: root.scenario === 4 && root.width < 600; Layout.fillWidth: true; wrapMode: Text.WordWrap; color: LmTheme.muted; text: qsTr("On narrow screens, optional panels use the application drawer. Tap Inspector in the shell to inspect this presentation.") }
                        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: LmTheme.muted; font.pixelSize: LmTheme.smallSize; text: qsTr("LIVE COMMANDS: use Document mode for actual LibreOffice input and formatting. The shell menu/palette operate on that live document, not this fixture.") }
                    }
                }
            }
            LmClassicSidebar { Layout.preferredWidth: LmTheme.panelWidth; Layout.fillHeight: true; visible: root.scenario === 8 && root.classicInspectorOpen }
            Rectangle {
                Layout.preferredWidth: Math.min(220, root.width * 0.3); Layout.fillHeight: true; visible: root.scenario === 4 && root.inspectorOpen && root.width >= 600; color: LmTheme.surface; border.color: LmTheme.border
                ColumnLayout { anchors.fill: parent; anchors.margins: LmTheme.pageMargin; Text { Layout.fillWidth: true; text: qsTr("Inspector · fixture"); color: LmTheme.text; wrapMode: Text.WordWrap } LmFontPicker { objectName: "fixtureInspectorFontPicker"; Layout.fillWidth: true; model: ["Liberation Serif", "Liberation Sans", "DejaVu Sans"]; currentIndex: model.indexOf(root.fixtureFont); onActivated: root.fixtureFont = currentText } LmColorPicker { selectedColor: root.fixtureColor; onColorSelected: function(value) { root.fixtureColor = value } } Item { Layout.fillHeight: true } }
            }
        }
    }
    LmPopover { id: specimenPopover; anchors.centerIn: parent; width: Math.min(300, root.width - 32); contentItem: Text { text: qsTr("Popover fixture: Escape and outside click dismiss. No Writer command is executed."); color: LmTheme.text; wrapMode: Text.WordWrap } }
}
