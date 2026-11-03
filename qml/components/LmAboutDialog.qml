import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

LmDialog {
    id: root
    objectName: "classicAboutDialog"
    modal: true
    standardButtons: Dialog.NoButton
    closePolicy: Popup.CloseOnEscape

    property string productDisplayName: "LibreOffice Modern"
    property string applicationVersion: ""
    property string writerRuntimeVersion: ""
    property string interfaceLocale: "en"

    function parseWriterVersion(value) {
        if (value.length === 0)
            return { version: "", build: "" }
        try {
            const info = JSON.parse(value)
            const name = typeof info.ProductName === "string"
                ? info.ProductName.trim() : ""
            const baseVersion = typeof info.ProductVersion === "string"
                ? info.ProductVersion.trim() : ""
            const extension = typeof info.ProductExtension === "string"
                ? info.ProductExtension.trim() : ""
            const version = baseVersion + extension
            const display = (name + " " + version).trim()
            if (display.length > 0)
                return {
                    version: display,
                    build: typeof info.BuildId === "string"
                        ? info.BuildId.trim() : ""
                }
        } catch (error) {
            // Older maintained runtimes may return a plain version string.
        }
        return { version: value, build: "" }
    }

    readonly property var writerVersionInfo:
        parseWriterVersion(writerRuntimeVersion)
    readonly property string writerVersionDisplay: writerVersionInfo.version
    readonly property string writerBuildIdentity: writerVersionInfo.build
    readonly property string writerBuildDisplay:
        writerBuildIdentity.length > 25
            ? writerBuildIdentity.slice(0, 25) + "..." : writerBuildIdentity
    readonly property string interfaceLanguage:
        interfaceLocale === "zh_CN" ? qsTr("Simplified Chinese") : qsTr("English")

    title: qsTr("About %1").arg(productDisplayName)
    width: Math.min(560, parent ? parent.width - 32 : 560)
    onOpened: closeButton.forceActiveFocus()

    ColumnLayout {
        width: parent.width
        spacing: LmTheme.spacing * 1.5

        Text {
            objectName: "classicAboutProductName"
            Layout.fillWidth: true
            text: root.productDisplayName
            color: LmTheme.text
            font.pixelSize: LmTheme.headingSize
            font.bold: true
            wrapMode: Text.WordWrap
            Accessible.name: text
        }
        Text {
            objectName: "classicAboutDescription"
            Layout.fillWidth: true
            text: qsTr("LibreOffice Modern provides a Qt Quick interface for LibreOffice Writer.")
            color: LmTheme.text
            font.pixelSize: LmTheme.bodySize
            wrapMode: Text.WordWrap
            Accessible.name: text
        }
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 1
            color: LmTheme.border
        }
        Text {
            objectName: "classicAboutVersionHeading"
            Layout.fillWidth: true
            text: qsTr("Version Information")
            color: LmTheme.text
            font.pixelSize: LmTheme.bodySize
            font.bold: true
            Accessible.name: text
        }
        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: LmTheme.spacing * 2
            rowSpacing: LmTheme.spacing

            Text {
                text: qsTr("Application version:")
                color: LmTheme.muted
                font.pixelSize: LmTheme.bodySize
            }
            Text {
                objectName: "classicAboutApplicationVersion"
                Layout.fillWidth: true
                text: root.applicationVersion.length > 0
                    ? root.applicationVersion : qsTr("Not available")
                color: LmTheme.text
                font.pixelSize: LmTheme.bodySize
                wrapMode: Text.WrapAnywhere
                Accessible.name: qsTr("Application version: %1").arg(text)
            }
            Text {
                visible: root.writerVersionDisplay.length > 0
                text: qsTr("Writer engine:")
                color: LmTheme.muted
                font.pixelSize: LmTheme.bodySize
            }
            Text {
                objectName: "classicAboutWriterEngine"
                visible: root.writerVersionDisplay.length > 0
                Layout.fillWidth: true
                text: root.writerVersionDisplay
                color: LmTheme.text
                font.pixelSize: LmTheme.bodySize
                wrapMode: Text.WrapAnywhere
                Accessible.name: qsTr("Writer engine: %1").arg(text)
            }
            Text {
                visible: root.writerBuildIdentity.length > 0
                text: qsTr("Build:")
                color: LmTheme.muted
                font.pixelSize: LmTheme.bodySize
            }
            Text {
                objectName: "classicAboutWriterBuild"
                visible: root.writerBuildIdentity.length > 0
                Layout.fillWidth: true
                text: root.writerBuildDisplay
                color: LmTheme.text
                font.pixelSize: LmTheme.bodySize
                wrapMode: Text.WrapAnywhere
                Accessible.name: qsTr("Writer build: %1").arg(
                    root.writerBuildIdentity)
            }
            Text {
                text: qsTr("User interface:")
                color: LmTheme.muted
                font.pixelSize: LmTheme.bodySize
            }
            Text {
                objectName: "classicAboutUserInterface"
                Layout.fillWidth: true
                text: qsTr("Qt Quick")
                color: LmTheme.text
                font.pixelSize: LmTheme.bodySize
                Accessible.name: qsTr("User interface: %1").arg(text)
            }
            Text {
                text: qsTr("UI language:")
                color: LmTheme.muted
                font.pixelSize: LmTheme.bodySize
            }
            Text {
                objectName: "classicAboutLanguage"
                Layout.fillWidth: true
                text: root.interfaceLanguage
                color: LmTheme.text
                font.pixelSize: LmTheme.bodySize
                Accessible.name: qsTr("UI language: %1").arg(text)
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            LmButton {
                id: closeButton
                objectName: "classicAboutClose"
                text: qsTr("Close")
                Accessible.name: text
                Accessible.description: qsTr("Close About dialog")
                onClicked: root.reject()
            }
        }
    }
}
