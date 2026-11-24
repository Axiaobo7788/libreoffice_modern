pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../ClassicColorPalette.js" as Palette

LmDialog {
    id: dialog
    objectName: "tablePropertiesDialog"
    anchors.centerIn: parent
    required property var session
    required property Item workspace
    signal restoreFocusRequested()
    property var geometrySnapshot: null
    property double preparationTicket: 0

    function prepare(epoch, generation) {
        requestEpoch = epoch
        requestContextGeneration = generation
        problem = ""
        geometrySnapshot = null
        preparationTicket = 0
        pages.currentIndex = 0
        operation = "prepare"
        waiting = dialog.session.tableLayoutAvailable &&
            dialog.session.requestTableLayout(epoch, generation)
        if (!waiting)
            open()
    }

    function submitLayout() {
        const editingColumns = pages.currentIndex === 2
        if (!(editingColumns ? columnsPage.edited : geometryPage.edited) || waiting ||
                requestEpoch !== dialog.session.documentEpoch ||
                requestContextGeneration !== dialog.session.tableContextGeneration)
            return
        operation = "geometry"
        problem = ""
        waiting = editingColumns
            ? dialog.session.resizeTableColumn(columnsPage.editedColumn,
                  columnsPage.requestedWidth, requestEpoch,
                  requestContextGeneration, preparationTicket)
            : dialog.session.updateTableLayout(geometryPage.alignment,
                  geometryPage.widthHundredths, requestEpoch,
                  requestContextGeneration, preparationTicket)
        if (!waiting)
            problem = dialog.session.tableLayoutError
    }
    property double requestEpoch: -1
    property double requestContextGeneration: -1
    property bool waiting: false
    property string problem: ""
    property string preset: ""
    property string operation: ""
    property string backgroundColor: ""
    property string verticalAlignment: ""
    //: LibreOffice-originated labels kept in the Qt catalogue until
    //: authoritative localized command metadata is available.
    readonly property var presets: [
        { id: "none", label: qsTranslate("TableBorderPresets", "None") },
        { id: "left", label: qsTranslate("TableBorderPresets", "Left") },
        { id: "right", label: qsTranslate("TableBorderPresets", "Right") },
        { id: "left-right", label: qsTranslate("TableBorderPresets", "Left and Right") },
        { id: "top", label: qsTranslate("TableBorderPresets", "Top") },
        { id: "bottom", label: qsTranslate("TableBorderPresets", "Bottom") },
        { id: "top-bottom", label: qsTranslate("TableBorderPresets", "Top and Bottom") },
        { id: "outer", label: qsTranslate("TableBorderPresets", "Outer") }
    ]
    title: qsTranslate("Main", "Table Properties")
    width: Math.min(720, workspace.width - 32)
    standardButtons: Dialog.NoButton
    closePolicy: waiting ? Popup.NoAutoClose : Popup.CloseOnEscape
    onOpened: {
        if (pages.currentIndex === 0 && geometryPage.available)
            geometryPage.focusInitialControl()
        else if (!pages.currentItem.activeFocus)
            pages.currentItem.forceActiveFocus(Qt.TabFocusReason)
    }
    onClosed: {
        waiting = false
        geometrySnapshot = null
        preparationTicket = 0
        problem = ""
        preset = ""
        operation = ""
        backgroundColor = ""
        verticalAlignment = ""
        restoreFocusRequested()
    }
    function submit(nextPreset) {
        if (waiting || requestEpoch !== dialog.session.documentEpoch
                || requestContextGeneration !== dialog.session.tableContextGeneration
                || !dialog.session.tableBorderAvailable) return
        operation = "border"
        preset = nextPreset
        waiting = dialog.session.setTableBorder(
            preset, requestEpoch, requestContextGeneration)
        if (!waiting) problem = dialog.session.tableBorderError
    }
    function focusBackgroundIndex(index) {
        const item = tableCellBackgroundRepeater.itemAt(
            Math.max(0, Math.min(index, Palette.entries.length - 1)))
        if (item) item.forceActiveFocus()
    }
    function submitBackground(nextColor) {
        if (waiting || requestEpoch !== dialog.session.documentEpoch
                || requestContextGeneration !== dialog.session.tableContextGeneration
                || !dialog.session.tableCellBackgroundAvailable) return
        operation = "background"
        backgroundColor = nextColor
        waiting = dialog.session.setTableCellBackground(
            backgroundColor, requestEpoch, requestContextGeneration)
        if (!waiting) problem = dialog.session.tableCellBackgroundError
        if (waiting) tableCellBackgroundPopup.close()
    }
    function submitVerticalAlignment(nextAlignment) {
        if (waiting || requestEpoch !== dialog.session.documentEpoch
                || requestContextGeneration !== dialog.session.tableContextGeneration
                || !dialog.session.tableCellVerticalAlignmentAvailable) return
        operation = "alignment"
        verticalAlignment = nextAlignment
        waiting = dialog.session.setTableCellVerticalAlignment(
            verticalAlignment, requestEpoch, requestContextGeneration)
        if (!waiting)
            problem = dialog.session.tableCellVerticalAlignmentError
    }
    Connections {
        target: dialog.session
        function onTableLayoutPrepared(epoch, generation, ticket, values, ok, error) {
            if (!dialog.waiting || dialog.operation !== "prepare" ||
                    epoch !== dialog.requestEpoch ||
                    generation !== dialog.requestContextGeneration)
                return
            dialog.waiting = false
            dialog.geometrySnapshot = ok ? values : null
            dialog.preparationTicket = ok ? ticket : 0
            if (ok) {
                geometryPage.showPreparedValues()
                columnsPage.showPreparedValues()
            } else
                dialog.problem = error
            dialog.open()
        }
        function onTableLayoutUpdated(epoch, generation, ticket, values, ok, error) {
            if (!dialog.visible || !dialog.waiting || dialog.operation !== "geometry" ||
                    epoch !== dialog.requestEpoch ||
                    generation !== dialog.requestContextGeneration ||
                    ticket !== dialog.preparationTicket)
                return
            dialog.waiting = false
            dialog.preparationTicket = 0
            dialog.problem = error
            if (ok) dialog.close()
        }
        function onTableBorderFinished(epoch, contextGeneration, preset,
                                       applied, error) {
            if (!dialog.visible || !dialog.waiting
                    || dialog.operation !== "border"
                    || epoch !== dialog.requestEpoch
                    || contextGeneration !== dialog.requestContextGeneration
                    || preset !== dialog.preset) return
            dialog.waiting = false
            dialog.problem = error
            if (applied) dialog.close()
        }
        function onTableCellBackgroundFinished(epoch, contextGeneration,
                                               color, applied, error) {
            if (!dialog.visible || !dialog.waiting
                    || dialog.operation !== "background"
                    || epoch !== dialog.requestEpoch
                    || contextGeneration !== dialog.requestContextGeneration
                    || color !== dialog.backgroundColor) return
            dialog.waiting = false
            dialog.problem = error
            if (applied) dialog.close()
        }
        function onTableCellVerticalAlignmentFinished(
            epoch, contextGeneration, alignment, applied, error) {
            if (!dialog.visible || !dialog.waiting
                    || dialog.operation !== "alignment"
                    || epoch !== dialog.requestEpoch
                    || contextGeneration !== dialog.requestContextGeneration
                    || alignment !== dialog.verticalAlignment) return
            dialog.waiting = false
            dialog.problem = error
            if (applied) dialog.close()
        }
        function onChanged() {
            if (dialog.visible && !dialog.waiting &&
                    (!dialog.session.ready || dialog.requestEpoch !== dialog.session.documentEpoch ||
                     dialog.requestContextGeneration !== dialog.session.tableContextGeneration))
                dialog.close()
        }
    }
    ColumnLayout {
        width: parent.width
        spacing: LmTheme.spacing

        Flickable {
            id: tabsViewport
            objectName: "tablePropertiesTabsViewport"
            Layout.fillWidth: true
            Layout.preferredHeight: pages.implicitHeight
            contentWidth: Math.max(width, pages.implicitWidth)
            contentHeight: pages.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            TabBar {
                id: pages
                width: Math.max(parent.width, implicitWidth)
                onCurrentItemChanged: {
                    if (!currentItem)
                        return
                    if (currentItem.x < tabsViewport.contentX)
                        tabsViewport.contentX = currentItem.x
                    else if (currentItem.x + currentItem.width >
                             tabsViewport.contentX + tabsViewport.width)
                        tabsViewport.contentX = Math.max(0, currentItem.x +
                            currentItem.width - tabsViewport.width)
                }
                Repeater {
                    model: [
                        {name: "table", label: qsTranslate("LibreOfficeClassicTableProperties", "Table")},
                        {name: "textFlow", label: qsTranslate("LibreOfficeClassicTableProperties", "Text Flow")},
                        {name: "columns", label: qsTranslate("LibreOfficeClassicTableProperties", "Columns")},
                        {name: "borders", label: qsTranslate("LibreOfficeClassicTableProperties", "Borders")},
                        {name: "background", label: qsTranslate("LibreOfficeClassicTableProperties", "Background")}
                    ]
                    TabButton {
                        id: pageButton
                        required property var modelData
                        objectName: "tablePropertiesTab-" + modelData.name
                        width: implicitWidth
                        text: modelData.label
                        enabled: !dialog.waiting
                        focusPolicy: Qt.StrongFocus
                        onClicked: forceActiveFocus(Qt.OtherFocusReason)
                        Keys.onTabPressed: event => {
                            event.accepted = false
                            if (pages.currentItem !== pageButton)
                                return
                            if (modelData.name === "columns") {
                                event.accepted = true
                                columnsPage.focusInitialControl()
                                return
                            }
                            if (modelData.name !== "borders")
                                return
                            // Resolve the delegate on keypress, after the selected page
                            // has been created, rather than binding to Repeater.itemAt().
                            const firstPreset = borderPresetRepeater.itemAt(0)
                            if (!firstPreset || !firstPreset.enabled)
                                return
                            event.accepted = true
                            firstPreset.forceActiveFocus(Qt.TabFocusReason)
                        }
                    }
                }
            }
        }

        StackLayout {
            Layout.fillWidth: true
            currentIndex: pages.currentIndex
            ColumnLayout {
                LmTableLayoutPage {
                    id: geometryPage
                    visible: available
                    Layout.fillWidth: true
                    snapshot: dialog.geometrySnapshot
                    pending: dialog.waiting || !dialog.preparationTicket
                }
                Label {
                    Layout.fillWidth: true
                    visible: !geometryPage.available && dialog.problem === ""
                    wrapMode: Text.WordWrap
                    text: qsTr("Table geometry is unavailable for the current cell.")
                    color: LmTheme.muted
                }
            }
            ColumnLayout {
                Text {
                    text: qsTranslate("Main", "Cell vertical alignment")
                    color: LmTheme.text
                    font.bold: true
                }
                Text {
                    Layout.fillWidth: true
                    text: qsTranslate("Main", "Align content to the top, center, or bottom of the current cell.")
                    color: LmTheme.muted
                    wrapMode: Text.WordWrap
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: LmTheme.spacing
                    Repeater {
                        model: [
                            { id: "top", label: qsTranslate("TableCellAlignment", "Top") },
                            { id: "center", label: qsTranslate("TableCellAlignment", "Center") },
                            { id: "bottom", label: qsTranslate("TableCellAlignment", "Bottom") }
                        ]
                        LmButton {
                            required property var modelData
                            objectName: "tableCellVerticalAlignment-" + modelData.id
                            Layout.fillWidth: true
                            text: modelData.label
                            enabled: !dialog.waiting
                                     && dialog.requestEpoch === dialog.session.documentEpoch
                                     && dialog.requestContextGeneration === dialog.session.tableContextGeneration
                                     && dialog.session.tableCellVerticalAlignmentAvailable
                            Accessible.name: qsTranslate(
                                "TableCellAlignment", "%1 cell vertical alignment").arg(
                                    modelData.label)
                            Accessible.description: qsTranslate("Main", "Applies an official Writer cell vertical-alignment action; current checked state is unavailable")
                            onClicked: dialog.submitVerticalAlignment(
                                modelData.id)
                        }
                    }
                }
            }
            LmTableColumnsPage {
                id: columnsPage
                snapshot: dialog.geometrySnapshot
                pending: dialog.waiting || !dialog.preparationTicket
                applyButton: layoutApply
                cancelButton: layoutCancel
                currentTab: pages.currentItem
            }
            ColumnLayout {
                Text {
                    text: qsTranslate("Main", "Borders")
                    color: LmTheme.text
                    font.bold: true
                }
                Text {
                    Layout.fillWidth: true
                    text: qsTranslate("Main", "Choose a border arrangement for the current cell.")
                    color: LmTheme.muted
                    wrapMode: Text.WordWrap
                }
                GridLayout {
                    Layout.fillWidth: true
                    columns: 2
                    columnSpacing: LmTheme.spacing
                    rowSpacing: LmTheme.spacing
                    Repeater {
                        id: borderPresetRepeater
                        model: dialog.presets
                        LmButton {
                            required property var modelData
                            objectName: "tableBorderPreset-" + modelData.id
                            Layout.fillWidth: true
                            text: modelData.label
                            enabled: !dialog.waiting
                                     && dialog.requestEpoch === dialog.session.documentEpoch
                                     && dialog.requestContextGeneration === dialog.session.tableContextGeneration
                                     && dialog.session.tableBorderAvailable
                            Accessible.name: qsTranslate(
                                "TableBorderPresets", "%1 border arrangement").arg(
                                    modelData.label)
                            onClicked: dialog.submit(modelData.id)
                        }
                    }
                }
            }
            ColumnLayout {
                Text {
                    text: qsTranslate("Main", "Cell background")
                    color: LmTheme.text
                    font.bold: true
                }
                Text {
                    Layout.fillWidth: true
                    text: qsTranslate("Main", "Apply No Fill or an official LibreOffice standard palette color to the current cell.")
                    color: LmTheme.muted
                    wrapMode: Text.WordWrap
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: LmTheme.spacing
                    LmButton {
                        objectName: "tableCellBackgroundNone"
                        Layout.fillWidth: true
                        text: qsTranslate("Main", "No Fill")
                        enabled: !dialog.waiting
                                 && dialog.requestEpoch === dialog.session.documentEpoch
                                 && dialog.requestContextGeneration === dialog.session.tableContextGeneration
                                 && dialog.session.tableCellBackgroundAvailable
                        Accessible.name: qsTranslate("Main", "No Fill cell background")
                        onClicked: dialog.submitBackground("none")
                    }
                    LmButton {
                        id: tableCellBackgroundPicker
                        objectName: "tableCellBackgroundPicker"
                        Layout.fillWidth: true
                        text: qsTranslate("Main", "Choose Color…")
                        enabled: !dialog.waiting
                                 && dialog.requestEpoch === dialog.session.documentEpoch
                                 && dialog.requestContextGeneration === dialog.session.tableContextGeneration
                                 && dialog.session.tableCellBackgroundAvailable
                        Accessible.name: qsTranslate("Main", "Choose cell background color")
                        onClicked: tableCellBackgroundPopup.open()
                        Keys.onReturnPressed: event => {
                            tableCellBackgroundPopup.open(); event.accepted = true
                        }
                        Keys.onEnterPressed: event => {
                            tableCellBackgroundPopup.open(); event.accepted = true
                        }
                        LmPopover {
                            id: tableCellBackgroundPopup
                            objectName: "tableCellBackgroundPopup"
                            x: Math.min(0, dialog.workspace.width - tableCellBackgroundPicker.mapToItem(dialog.workspace, 0, 0).x - width - 16)
                            y: tableCellBackgroundPicker.height + LmTheme.spacing
                            width: 12 * 24 + 2 * padding
                            height: 10 * 24 + 2 * padding
                            onOpened: Qt.callLater(function() {
                                dialog.focusBackgroundIndex(0)
                            })
                            onClosed: if (!dialog.waiting)
                                tableCellBackgroundPicker.forceActiveFocus()
                            contentItem: GridLayout {
                                columns: 12
                                rowSpacing: 2
                                columnSpacing: 2
                                Repeater {
                                    id: tableCellBackgroundRepeater
                                    model: Palette.entries
                                    delegate: LmButton {
                                        id: swatch
                                        required property var modelData
                                        required property int index
                                        objectName: "tableCellBackgroundSwatch-" + index
                                        Layout.preferredWidth: 22
                                        Layout.preferredHeight: 22
                                        padding: 2
                                        text: ""
                                        Accessible.name: modelData.name + " " + modelData.color
                                        Accessible.description: qsTranslate("Main", "Official LibreOffice standard palette cell background")
                                        background: Rectangle {
                                            color: swatch.modelData.color
                                            border.color: parent.activeFocus
                                                ? LmTheme.accent : LmTheme.border
                                            border.width: parent.activeFocus ? 2 : 1
                                        }
                                        onClicked: dialog.submitBackground(modelData.color)
                                        Keys.onReturnPressed: event => {
                                            dialog.submitBackground(modelData.color)
                                            event.accepted = true
                                        }
                                        Keys.onEnterPressed: event => {
                                            dialog.submitBackground(modelData.color)
                                            event.accepted = true
                                        }
                                        Keys.onLeftPressed: event => {
                                            dialog.focusBackgroundIndex(index - 1)
                                            event.accepted = true
                                        }
                                        Keys.onRightPressed: event => {
                                            dialog.focusBackgroundIndex(index + 1)
                                            event.accepted = true
                                        }
                                        Keys.onUpPressed: event => {
                                            dialog.focusBackgroundIndex(index - 12)
                                            event.accepted = true
                                        }
                                        Keys.onDownPressed: event => {
                                            dialog.focusBackgroundIndex(index + 12)
                                            event.accepted = true
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        Text {
            Layout.fillWidth: true
            visible: dialog.problem !== ""
            text: dialog.problem
            wrapMode: Text.WordWrap
            color: LmTheme.error
        }
        RowLayout {
            Layout.alignment: Qt.AlignRight
            LmButton {
                id: layoutApply
                objectName: "tablePropertiesLayoutApply"
                text: qsTr("OK")
                visible: pages.currentIndex === 0 || pages.currentIndex === 2
                enabled: (pages.currentIndex === 2 ? columnsPage.edited : geometryPage.edited) &&
                         !dialog.waiting &&
                         dialog.preparationTicket > 0 &&
                         dialog.session.tableLayoutAvailable
                Accessible.name: pages.currentIndex === 2
                    ? qsTr("Apply column widths") : qsTr("Apply table layout")
                onClicked: dialog.submitLayout()
                Keys.onReturnPressed: event => { if (!event.isAutoRepeat) click() }
                Keys.onEnterPressed: event => { if (!event.isAutoRepeat) click() }
            }
            LmButton {
                id: layoutCancel
                objectName: "tablePropertiesCancel"
                text: qsTranslate("Main", "Cancel")
                enabled: !dialog.waiting
                onClicked: dialog.close()
            }
        }
    }

    Shortcut {
        sequence: "Ctrl+Return"
        enabled: dialog.visible && layoutApply.visible && layoutApply.enabled
        onActivated: dialog.submitLayout()
    }
}
