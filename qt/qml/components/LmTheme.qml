pragma Singleton
import QtQuick
QtObject {
    property int skin: 0
    property bool dark: false
    property int density: 0
    readonly property int controlHeight: density === 0 ? 30 : density === 1 ? 36 : 48
    readonly property int rowHeight: density === 0 ? 28 : density === 1 ? 34 : 48
    readonly property int spacing: density === 0 ? 6 : 10
    readonly property int radius: skin === 0 ? 5 : 14
    readonly property color background: dark ? "#161a20" : "#eef1f5"
    readonly property color surface: dark ? "#222832" : "#ffffff"
    readonly property color elevated: dark ? "#2a3340" : skin === 0 ? "#f5f7fa" : "#edf0ff"
    readonly property color text: dark ? "#e8edf4" : "#243044"
    readonly property color muted: dark ? "#aebacc" : "#627189"
    readonly property color border: dark ? "#3c4655" : "#d6dde8"
    readonly property color accent: skin === 0 ? (dark ? "#8dcbb0" : "#246c50") : (dark ? "#bbc3ff" : "#505da4")
    readonly property color selected: dark ? "#3c4d61" : skin === 0 ? "#dcefe5" : "#dfe3ff"
    function glyph(id: string): string {
        switch (id) {
        case "bold": return "B"; case "italic": return "I"; case "underline": return "U";
        case "undo": return "↶"; case "redo": return "↷"; case "save": return "↓";
        case "align-left": return "≡‹"; case "align-center": return "≡"; case "align-right": return "›≡";
        case "style": return "H₁"; case "copy": return "Copy"; case "cut": return "Cut"; case "paste": return "Paste";
        default: return "•";
        }
    }
}
