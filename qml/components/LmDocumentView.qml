import QtQuick
import Lm.Native
ModernDocumentView {
    selectionColor: Qt.rgba(LmTheme.accent.r, LmTheme.accent.g, LmTheme.accent.b, 0.28)
    caretColor: LmTheme.accent
    property string accessibleParagraphLabel: qsTr("Focused paragraph")
    property string accessibleLabel: qsTr("Writer document")
    property string accessibleDescription: qsTr("LibreOffice document canvas")
    Accessible.role: Accessible.EditableText
    Accessible.name: accessibleLabel
    Accessible.description: accessibleDescription
}
