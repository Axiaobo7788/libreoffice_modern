import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
Rectangle {
    id: root
    property string status: ""
    property string pageDetail: ""
    property string detail: ""
    property string pageStyleName: ""
    property string languageStatus: ""
    property bool languageEnabled: false
    property bool languagePending: false
    property bool compact: false
    property bool narrow: false
    property real zoom: 1
    signal zoomRequested(real value)
    signal fitRequested()
    signal languageRequested(string scope, string language)
    function languageLabel(value) {
        if (value === "*") return qsTr("Multiple Languages")
        const split = value.lastIndexOf(";")
        return split > 0 ? value.slice(0, split) : value
    }
    implicitHeight: LmTheme.controlHeight + 2 * LmTheme.spacing
    color: LmTheme.surface
    Accessible.name: qsTr("Document status")
    RowLayout {
        anchors.fill: parent; anchors.leftMargin: LmTheme.pageMargin; anchors.rightMargin: LmTheme.pageMargin; spacing: LmTheme.spacing
        Text { objectName: "statusBarState"; text: root.status; color: LmTheme.muted; font.pixelSize: LmTheme.smallSize; elide: Text.ElideRight; Layout.fillWidth: true }
        Text { objectName: "statusBarPageDetail"; text: root.pageDetail; color: LmTheme.muted; font.pixelSize: LmTheme.smallSize; visible: !root.narrow && text.length > 0; Accessible.name: text }
        Text { objectName: "statusBarDetail"; text: root.detail; color: LmTheme.muted; font.pixelSize: LmTheme.smallSize; visible: !root.narrow; Accessible.name: text }
        Text {
            objectName: "statusBarPageStyle"
            text: root.pageStyleName
            color: LmTheme.muted
            font.pixelSize: LmTheme.smallSize
            visible: !root.narrow && !root.compact && text.length > 0
            elide: Text.ElideRight
            Layout.minimumWidth: 79
            Layout.preferredWidth: Math.min(160, Math.max(79, implicitWidth))
            Layout.maximumWidth: 160
            Accessible.name: qsTr("Page Style: %1").arg(text)
            Accessible.description: qsTr("Current Writer page style")
        }
        LmButton {
            objectName: "statusBarLanguage"
            visible: !root.narrow && root.languageStatus.length > 0
            enabled: root.languageEnabled && !root.languagePending
            text: root.languagePending ? qsTr("Language…") : root.languageLabel(root.languageStatus)
            Accessible.name: qsTr("Language: %1").arg(root.languageLabel(root.languageStatus))
            Accessible.description: qsTr("Set the language for the current selection")
            onClicked: languagePopup.open()
        }
        LmButton { objectName: "statusZoomPageWidth"; text: qsTr("Fit"); visible: root.narrow; Accessible.name: qsTr("Fit page width"); onClicked: root.fitRequested() }
        LmButton { objectName: "statusZoomOut"; text: "−"; Accessible.name: qsTr("Zoom out"); onClicked: root.zoomRequested(root.zoom - 0.1) }
        Slider {
            objectName: "statusZoomSlider"
            visible: !root.narrow
            Layout.preferredWidth: 130
            from: 0.25; to: 3.0; stepSize: 0.05
            value: root.zoom
            Accessible.name: qsTr("Zoom")
            Accessible.description: qsTr("Adjust document zoom")
            onMoved: root.zoomRequested(value)
        }
        LmButton { objectName: "statusZoomIn"; text: "+"; Accessible.name: qsTr("Zoom in"); onClicked: root.zoomRequested(root.zoom + 0.1) }
        Text { objectName: "statusZoomValue"; text: Math.round(root.zoom * 100) + "%"; color: LmTheme.text; font.pixelSize: LmTheme.smallSize; Accessible.name: qsTr("Zoom: %1%").arg(Math.round(root.zoom * 100)) }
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
            Text { text: qsTr("For Selection"); color: LmTheme.text; font.bold: true; padding: 6 }
            LmButton { id: english; objectName: "statusLanguage-English-USA"; width: parent.width; text: "English (USA)"; checked: root.languageStatus === "English (USA);en-US"; onClicked: { languagePopup.close(); root.languageRequested("Current", text) } }
            LmButton { objectName: "statusLanguage-French-France"; width: parent.width; text: "French (France)"; checked: root.languageStatus === "French (France);fr-FR"; onClicked: { languagePopup.close(); root.languageRequested("Current", text) } }
            LmButton { objectName: "statusLanguage-Chinese-simplified"; width: parent.width; text: "Chinese (simplified)"; checked: root.languageStatus === "Chinese (simplified);zh-CN"; onClicked: { languagePopup.close(); root.languageRequested("Current", text) } }
        }
    }
}
