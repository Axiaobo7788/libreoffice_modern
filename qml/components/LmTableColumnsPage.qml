pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: page

    required property var snapshot
    required property bool pending
    required property Item applyButton
    required property Item cancelButton
    required property Item currentTab
    readonly property int centeredAlignment: 1
    readonly property var columns: snapshot && snapshot.alignment === centeredAlignment && snapshot.columns
        ? snapshot.columns : null
    readonly property bool available: columns !== null
    property int editedColumn: -1
    property int requestedWidth: 0
    readonly property bool edited: available && editedColumn >= 0 &&
        requestedWidth > 0 && requestedWidth !== columns.widths[editedColumn]

    function displayWidth(hundredths) {
        return Number(hundredths / 100).toLocaleString(Qt.locale(), "f", 2)
    }

    function showPreparedValues() {
        editedColumn = -1
        requestedWidth = 0
        firstWidth.text = available ? displayWidth(columns.widths[0]) : ""
        secondWidth.text = available ? displayWidth(columns.widths[1]) : ""
    }

    function focusInitialControl() {
        if (firstWidth.enabled)
            firstWidth.forceActiveFocus(Qt.TabFocusReason)
        else
            cancelButton.forceActiveFocus(Qt.TabFocusReason)
    }

    function editWidth(column, field, companion) {
        editedColumn = column
        requestedWidth = field.acceptableInput
            ? Math.round(Number.fromLocaleString(Qt.locale(), field.text) * 100) : 0
        const companionWidth = requestedWidth > 0
            ? snapshot.widthHundredths - requestedWidth : columns.widths[1 - column]
        companion.text = displayWidth(companionWidth)
    }

    Label {
        Layout.fillWidth: true
        visible: !page.available
        wrapMode: Text.WordWrap
        text: qsTr("Column width editing is available for centered tables with two columns.")
        color: LmTheme.muted
    }

    CheckBox {
        visible: page.available
        enabled: false
        //: Writer 25.8.3.2, tablecolumnpage.ui adaptwidth.
        text: qsTranslate("LibreOfficeClassicTableProperties", "Adapt table width")
    }

    CheckBox {
        visible: page.available
        enabled: false
        //: Writer 25.8.3.2, tablecolumnpage.ui adaptcolumns.
        text: qsTranslate("LibreOfficeClassicTableProperties", "Adjust columns proportionally")
    }

    RowLayout {
        visible: page.available
        Label {
            //: Writer 25.8.3.2, tablecolumnpage.ui spaceft.
            text: qsTranslate("LibreOfficeClassicTableProperties", "Remaining space:")
        }
        Label {
            text: page.available ? page.displayWidth(page.columns.remainingWidth) + "″" : ""
        }
    }

    GroupBox {
        visible: page.available
        Layout.fillWidth: true
        //: Writer 25.8.3.2, tablecolumnpage.ui label26.
        title: qsTranslate("LibreOfficeClassicTableProperties", "Column Width")
        GridLayout {
            width: parent.width
            columns: 4
            Label { Layout.columnSpan: 2; text: "1" }
            Label { Layout.columnSpan: 2; text: "2" }
            TextField {
                id: firstWidth
                objectName: "tableColumnWidth1"
                Layout.fillWidth: true
                enabled: page.available && !page.pending
                inputMethodHints: Qt.ImhFormattedNumbersOnly
                validator: DoubleValidator {
                    locale: Qt.locale().name
                    notation: DoubleValidator.StandardNotation
                    decimals: 2
                    bottom: page.available ? page.columns.minimums[0] / 100.0 : 0
                    top: page.available
                        ? (page.snapshot.widthHundredths - page.columns.minimums[1]) / 100.0 : 0
                }
                Accessible.name: qsTr("Column %1 width in inches").arg(1)
                KeyNavigation.tab: secondWidth
                KeyNavigation.backtab: page.currentTab
                onTextEdited: page.editWidth(0, firstWidth, secondWidth)
            }
            Label { text: "″"; Accessible.ignored: true }
            TextField {
                id: secondWidth
                objectName: "tableColumnWidth2"
                Layout.fillWidth: true
                enabled: page.available && !page.pending
                inputMethodHints: Qt.ImhFormattedNumbersOnly
                validator: DoubleValidator {
                    locale: Qt.locale().name
                    notation: DoubleValidator.StandardNotation
                    decimals: 2
                    bottom: page.available ? page.columns.minimums[1] / 100.0 : 0
                    top: page.available
                        ? (page.snapshot.widthHundredths - page.columns.minimums[0]) / 100.0 : 0
                }
                Accessible.name: qsTr("Column %1 width in inches").arg(2)
                KeyNavigation.tab: page.applyButton.enabled ? page.applyButton : page.cancelButton
                KeyNavigation.backtab: firstWidth
                onTextEdited: page.editWidth(1, secondWidth, firstWidth)
            }
            Label { text: "″"; Accessible.ignored: true }
        }
    }
}
