import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
Rectangle {
    id: root
    property string status: ""
    property string pageDetail: ""
    property string detail: ""
    property string languageStatus: ""
    property bool languageEnabled: false
    property bool languagePending: false
    property bool narrow: false
    property real zoom: 1
    signal zoomRequested(real value)
    signal fitRequested()
    signal languageRequested(string scope, string language)
    function languageLabel(value) {
        if (value === "*") return LmTheme.tr("Multiple Languages", "多种语言")
        const split = value.lastIndexOf(";")
        return split > 0 ? value.slice(0, split) : value
    }
    implicitHeight: LmTheme.controlHeight + 2 * LmTheme.spacing
    color: LmTheme.surface
    Accessible.name: LmTheme.tr("Document status", "文档状态")
    RowLayout {
        anchors.fill: parent; anchors.leftMargin: LmTheme.pageMargin; anchors.rightMargin: LmTheme.pageMargin; spacing: LmTheme.spacing
        Text { objectName: "statusBarState"; text: root.status; color: LmTheme.muted; font.pixelSize: LmTheme.smallSize; elide: Text.ElideRight; Layout.fillWidth: true }
        Text { objectName: "statusBarPageDetail"; text: root.pageDetail; color: LmTheme.muted; font.pixelSize: LmTheme.smallSize; visible: !root.narrow && text.length > 0; Accessible.name: text }
        Text { objectName: "statusBarDetail"; text: root.detail; color: LmTheme.muted; font.pixelSize: LmTheme.smallSize; visible: !root.narrow; Accessible.name: text }
        LmButton {
            objectName: "statusBarLanguage"
            visible: !root.narrow && root.languageStatus.length > 0
            enabled: root.languageEnabled && !root.languagePending
            text: root.languagePending ? LmTheme.tr("Language…", "语言…") : root.languageLabel(root.languageStatus)
            Accessible.name: LmTheme.tr("Language: ", "语言：") + root.languageLabel(root.languageStatus)
            Accessible.description: LmTheme.tr("Set the language for the current selection", "设置当前选区的语言")
            onClicked: languagePopup.open()
        }
        LmButton { text: LmTheme.tr("Fit", "适合"); visible: root.narrow; onClicked: root.fitRequested() }
        LmButton { text: "−"; Accessible.name: LmTheme.tr("Zoom out", "缩小"); onClicked: root.zoomRequested(root.zoom - 0.1) }
        Text { text: Math.round(root.zoom * 100) + "%"; color: LmTheme.text; font.pixelSize: LmTheme.smallSize }
        LmButton { text: "+"; Accessible.name: LmTheme.tr("Zoom in", "放大"); onClicked: root.zoomRequested(root.zoom + 0.1) }
    }
    Popup {
        id: languagePopup
        objectName: "statusLanguagePopup"
        parent: Overlay.overlay
        width: 240; padding: 8
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        background: Rectangle { color: LmTheme.surface; radius: LmTheme.radius; border.color: LmTheme.border }
        onOpened: english.forceActiveFocus()
        contentItem: Column {
            spacing: 2
            Text { text: LmTheme.tr("For Selection", "用于选区"); color: LmTheme.text; font.bold: true; padding: 6 }
            LmButton { id: english; objectName: "statusLanguage-English-USA"; width: parent.width; text: "English (USA)"; checked: root.languageStatus === "English (USA);en-US"; onClicked: { languagePopup.close(); root.languageRequested("Current", text) } }
            LmButton { objectName: "statusLanguage-French-France"; width: parent.width; text: "French (France)"; checked: root.languageStatus === "French (France);fr-FR"; onClicked: { languagePopup.close(); root.languageRequested("Current", text) } }
            LmButton { objectName: "statusLanguage-Chinese-simplified"; width: parent.width; text: "Chinese (simplified)"; checked: root.languageStatus === "Chinese (simplified);zh-CN"; onClicked: { languagePopup.close(); root.languageRequested("Current", text) } }
        }
    }
}
