pragma Singleton
import QtQuick
QtObject {
    id: root
    property int skin: 0 // 0 LO Modern, 1 Material 3 semantic skin
    property bool dark: false // retained writable API for the architecture suite
    property int colorMode: 0 // 0 light/manual, 1 dark, 2 follow system
    property bool highContrast: false
    property int density: 0 // 0 compact, 1 standard, 2 touch
    property string language: "en"
    property SystemPalette systemPalette: SystemPalette { colorGroup: SystemPalette.Active }
    readonly property bool effectiveDark: colorMode === 2 ? systemPalette.window.hslLightness < 0.5 : dark
    onColorModeChanged: if (colorMode !== 2) dark = colorMode === 1
    readonly property int controlHeight: density === 0 ? 30 : density === 1 ? 36 : 48
    readonly property int rowHeight: density === 0 ? 28 : density === 1 ? 34 : 48
    readonly property int spacing: density === 0 ? 6 : 10
    readonly property int pageMargin: density === 0 ? 12 : 16
    readonly property int controlPadding: density === 0 ? 8 : 12
    readonly property int radius: highContrast ? 0 : skin === 0 ? 5 : 14
    readonly property int panelWidth: 260
    readonly property int iconSize: density === 2 ? 22 : 18
    readonly property int bodySize: 14
    readonly property int smallSize: 12
    readonly property int headingSize: 20
    readonly property int focusWidth: highContrast ? 3 : 2
    readonly property int motionDuration: highContrast ? 0 : 120
    readonly property color background: highContrast ? (effectiveDark ? "#000000" : "#ffffff") : effectiveDark ? "#161a20" : "#eef1f5"
    readonly property color surface: highContrast ? background : effectiveDark ? "#222832" : "#ffffff"
    readonly property color elevated: highContrast ? background : effectiveDark ? "#2a3340" : skin === 0 ? "#f5f7fa" : "#edf0ff"
    readonly property color text: highContrast ? (effectiveDark ? "#ffffff" : "#000000") : effectiveDark ? "#e8edf4" : "#243044"
    readonly property color muted: highContrast ? text : effectiveDark ? "#aebacc" : "#56647a"
    readonly property color border: highContrast ? text : effectiveDark ? "#6a7689" : "#7c899c"
    readonly property color accent: highContrast ? (effectiveDark ? "#ffff00" : "#000099") : skin === 0 ? (effectiveDark ? "#8dcbb0" : "#246c50") : (effectiveDark ? "#bbc3ff" : "#505da4")
    readonly property color selected: highContrast ? (effectiveDark ? "#242400" : "#e6e6ff") : effectiveDark ? "#3c4d61" : skin === 0 ? "#dcefe5" : "#dfe3ff"
    readonly property color error: highContrast ? text : effectiveDark ? "#ffb4ab" : "#a32c28"
    readonly property color warning: highContrast ? text : effectiveDark ? "#ffd994" : "#775000"
    readonly property color success: highContrast ? text : effectiveDark ? "#8dcbb0" : "#246c50"
    readonly property color onAccent: effectiveDark ? "#17201b" : "#ffffff"
    // Legacy compatibility only. New application-owned UI strings use qsTr()
    // and the embedded Qt translation catalogue.
    function tr(english: string, chinese: string): string { return language === "zh" ? chinese : english }
    function commandLabel(command: QtObject): string {
        if (!command) return ""
        if (language !== "zh") return command.label
        const labels = { "writer.superscript": "上标", "writer.subscript": "下标", "writer.strikeout": "删除线", "writer.clearDirectFormatting": "清除直接格式", "writer.bold": "加粗", "writer.italic": "斜体", "writer.underline": "下划线", "edit.undo": "撤销", "edit.redo": "重做", "file.save": "保存", "writer.alignLeft": "左对齐", "writer.alignCenter": "居中", "writer.alignRight": "右对齐", "writer.heading1": "标题 1", "edit.selectAll": "全选", "edit.copy": "复制", "edit.cut": "剪切", "edit.paste": "粘贴", "edit.pasteUnformatted": "粘贴为无格式文本" }
        if (command.id === "file.saveAs") return "另存为…"
        if (command.id === "file.exportPdf") return "直接导出为 PDF"
        return labels[command.id] || command.label
    }
    function glyph(id: string): string {
        switch (id) {
        case "superscript": return "x²"; case "subscript": return "x₂"; case "strikeout": return "S̶"; case "clear-format": return "A⌫"; case "bold": return "B"; case "italic": return "I"; case "underline": return "U";
        case "undo": return "↶"; case "redo": return "↷"; case "save": return "↓"; case "pdf": return "PDF";
        case "align-left": return "≡‹"; case "align-center": return "≡"; case "align-right": return "›≡"; case "align-justify": return "☰";
        case "style": return "H₁"; case "copy": return tr("Copy", "复制"); case "cut": return tr("Cut", "剪切"); case "paste": return tr("Paste", "粘贴");
        default: return "•";
        }
    }
}
