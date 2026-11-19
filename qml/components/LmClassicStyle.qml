import QtQuick

QtObject {
    id: root
    property string requested: "auto"
    property string desktopHint: "qt-generic"
    property bool desktopPresentation: false
    property bool useApplicationMenuFont: false

    // Unqualified Windows/macOS identities, unknown requests and missing
    // platform evidence all resolve to a functional Qt Generic presentation.
    readonly property string requestedIdentity: requested === "auto" ? desktopHint : requested
    readonly property string effectiveIdentity: requestedIdentity === "breeze"
        || requestedIdentity === "adwaita" ? requestedIdentity : "qt-generic"
    readonly property bool breeze: desktopPresentation && effectiveIdentity === "breeze"
    readonly property bool adwaita: desktopPresentation && effectiveIdentity === "adwaita"
    readonly property bool useAdwaitaColors: adwaita && !LmTheme.highContrast
    readonly property bool useBreezeLightColors: breeze && !LmTheme.highContrast
        && !LmTheme.effectiveDark && desktopHint !== "breeze"
    readonly property bool usesSystemPalette: desktopPresentation && !adwaita && !useBreezeLightColors
        && !LmTheme.highContrast
        && (LmTheme.systemPalette.window.hslLightness < 0.5) === LmTheme.effectiveDark
        && readableFace(LmTheme.systemPalette.window) && readableFace(LmTheme.systemPalette.base)
        && contrast(LmTheme.systemPalette.buttonText, LmTheme.systemPalette.base) >= 4.5

    readonly property color frame: useAdwaitaColors ? (LmTheme.effectiveDark ? "#353535" : "#f6f5f4")
        : useBreezeLightColors ? "#eff0f1" : usesSystemPalette ? LmTheme.systemPalette.window : LmTheme.surface
    readonly property color workspace: useAdwaitaColors ? frame
        : useBreezeLightColors ? "#c4c8cc"
        : usesSystemPalette && LmTheme.systemPalette.mid.a === 1 ? LmTheme.systemPalette.mid : LmTheme.background
    readonly property color field: useAdwaitaColors ? (LmTheme.effectiveDark ? "#2d2d2d" : "#ffffff")
        : useBreezeLightColors ? "#ffffff" : usesSystemPalette ? LmTheme.systemPalette.base : LmTheme.surface
    readonly property color fieldBorder: useAdwaitaColors ? (LmTheme.effectiveDark ? "#777776" : "#cdc7c2")
        : useBreezeLightColors ? "#c4c8cc" : usesSystemPalette ? LmTheme.systemPalette.mid : LmTheme.border
    readonly property color fieldArrow: useAdwaitaColors
        ? (LmTheme.effectiveDark ? "#eeeeec" : "#2e3436")
        : useBreezeLightColors ? "#232629" : usesSystemPalette ? LmTheme.systemPalette.buttonText : LmTheme.muted
    readonly property bool separatedFieldArrow: useAdwaitaColors || useBreezeLightColors || usesSystemPalette

    readonly property color menuSurface: useAdwaitaColors ? field : LmTheme.surface
    // The native Adwaita Light blue needs a deeper tone for 4.5:1 white labels.
    readonly property color menuHighlight: LmTheme.highContrast ? LmTheme.accent
        : useAdwaitaColors ? (LmTheme.effectiveDark ? "#15539e" : "#1b6acb") : "#2f78ca"
    readonly property color menuHighlightedText: LmTheme.highContrast ? LmTheme.onAccent : "#ffffff"
    readonly property color controlHover: useAdwaitaColors
        ? (LmTheme.effectiveDark ? "#373737" : "#f8f8f7") : LmTheme.elevated
    readonly property color controlPressed: useAdwaitaColors
        ? (LmTheme.effectiveDark ? "#1e1e1e" : "#d6d1cd") : LmTheme.selected
    readonly property color controlChecked: controlPressed
    readonly property color controlFocus: useAdwaitaColors
        ? (LmTheme.effectiveDark ? "#78aeef" : "#1b6acb") : LmTheme.accent
    readonly property color controlBorder: useAdwaitaColors ? fieldBorder : LmTheme.border
    readonly property int controlRadius: LmTheme.highContrast ? 0 : useAdwaitaColors ? 5 : LmTheme.radius
    readonly property color scrollbarThumb: LmTheme.effectiveDark ? "#a4a4a3" : "#7e8182"
    readonly property color scrollbarPressed: "#1b6acb"

    readonly property font menuFont: useApplicationMenuFont ? Application.font
        : Qt.font({ pixelSize: LmTheme.bodySize })
    readonly property FontMetrics menuMetrics: FontMetrics { font: root.menuFont }
    // The application density contract sets the target floor. Only the
    // qualified desktop packs substitute native Compact field/band metrics.
    readonly property int bandPadding: LmTheme.density === 0 ? 2 : 8
    readonly property bool compactFields: LmTheme.density === 0 && (breeze || adwaita)
    readonly property int menubarControlHeight: useApplicationMenuFont
        ? Math.max(LmTheme.controlHeight, Math.ceil(menuMetrics.height + LmTheme.spacing))
        : LmTheme.controlHeight
    readonly property int toolbarControlHeight: compactFields
        ? adwaita ? Math.max(34, Math.round(menuMetrics.height) + 12)
                  : Math.max(32, Math.round(menuMetrics.height) + 12)
        : LmTheme.controlHeight
    readonly property int toolbarBandHeight: toolbarControlHeight
        + (compactFields ? (adwaita ? 5 : 4) : bandPadding)

    function selectorWidth(minimum, characters) {
        if (!compactFields)
            return minimum
        return Math.max(minimum, Math.ceil(menuMetrics.averageCharacterWidth * characters)
                        + 2 * LmTheme.controlPadding + 16)
    }

    function luminance(face) {
        const linear = channel => channel <= 0.04045 ? channel / 12.92
            : Math.pow((channel + 0.055) / 1.055, 2.4)
        return 0.2126 * linear(face.r) + 0.7152 * linear(face.g) + 0.0722 * linear(face.b)
    }

    function contrast(first, second) {
        const a = luminance(first)
        const b = luminance(second)
        return (Math.max(a, b) + 0.05) / (Math.min(a, b) + 0.05)
    }

    function readableFace(face) {
        return face.a === 1 && contrast(LmTheme.text, face) >= 4.5
            && contrast(LmTheme.muted, face) >= 4.5
    }
}
