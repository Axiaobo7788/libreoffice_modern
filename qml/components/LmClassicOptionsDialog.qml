pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

LmDialog {
    id: root
    required property var languageController
    property string draftLocale: "en"
    property string problem: ""

    title: qsTr("Options")
    standardButtons: Dialog.NoButton

    onAboutToShow: {
        draftLocale = languageController.locale
        problem = ""
    }
    onOpened: languagePicker.forceActiveFocus(Qt.PopupFocusReason)

    function applyChoice(closeAfter) {
        if (!languageController.savePreference(draftLocale)) {
            problem = qsTr("Could not save the interface language.")
            return
        }
        problem = ""
        if (closeAfter)
            accept()
    }

    function localeLabel(index) {
        return [qsTr("English"), qsTr("Chinese (simplified)")][index] ?? ""
    }

    contentItem: ColumnLayout {
        spacing: LmTheme.spacing

        Label {
            Layout.fillWidth: true
            text: qsTr("Languages and Locales – General")
            color: LmTheme.text
            wrapMode: Text.WordWrap
        }
        Label {
            text: qsTr("Language Of")
            color: LmTheme.text
            font.bold: true
        }
        GridLayout {
            Layout.fillWidth: true
            columns: root.width >= 420 ? 2 : 1
            columnSpacing: LmTheme.spacing
            rowSpacing: LmTheme.spacing

            Label {
                id: fieldLabel
                text: qsTr("User interface:")
                color: LmTheme.text
            }
            ComboBox {
                id: languagePicker
                objectName: "classicInterfaceLanguage"
                Layout.fillWidth: true
                Layout.minimumHeight: LmTheme.controlHeight
                Accessible.name: fieldLabel.text
                // The locale IDs stay stable when Apply retranslates the labels.
                model: ["en", "zh_CN"]
                currentIndex: model.indexOf(root.draftLocale)
                displayText: root.localeLabel(currentIndex)
                onActivated: root.draftLocale = currentText
                delegate: ItemDelegate {
                    required property int index
                    width: languagePicker.width
                    text: root.localeLabel(index)
                    highlighted: languagePicker.highlightedIndex === index
                }
            }
        }
        Label {
            Layout.fillWidth: true
            text: qsTr("This changes the application interface. Document languages are set in Writer.")
            textFormat: Text.PlainText
            wrapMode: Text.WordWrap
            color: LmTheme.muted
        }
        LmNotification {
            Layout.fillWidth: true
            visible: root.problem.length > 0
            text: root.problem
            severity: "error"
        }
        RowLayout {
            Layout.alignment: Qt.AlignRight
            spacing: LmTheme.spacing
            LmButton {
                objectName: "classicInterfaceLanguageApply"
                text: qsTr("Apply")
                onClicked: root.applyChoice(false)
            }
            LmButton {
                objectName: "classicInterfaceLanguageCancel"
                text: qsTr("Cancel")
                onClicked: root.reject()
            }
            LmButton {
                objectName: "classicInterfaceLanguageAccept"
                text: qsTr("OK")
                onClicked: root.applyChoice(true)
            }
        }
    }
}
