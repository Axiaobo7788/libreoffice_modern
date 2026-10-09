import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import Lm.Native
import "components"
ApplicationWindow {
    id: root
    objectName: "validationShell"
    width: 1280; height: 820; minimumWidth: 360; minimumHeight: 500
    visible: true
    title: "LibreOffice Modern · Architecture Lab"
    color: LmTheme.background
    property bool scaleMode: false
    property bool inspectorOpen: true
    readonly property bool phone: width < 600
    readonly property bool tablet: width >= 600 && width < 1050
    property alias documentView: document
    property alias scaleLab: scale
    Shortcut { sequence: "Ctrl+Shift+P"; context: Qt.ApplicationShortcut; onActivated: palette.open() }
    Shortcut { sequence: "Ctrl+O"; context: Qt.ApplicationShortcut; onActivated: openDialog.open() }
    ColumnLayout {
        anchors.fill: parent; spacing: 0
        Rectangle {
            Layout.fillWidth: true; implicitHeight: LmTheme.controlHeight + 20; color: LmTheme.surface
            RowLayout {
                anchors.fill: parent; anchors.margins: 10; spacing: LmTheme.spacing
                Rectangle { width: 26; height: 26; radius: 6; color: LmTheme.accent; Text { anchors.centerIn: parent; text: "L"; color: LmTheme.surface; font.bold: true } }
                Text { text: root.phone ? "Modern" : "LibreOffice Modern"; color: LmTheme.text; font.bold: true; font.pixelSize: 15; visible: !root.phone }
                LmButton { text: root.phone ? "↑" : "Open"; Accessible.name: "Open document"; onClicked: openDialog.open() }
                LmButton { objectName: "commandMenuButton"; text: "≡"; Accessible.name: "Command menu"; onClicked: commandMenu.popup() }
                Item { Layout.fillWidth: true }
                LmButton { text: "⌕"; Accessible.name: "Command palette"; onClicked: palette.open() }
                LmButton { visible: !root.phone; text: "◐"; Accessible.name: "Toggle dark mode"; onClicked: LmTheme.dark = !LmTheme.dark }
                LmButton { text: "⚙"; Accessible.name: "Appearance"; onClicked: appearance.open() }
            }
        }
        LmTabStrip { Layout.fillWidth: true; title: documentSession.title || "Open an ODT or DOCX"; onCloseRequested: documentSession.close() }
        RowLayout {
            Layout.fillWidth: true; Layout.leftMargin: 12; Layout.rightMargin: 12; spacing: 6
            LmButton { text: "Document"; checked: !root.scaleMode; onClicked: root.scaleMode = false }
            LmButton { text: root.phone ? "Scale" : "Models & scale"; checked: root.scaleMode; onClicked: root.scaleMode = true }
            Item { Layout.fillWidth: true }
            LmButton { text: "Inspector"; onClicked: { if (root.phone || root.tablet) inspectorDrawer.open(); else root.inspectorOpen = !root.inspectorOpen } }
            LmButton { text: "About"; visible: !root.phone; onClicked: about.open() }
        }
        LmCommandBar { Layout.fillWidth: true; Layout.margins: 10; narrow: root.phone; tablet: root.tablet; onMoreRequested: commandMenu.popup() }
        RowLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 0; visible: !root.scaleMode
            Rectangle {
                Layout.fillWidth: true; Layout.fillHeight: true; color: LmTheme.background
                ModernDocumentView {
                    id: document; objectName: "documentView"; anchors.fill: parent
                    session: documentSession; commands: commandRegistry
                    Accessible.role: Accessible.EditableText; Accessible.name: "Writer document"
                    Accessible.description: "LibreOffice document canvas"
                    onContextMenuRequested: function(position) { contextMenu.popup(position.x, position.y) }
                    ScrollBar {
                        anchors.right: parent.right; height: parent.height; orientation: Qt.Vertical
                        size: Math.min(1, document.height / Math.max(1, document.contentHeight))
                        position: document.scrollY / Math.max(1, document.contentHeight)
                        onPositionChanged: if (pressed) document.scrollY = position * document.contentHeight
                    }
                    LmMenu { id: contextMenu; objectName: "documentContextMenu"; onClosed: document.forceActiveFocus() }
                }
                Text {
                    anchors.centerIn: parent; width: parent.width - 40; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
                    text: documentSession.error || (documentSession.title ? "Opening document…" : "Open or drop an ODT / DOCX to validate real LibreOffice rendering.")
                    color: documentSession.error ? "#b64444" : LmTheme.muted; visible: !documentSession.ready
                }
            }
            LmInspector { Layout.preferredWidth: 260; Layout.fillHeight: true; visible: root.inspectorOpen && !root.phone && !root.tablet }
        }
        ScaleLab { id: scale; objectName: "scaleLab"; Layout.fillWidth: true; Layout.fillHeight: true; visible: root.scaleMode }
        Rectangle {
            Layout.fillWidth: true; implicitHeight: LmTheme.rowHeight; color: LmTheme.surface
            RowLayout {
                anchors.fill: parent; anchors.leftMargin: 12; anchors.rightMargin: 12
                Text { text: root.phone ? (root.scaleMode ? "Models" : "Writer") : root.scaleMode ? "100,000 × 100 lazy cells" : documentSession.ready ? "Writer · live LOK" : "Architecture validation"; color: LmTheme.muted; font.pixelSize: 11 }
                Item { Layout.fillWidth: true }
                Text { text: documentSession.cacheKiB + " KiB"; color: LmTheme.muted; font.pixelSize: 11; visible: !root.phone }
                LmButton { text: "Fit"; visible: root.phone; implicitHeight: LmTheme.rowHeight - 2; onClicked: document.zoomToFit() }
                LmButton { text: "−"; implicitHeight: LmTheme.rowHeight - 2; onClicked: document.zoom -= 0.1 }
                Text { text: Math.round(document.zoom * 100) + "%"; color: LmTheme.text; font.pixelSize: 11 }
                LmButton { text: "+"; implicitHeight: LmTheme.rowHeight - 2; onClicked: document.zoom += 0.1 }
            }
        }
    }
    LmDrawer { id: inspectorDrawer; objectName: "inspectorDrawer"; width: Math.min(300, root.width - 40); height: root.height; edge: Qt.RightEdge; LmInspector { anchors.fill: parent } }
    FileDialog { id: openDialog; title: "Open validation document"; nameFilters: ["Writer documents (*.odt *.docx)"]; onAccepted: documentSession.open(selectedFile) }
    LmMenu { id: commandMenu; objectName: "applicationCommandMenu" }
    LmCommandPalette { id: palette; objectName: "commandPalette"; anchors.centerIn: parent; onClosed: document.forceActiveFocus() }
    LmDialog {
        id: appearance; objectName: "appearanceDialog"; anchors.centerIn: parent; title: "Appearance"; width: Math.min(420, root.width - 32)
        ColumnLayout {
            LmButton { text: "Skin: " + (LmTheme.skin === 0 ? "LO Modern" : "Material 3"); onClicked: LmTheme.skin = 1 - LmTheme.skin }
            LmButton { text: "Density: " + ["Compact", "Standard", "Touch"][LmTheme.density]; onClicked: LmTheme.density = (LmTheme.density + 1) % 3 }
            LmButton { text: LmTheme.dark ? "Dark" : "Light"; onClicked: LmTheme.dark = !LmTheme.dark }
        }
    }
    LmDialog {
        id: about; anchors.centerIn: parent; title: "Architecture validation"; width: Math.min(460, root.width - 32)
        Text { width: parent.width; wrapMode: Text.WordWrap; color: LmTheme.text; text: "Qt Quick presentation · C++ sessions, commands and models · LibreOfficeKit tiles and input. This lab validates the foundation before the Writer rewrite." }
    }
}
