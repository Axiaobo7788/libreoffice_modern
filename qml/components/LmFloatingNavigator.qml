import QtQuick

LmApplicationWindow {
    id: root
    objectName: "classicFloatingNavigator"
    required property var session
    property bool available: false
    property Item returnFocus: null
    property bool contentsFocusPending: false
    readonly property double documentEpoch: session.documentEpoch

    signal commentNavigationActivated()

    title: qsTranslate("LibreOfficeNavigator", "Navigator")
    flags: Qt.Tool
    modality: Qt.NonModal
    width: 234
    height: 416
    minimumWidth: 220
    minimumHeight: 260

    Shortcut {
        sequences: ["Escape"]
        context: Qt.WindowShortcut
        autoRepeat: false
        enabled: root.visible
        onActivated: root.close()
    }

    function toggle(previousFocus) {
        if (!available)
            return
        if (visible) {
            close()
            return
        }
        returnFocus = previousFocus
        contentsFocusPending = true
        show()
        Qt.callLater(focusContentsWhenActive)
    }

    function focusContentsWhenActive() {
        if (!visible || !active || !contentsFocusPending)
            return
        contentsFocusPending = false
        navigator.focusContents()
    }

    function dismissForContextChange() {
        returnFocus = null
        contentsFocusPending = false
        hide()
    }

    onActiveChanged: if (active) focusContentsWhenActive()
    onAvailableChanged: if (!available && visible) dismissForContextChange()
    onDocumentEpochChanged: if (visible) dismissForContextChange()
    onClosing: {
        const previous = returnFocus
        returnFocus = null
        contentsFocusPending = false
        if (active && previous)
            Qt.callLater(function() {
                if (previous && previous.visible && previous.enabled) {
                    if (root.transientParent)
                        root.transientParent.requestActivate()
                    previous.forceActiveFocus(Qt.ShortcutFocusReason)
                }
            })
    }

    LmNavigator {
        id: navigator
        anchors.fill: parent
        session: root.session
        headerVisible: false
        onEscapeRequested: root.close()
        onCommentActivated: root.commentNavigationActivated()
    }
}
