pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

LmDialog {
    id: dialog
    objectName: "pdfExportOptionsDialog"
    anchors.centerIn: parent
    required property var session
    property double requestEpoch: -1
    property int observedPageCount: 0
    property bool proceeding: false
    readonly property bool current:
        session.ready && session.documentEpoch === requestEpoch
    readonly property bool rangeValid:
        session.physicalPageCount === observedPageCount
        && session.pdfPageRangeValid(pageRange.text, observedPageCount)

    readonly property int imageResolutionDpi:
        reduceResolution.checked ? Number(resolution.editText) : 0
    readonly property bool resolutionValid:
        !reduceResolution.checked || (resolution.acceptableInput
            && !resolution.inputMethodComposing
            && imageResolutionDpi >= 75 && imageResolutionDpi <= 1200)

    signal targetRequested(string pageRange, int pageCount, bool losslessImages,
                           int jpegQuality, int imageResolutionDpi,
                           bool viewAfterExport, double epoch)
    signal restoreFocusRequested()

    title: qsTr("PDF Options")
    width: Math.min(448, (parent ? parent.width : 480) - 32)
    standardButtons: Dialog.NoButton
    closePolicy: Popup.CloseOnEscape

    function prepare(epoch, pageCount) {
        requestEpoch = epoch
        observedPageCount = pageCount
        proceeding = false
        allPages.checked = true
        jpegImages.checked = true
        quality.value = 90
        viewPdf.checked = false
        reduceResolution.checked = true
        resolution.currentIndex = 2
        resolution.editText = resolution.currentText
        pageRange.clear()
        open()
    }

    function proceed() {
        if (acceptButton.enabled) {
            proceeding = true
            close()
        }
    }

    onOpened: allPages.forceActiveFocus(Qt.TabFocusReason)
    onClosed: {
        if (proceeding && current)
            targetRequested(allPages.checked ? "" : pageRange.text,
                            allPages.checked ? 0 : observedPageCount,
                            losslessImages.checked, jpegImages.checked ? quality.value : 0,
                            imageResolutionDpi, viewPdf.checked, requestEpoch)
        else
            restoreFocusRequested()
        proceeding = false
        requestEpoch = -1
    }

    Connections {
        target: dialog.session
        function onChanged() {
            if (dialog.visible && !dialog.current) {
                dialog.proceeding = false
                dialog.close()
            }
        }
    }

    ColumnLayout {
        width: parent.width
        spacing: LmTheme.spacing
        // LibreOffice 25.8.3.2 filter/uiconfig/ui/pdfgeneralpage.ui.
        Label { text: qsTr("Range"); color: LmTheme.text }
        ButtonGroup { id: scopeGroup }
        RadioButton {
            id: allPages
            objectName: "pdfExportAllPages"
            text: qsTr("All")
            Accessible.name: text
            palette.windowText: LmTheme.text
            ButtonGroup.group: scopeGroup
            Keys.onReturnPressed: event => { if (!event.isAutoRepeat) dialog.proceed() }
            Keys.onEnterPressed: event => { if (!event.isAutoRepeat) dialog.proceed() }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: LmTheme.spacing
            RadioButton {
                id: selectedPages
                objectName: "pdfExportSelectedPages"
                text: qsTr("Pages:")
                Accessible.name: text
                enabled: dialog.observedPageCount > 0
                palette.windowText: LmTheme.text
                ButtonGroup.group: scopeGroup
                onClicked: pageRange.forceActiveFocus(Qt.TabFocusReason)
            }
            TextField {
                id: pageRange
                objectName: "pdfExportPageRange"
                Layout.fillWidth: true
                implicitHeight: LmTheme.controlHeight
                enabled: selectedPages.checked
                placeholderText: dialog.observedPageCount >= 5 ? "2,4-5" : "1"
                palette.text: LmTheme.text
                palette.base: LmTheme.surface
                palette.highlight: LmTheme.accent
                palette.highlightedText: LmTheme.onAccent
                Accessible.name: qsTr("Page range")
                Accessible.description: instructions.text
                onAccepted: dialog.proceed()
            }
        }
        Label {
            id: instructions
            Layout.fillWidth: true
            visible: selectedPages.checked
            wrapMode: Text.WordWrap
            color: dialog.rangeValid || pageRange.text.length === 0
                ? LmTheme.text : LmTheme.error
            text: dialog.observedPageCount !== dialog.session.physicalPageCount
                ? qsTr("The page count changed. Reopen PDF Options to choose pages.")
                : qsTr("Use physical pages 1–%1. Separate pages with commas and ranges with hyphens.")
                  .arg(dialog.observedPageCount)
        }
        CheckBox {
            id: viewPdf
            objectName: "pdfExportViewAfterExport"
            text: qsTr("View PDF after export")
            palette.windowText: LmTheme.text
            Accessible.name: text
            Accessible.description: qsTr("Open the exported document in the system default PDF viewer.")
            Keys.onReturnPressed: event => { if (!event.isAutoRepeat) dialog.proceed() }
            Keys.onEnterPressed: event => { if (!event.isAutoRepeat) dialog.proceed() }
        }
        Label { text: qsTr("Images"); color: LmTheme.text }
        ButtonGroup { id: compressionGroup }
        RadioButton {
            id: losslessImages
            objectName: "pdfExportLosslessImages"
            text: qsTr("Lossless compression")
            Accessible.name: text
            palette.windowText: LmTheme.text
            ButtonGroup.group: compressionGroup
            Keys.onReturnPressed: event => { if (!event.isAutoRepeat) dialog.proceed() }
            Keys.onEnterPressed: event => { if (!event.isAutoRepeat) dialog.proceed() }
        }
        Flow {
            Layout.fillWidth: true
            spacing: LmTheme.spacing
            RadioButton {
                id: jpegImages
                objectName: "pdfExportJpegImages"
                text: qsTr("JPEG compression")
                Accessible.name: text
                palette.windowText: LmTheme.text
                ButtonGroup.group: compressionGroup
                Keys.onReturnPressed: event => { if (!event.isAutoRepeat) dialog.proceed() }
                Keys.onEnterPressed: event => { if (!event.isAutoRepeat) dialog.proceed() }
            }
            RowLayout {
                spacing: LmTheme.spacing
                enabled: jpegImages.checked
                Label {
                    id: qualityLabel
                    text: qsTr("Quality:")
                    color: LmTheme.text
                }
                SpinBox {
                    id: quality
                    objectName: "pdfExportJpegQuality"
                    Layout.preferredWidth: 128
                    Layout.preferredHeight: LmTheme.controlHeight
                    editable: true
                    live: true
                    from: 1
                    to: 100
                    Accessible.name: qualityLabel.text
                    Accessible.description: qsTr("Enter the quality level for JPEG compression.")
                }
                Label { text: "%"; color: LmTheme.text }
            }
        }
        Flow {
            Layout.fillWidth: true
            spacing: LmTheme.spacing
            CheckBox {
                id: reduceResolution
                objectName: "pdfExportReduceImageResolution"
                text: qsTr("Change image resolution to:")
                palette.windowText: LmTheme.text
                Accessible.name: text
                Accessible.description: qsTr("Select to resample or down-size the images to a lower number of pixels per inch.")
                Keys.onReturnPressed: event => { if (!event.isAutoRepeat) dialog.proceed() }
                Keys.onEnterPressed: event => { if (!event.isAutoRepeat) dialog.proceed() }
            }
            RowLayout {
                spacing: LmTheme.spacing
                enabled: reduceResolution.checked
                ComboBox {
                    id: resolution
                    objectName: "pdfExportImageResolution"
                    Layout.preferredWidth: 116
                    Layout.preferredHeight: LmTheme.controlHeight
                    editable: true
                    model: ["75", "150", "300", "600", "1200"]
                    currentIndex: 2
                    inputMethodHints: Qt.ImhDigitsOnly
                    validator: RegularExpressionValidator { regularExpression: /[0-9]{1,4}/ }
                    Accessible.name: reduceResolution.text
                    Accessible.description: qsTr("Select the target resolution for the images.")
                    onAccepted: dialog.proceed()
                }
                Label { text: qsTr("DPI"); color: LmTheme.text }
            }
        }
        Label {
            Layout.fillWidth: true
            visible: reduceResolution.checked && resolution.editText.length > 0
                && !resolution.inputMethodComposing && !dialog.resolutionValid
            wrapMode: Text.WordWrap
            text: qsTr("Use an image resolution from 75 to 1200 DPI.")
            color: LmTheme.error
        }
        RowLayout {
            Layout.alignment: Qt.AlignRight
            spacing: LmTheme.spacing
            LmButton {
                id: acceptButton
                objectName: "pdfExportOptionsAccept"
                text: qsTr("Export")
                enabled: dialog.current && (allPages.checked
                    || (dialog.rangeValid && !pageRange.inputMethodComposing))
                    && (!jpegImages.checked || (!quality.inputMethodComposing
                        && quality.contentItem?.acceptableInput === true))
                    && dialog.resolutionValid
                Keys.onReturnPressed: event => { if (!event.isAutoRepeat) click() }
                Keys.onEnterPressed: event => { if (!event.isAutoRepeat) click() }
                onClicked: dialog.proceed()
            }
            LmButton {
                objectName: "pdfExportOptionsCancel"
                text: qsTr("Cancel")
                Keys.onReturnPressed: event => { if (!event.isAutoRepeat) click() }
                Keys.onEnterPressed: event => { if (!event.isAutoRepeat) click() }
                onClicked: dialog.close()
            }
        }
    }
}
