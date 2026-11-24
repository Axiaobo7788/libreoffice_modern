pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: page

    required property var snapshot
    required property bool pending
    readonly property bool available: snapshot !== null
    readonly property int automaticAlignment: 0
    readonly property int centeredAlignment: 1
    readonly property int leftAlignment: 2
    readonly property int rightAlignment: 3
    readonly property int alignment: centerOption.checked ? centeredAlignment
        : leftOption.checked ? leftAlignment : rightOption.checked ? rightAlignment
        : automaticAlignment
    readonly property bool fixedAlignmentAvailable: available && !!snapshot.columns
    readonly property bool widthEditable: available && centerOption.checked &&
        (snapshot.alignment === automaticAlignment || snapshot.alignment === centeredAlignment)

    // Reformatting on every keystroke overwrites the partially typed decimal.
    readonly property int widthHundredths: alignment === automaticAlignment || !available ? 0
        : widthEditable ? (widthEditor.acceptableInput
            ? tableWidth.valueFromText(widthEditor.text, tableWidth.locale) : 0)
        : snapshot.widthHundredths
    readonly property bool edited: available &&
        (alignment === automaticAlignment || widthHundredths > 0) &&
        (alignment !== snapshot.alignment ||
         (widthEditable && widthHundredths !== snapshot.widthHundredths))

    function restoreNativeWidth() {
        if (available)
            tableWidth.value = snapshot.widthHundredths
    }

    function showPreparedValues() {
        if (!available)
            return
        automaticOption.checked = snapshot.alignment === automaticAlignment
        centerOption.checked = snapshot.alignment === centeredAlignment
        leftOption.checked = snapshot.alignment === leftAlignment
        rightOption.checked = snapshot.alignment === rightAlignment
        restoreNativeWidth()
    }

    function focusInitialControl() {
        if (!available || pending)
            return
        const current = centerOption.checked ? centerOption : leftOption.checked ? leftOption
            : rightOption.checked ? rightOption : automaticOption
        current.forceActiveFocus(Qt.TabFocusReason)
    }

    GridLayout {
        Layout.fillWidth: true
        columns: width >= 435 ? 2 : 1
        columnSpacing: LmTheme.pageMargin
        rowSpacing: LmTheme.spacing

        GroupBox {
            title: qsTranslate("LibreOfficeClassicTableProperties", "Properties")
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignTop

            GridLayout {
                width: parent.width
                columns: 3
                columnSpacing: LmTheme.spacing
                rowSpacing: LmTheme.spacing

                Label {
                    text: qsTranslate("LibreOfficeClassicTableProperties", "Name")
                    color: LmTheme.text
                }
                TextField {
                    objectName: "tableLayoutName"
                    Layout.columnSpan: 2
                    Layout.fillWidth: true
                    readOnly: true
                    text: page.available ? page.snapshot.tableName : ""
                    Accessible.name: qsTranslate("LibreOfficeClassicTableProperties", "Name")
                    Accessible.description: qsTr("Current table name")
                }

                Label {
                    text: qsTranslate("LibreOfficeClassicTableProperties", "Width")
                    color: tableWidth.enabled ? LmTheme.text : LmTheme.muted
                }
                SpinBox {
                    id: tableWidth
                    objectName: "tableLayoutWidth"
                    Layout.fillWidth: true
                    enabled: !page.pending && page.widthEditable
                    editable: true
                    from: page.available ? page.snapshot.minimumWidth : 0
                    to: page.available ? page.snapshot.maximumWidth : 0
                    value: 0
                    stepSize: 10
                    textFromValue: (value, locale) => Number(value / 100).toLocaleString(locale, "f", 2)
                    valueFromText: (text, locale) => {
                        const inches = Number.fromLocaleString(locale, text)
                        return isFinite(inches) ? Math.round(inches * 100) : tableWidth.value
                    }
                    validator: DoubleValidator {
                        locale: tableWidth.locale.name
                        notation: DoubleValidator.StandardNotation
                        decimals: 2
                        bottom: tableWidth.from / 100.0
                        top: tableWidth.to / 100.0
                    }
                    Accessible.name: qsTranslate("LibreOfficeClassicTableProperties", "Width")
                    Accessible.description: qsTr("Table width in inches")
                    contentItem: TextInput {
                        id: widthEditor
                        text: tableWidth.displayText
                        font: tableWidth.font
                        validator: tableWidth.validator
                        inputMethodHints: Qt.ImhFormattedNumbersOnly
                        horizontalAlignment: TextInput.AlignHCenter
                        verticalAlignment: TextInput.AlignVCenter
                        selectByMouse: true
                        color: tableWidth.enabled ? LmTheme.text : LmTheme.muted
                        Accessible.name: qsTranslate("LibreOfficeClassicTableProperties", "Width")
                        Accessible.description: qsTr("Table width in inches")
                    }
                }
                Label {
                    text: "″"
                    color: tableWidth.enabled ? LmTheme.text : LmTheme.muted
                    Accessible.ignored: true
                }
            }
        }

        GroupBox {
            title: qsTranslate("LibreOfficeClassicTableProperties", "Alignment")
            Layout.alignment: Qt.AlignTop
            Layout.fillWidth: true
            enabled: page.available && !page.pending
            ButtonGroup { id: alignments }

            ColumnLayout {
                spacing: 0

                RadioButton {
                    id: automaticOption
                    objectName: "tableLayoutAutomatic"
                    text: qsTranslate("LibreOfficeClassicTableProperties", "Automatic")
                    ButtonGroup.group: alignments
                }
                RadioButton {
                    id: leftOption
                    objectName: "tableLayoutLeft"
                    enabled: page.fixedAlignmentAvailable
                    text: qsTranslate("LibreOfficeClassicTableProperties", "Left")
                    Accessible.name: text
                    ButtonGroup.group: alignments
                    onClicked: page.restoreNativeWidth()
                }
                RadioButton {
                    enabled: false
                    text: qsTranslate("LibreOfficeClassicTableProperties", "From left")
                    ButtonGroup.group: alignments
                }
                RadioButton {
                    id: rightOption
                    objectName: "tableLayoutRight"
                    enabled: page.fixedAlignmentAvailable
                    text: qsTranslate("LibreOfficeClassicTableProperties", "Right")
                    Accessible.name: text
                    ButtonGroup.group: alignments
                    onClicked: page.restoreNativeWidth()
                }
                RadioButton {
                    id: centerOption
                    objectName: "tableLayoutCenter"
                    text: qsTranslate("LibreOfficeClassicTableProperties", "Center")
                    ButtonGroup.group: alignments
                }
                RadioButton {
                    enabled: false
                    text: qsTranslate("LibreOfficeClassicTableProperties", "Manual")
                    ButtonGroup.group: alignments
                }
            }
        }
    }
}
