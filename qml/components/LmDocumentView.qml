import QtQuick
import Lm.Native
ModernDocumentView {
    selectionColor: Qt.rgba(LmTheme.accent.r, LmTheme.accent.g, LmTheme.accent.b, 0.28)
    caretColor: LmTheme.accent
    property string accessibleParagraphLabel: LmTheme.tr("Focused paragraph", "当前段落")
    property string accessibleLabel: LmTheme.tr("Writer document", "Writer 文档")
    property string accessibleDescription: LmTheme.tr("LibreOffice document canvas", "LibreOffice 文档画布")
    Accessible.role: Accessible.EditableText
    Accessible.name: accessibleLabel
    Accessible.description: accessibleDescription
}
