pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

LmDialog {
    id: dialog
    objectName: "statusZoomDialog"
    parent: Overlay.overlay
    anchors.centerIn: parent

    property string initialLayoutMode: ""
    property string zoomMode: "custom"
    property string layoutMode: ""
    property bool viewLayoutEnabled: false
    property bool wholePageAvailable: false
    property bool optimalAvailable: false
    property int customPercent: 100
    property var session: null
    property bool waiting: false
    property double requestEpoch: -1
    property string problem: ""

    signal zoomRequested(real value)
    signal wholePageRequested()
    signal optimalRequested()
    signal pageWidthRequested()
    signal restoreFocusRequested()

    // Structure and labels follow LibreOffice 25.8.3.2
    // cui/uiconfig/ui/zoomdialog.ui. Disabled rows preserve the official
    // surface without presenting unsupported viewport modes as functional.
    //: LibreOffice Writer 25.8.3.2 zoomdialog.ui title; temporary catalogue
    //: compatibility pending authoritative upstream-localized metadata.
    title: qsTr("Zoom & View Layout")
    width: Math.min(610, (parent ? parent.width : 642) - 32)
    standardButtons: Dialog.NoButton
    closePolicy: waiting ? Popup.NoAutoClose : Popup.CloseOnEscape

    function prepare(zoom, currentLayoutMode, layoutAvailable) {
        const boundedZoom = Math.max(0.25, Math.min(3.0, zoom))
        customPercent = Math.round(boundedZoom * 100)
        zoomMode = Math.abs(boundedZoom - 1.0) < 0.001 ? "100" : "custom"
        initialLayoutMode = currentLayoutMode
        layoutMode = currentLayoutMode
        viewLayoutEnabled = layoutAvailable && session !== null &&
                (currentLayoutMode === "automatic" ||
                 currentLayoutMode === "single" ||
                 currentLayoutMode === "book")
        waiting = false
        requestEpoch = session !== null ? session.documentEpoch : -1
        problem = ""
        open()
    }

    function applyViewport() {
        if (zoomMode === "optimal")
            optimalRequested()
        else if (zoomMode === "page-width")
            pageWidthRequested()
        else if (zoomMode === "whole-page")
            wholePageRequested()
        else if (zoomMode === "100")
            zoomRequested(1.0)
        else
            zoomRequested(customPercent / 100.0)
    }

    function submit() {
        if (!applyButton.enabled)
            return
        problem = ""
        if (viewLayoutEnabled && layoutMode !== initialLayoutMode) {
            waiting = session.setViewLayoutMode(layoutMode, requestEpoch)
            if (!waiting)
                problem = session.viewLayoutError
            return
        }
        applyViewport()
        close()
    }

    onOpened: Qt.callLater(function() {
        if (zoomMode === "100")
            zoom100.forceActiveFocus(Qt.TabFocusReason)
        else
            customZoom.forceActiveFocus(Qt.TabFocusReason)
    })
    onClosed: {
        waiting = false
        requestEpoch = -1
        problem = ""
        restoreFocusRequested()
    }

    Connections {
        target: dialog.session
        ignoreUnknownSignals: true
        function onViewLayoutFinished(epoch, ticket, mode, applied, error) {
            if (!dialog.visible || !dialog.waiting ||
                    epoch !== dialog.requestEpoch ||
                    mode !== dialog.layoutMode)
                return
            dialog.waiting = false
            dialog.problem = error
            if (!applied) {
                dialog.layoutMode = dialog.initialLayoutMode
                dialog.viewLayoutEnabled = dialog.session !== null &&
                        dialog.session.viewLayoutAvailable
                return
            }
            dialog.initialLayoutMode = mode
            dialog.applyViewport()
            dialog.close()
        }
        function onChanged() {
            if (dialog.visible && dialog.session !== null &&
                    (!dialog.session.ready ||
                     dialog.session.documentEpoch !== dialog.requestEpoch))
                dialog.close()
        }
    }

    ColumnLayout {
        width: parent.width
        spacing: LmTheme.spacing

        GridLayout {
            Layout.fillWidth: true
            columns: dialog.width >= 520 ? 2 : 1
            columnSpacing: LmTheme.pageMargin
            rowSpacing: LmTheme.spacing

            GroupBox {
                //: LibreOffice Writer 25.8.3.2 zoomdialog.ui label2.
                title: qsTr("Zoom Factor")
                Layout.fillWidth: true
                Layout.fillHeight: true
                Accessible.name: title

                ButtonGroup { id: zoomChoices }
                ColumnLayout {
                    anchors.fill: parent
                    spacing: LmTheme.spacing / 2

                    RadioButton {
                        id: optimalZoom
                        objectName: "statusZoomDialogOptimal"
                        //: LibreOffice Writer 25.8.3.2 zoomdialog.ui optimal.
                        text: qsTr("Optimal")
                        enabled: dialog.optimalAvailable && !dialog.waiting
                        checked: dialog.zoomMode === "optimal"
                        ButtonGroup.group: zoomChoices
                        Accessible.description: qsTr("Fit the width of the current text area")
                        onClicked: dialog.zoomMode = "optimal"
                    }
                    RadioButton {
                        objectName: "statusZoomDialogWholePage"
                        //: LibreOffice Writer 25.8.3.2 zoomdialog.ui fitwandh.
                        text: qsTr("Fit width and height")
                        enabled: dialog.wholePageAvailable && !dialog.waiting
                        checked: dialog.zoomMode === "whole-page"
                        ButtonGroup.group: zoomChoices
                        Accessible.description: qsTr("Fit the current page")
                        onClicked: dialog.zoomMode = "whole-page"
                    }
                    RadioButton {
                        id: pageWidth
                        objectName: "statusZoomDialogPageWidth"
                        //: LibreOffice Writer 25.8.3.2 zoomdialog.ui fitw.
                        text: qsTr("Fit width")
                        enabled: !dialog.waiting
                        checked: dialog.zoomMode === "page-width"
                        ButtonGroup.group: zoomChoices
                        onClicked: dialog.zoomMode = "page-width"
                    }
                    RadioButton {
                        id: zoom100
                        objectName: "statusZoomDialog100"
                        //: LibreOffice Writer 25.8.3.2 zoomdialog.ui 100pc.
                        text: qsTr("100%")
                        enabled: !dialog.waiting
                        checked: dialog.zoomMode === "100"
                        ButtonGroup.group: zoomChoices
                        onClicked: dialog.zoomMode = "100"
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        RadioButton {
                            id: customZoom
                            objectName: "statusZoomDialogCustom"
                            //: LibreOffice Writer 25.8.3.2 zoomdialog.ui variable.
                            text: qsTr("Custom")
                            enabled: !dialog.waiting
                            checked: dialog.zoomMode === "custom"
                            ButtonGroup.group: zoomChoices
                            onClicked: dialog.zoomMode = "custom"
                        }
                        SpinBox {
                            id: customPercentControl
                            objectName: "statusZoomDialogCustomPercent"
                            from: 25
                            to: 300
                            stepSize: 5
                            editable: true
                            value: dialog.customPercent
                            enabled: customZoom.checked && !dialog.waiting
                            Accessible.name: qsTr("Custom zoom percentage")
                            textFromValue: function(value) { return value + "%" }
                            valueFromText: function(text) {
                                const parsed = parseInt(text.replace(/[^0-9]/g, ""))
                                return isNaN(parsed) ? value : parsed
                            }
                            onValueModified: {
                                dialog.zoomMode = "custom"
                                dialog.customPercent = value
                            }
                            onValueChanged: if (dialog.customPercent !== value)
                                dialog.customPercent = value
                        }
                    }
                }
            }

            GroupBox {
                //: LibreOffice Writer 25.8.3.2 zoomdialog.ui label1.
                title: qsTr("View Layout")
                Layout.fillWidth: true
                Layout.fillHeight: true
                Accessible.name: title

                ButtonGroup { id: layoutChoices }
                ColumnLayout {
                    anchors.fill: parent
                    spacing: LmTheme.spacing / 2
                    RadioButton {
                        id: automaticLayout
                        objectName: "statusZoomDialogLayoutAutomatic"
                        //: LibreOffice Writer 25.8.3.2 zoomdialog.ui automatic.
                        text: qsTr("Automatic")
                        enabled: dialog.viewLayoutEnabled && !dialog.waiting
                        checked: dialog.layoutMode === "automatic"
                        ButtonGroup.group: layoutChoices
                        onClicked: dialog.layoutMode = "automatic"
                    }
                    RadioButton {
                        objectName: "statusZoomDialogLayoutSingle"
                        //: LibreOffice Writer 25.8.3.2 zoomdialog.ui singlepage.
                        text: qsTr("Single page")
                        enabled: dialog.viewLayoutEnabled && !dialog.waiting
                        checked: dialog.layoutMode === "single"
                        ButtonGroup.group: layoutChoices
                        onClicked: dialog.layoutMode = "single"
                    }
                    RadioButton {
                        id: columnsLayout
                        objectName: "statusZoomDialogLayoutColumns"
                        //: LibreOffice Writer 25.8.3.2 zoomdialog.ui columns.
                        text: qsTr("Columns")
                        enabled: dialog.viewLayoutEnabled && !dialog.waiting
                        checked: dialog.layoutMode === "book"
                        ButtonGroup.group: layoutChoices
                        onClicked: dialog.layoutMode = "book"
                    }
                    RowLayout {
                        Layout.leftMargin: LmTheme.pageMargin
                        SpinBox {
                            objectName: "statusZoomDialogColumnsCount"
                            from: 2
                            to: 2
                            value: 2
                            enabled: false
                            Accessible.name: qsTr("Columns")
                            Accessible.description: qsTr("Only two-page book view is available")
                        }
                        CheckBox {
                            objectName: "statusZoomDialogBookMode"
                            //: LibreOffice Writer 25.8.3.2 zoomdialog.ui bookmode.
                            text: qsTr("Book mode")
                            checked: dialog.layoutMode === "book"
                            enabled: false
                            Accessible.description: qsTr("Only two-page book view is available")
                        }
                    }
                }
            }
        }

        Text {
            Layout.fillWidth: true
            text: qsTr("Arbitrary column layouts are not implemented yet.")
            color: LmTheme.muted
            wrapMode: Text.WordWrap
            font.pixelSize: LmTheme.smallSize
            Accessible.name: text
        }

        Text {
            Layout.fillWidth: true
            visible: dialog.waiting || dialog.problem !== ""
            text: dialog.waiting
                ? qsTr("Applying view layout…") : dialog.problem
            color: dialog.problem === "" ? LmTheme.muted : LmTheme.error
            wrapMode: Text.WordWrap
            Accessible.name: text
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: LmTheme.spacing
            Item { Layout.fillWidth: true }
            LmButton {
                id: applyButton
                objectName: "statusZoomDialogApply"
                text: qsTr("OK")
                enabled: !dialog.waiting &&
                         (dialog.zoomMode === "page-width" ||
                          dialog.zoomMode === "optimal" ||
                          dialog.zoomMode === "whole-page" ||
                          dialog.zoomMode === "100" ||
                          (dialog.zoomMode === "custom" &&
                           dialog.customPercent >= 25 &&
                           dialog.customPercent <= 300))
                Accessible.description: qsTr("Apply zoom and view layout")
                onClicked: dialog.submit()
            }
            LmButton {
                objectName: "statusZoomDialogCancel"
                text: qsTr("Cancel")
                enabled: !dialog.waiting
                onClicked: dialog.close()
            }
        }
    }
}
