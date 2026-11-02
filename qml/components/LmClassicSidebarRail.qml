import QtQuick
import QtQuick.Controls
import "../ClassicSidebar.js" as SidebarData

Rectangle {
    id: root
    objectName: "classicSidebarRail"
    // Writer's TabBar derives its preferred width from the vertical toolbar
    // plus the 2 px border on both sides in tabbarcontents.ui.  Keep the
    // Classic strip content-sized instead of reserving the old fixed 60 px.
    implicitWidth: buttonSize + 4
    color: LmTheme.surface
    border.color: LmTheme.border

    property int currentDeck: 0
    property bool expanded: false
    signal deckRequested(int deck)
    signal collapseRequested()

    readonly property int buttonSize: LmTheme.density === 2 ? 52
                                                            : LmTheme.density === 1 ? 40 : 34

    Accessible.name: qsTranslate("LibreOfficeSidebar", "Sidebar")
    Accessible.role: Accessible.ToolBar

    function panelDeck(identifier) {
        switch (identifier) {
        case "PropertyDeck": return 0
        case "StyleListDeck": return 1
        case "NavigatorDeck": return 3
        case "CommentsDeck": return 4
        case "SwManageChangesDeck": return 5
        default: return -1
        }
    }

    function deckAvailable(identifier) {
        return panelDeck(identifier) >= 0
    }

    //: LibreOffice-originated Sidebar.xcu deck titles; temporary catalogue
    //: compatibility pending authoritative upstream-localized metadata.
    function deckTitle(identifier) {
        switch (identifier) {
        case "PropertyDeck": return qsTranslate("LibreOfficeSidebar", "Properties")
        case "StyleListDeck": return qsTranslate("LibreOfficeSidebar", "Styles")
        case "GalleryDeck": return qsTranslate("LibreOfficeSidebar", "Gallery")
        case "NavigatorDeck": return qsTranslate("LibreOfficeSidebar", "Navigator")
        case "WriterPageDeck": return qsTranslate("LibreOfficeSidebar", "Page")
        case "InspectorDeck": return qsTranslate("LibreOfficeSidebar", "Style Inspector")
        case "SwManageChangesDeck": return qsTranslate("LibreOfficeSidebar", "Manage Changes")
        case "CommentsDeck": return qsTranslate("LibreOfficeSidebar", "Comments")
        case "A11yCheckDeck": return qsTranslate("LibreOfficeSidebar", "Accessibility Check")
        case "FindDeck": return qsTranslate("LibreOfficeSidebar", "Find")
        }
        return ""
    }

    function focusCurrentDeckButton() {
        for (let index = 0; index < deckRepeater.count; ++index) {
            const button = deckRepeater.itemAt(index)
            if (button && button.panelDeck === root.currentDeck) {
                button.forceActiveFocus()
                return true
            }
        }
        return false
    }

    component RailButton: Button {
        id: button
        required property string iconName
        width: root.buttonSize
        height: root.buttonSize
        padding: 6
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus
        icon.source: Qt.resolvedUrl("../assets/classic/colibre/"
                                    + (LmTheme.effectiveDark ? "dark/" : "light/")
                                    + iconName + ".svg")
        icon.width: LmTheme.iconSize
        icon.height: LmTheme.iconSize
        Accessible.name: text
        Accessible.role: Accessible.Button
        background: Rectangle {
            color: button.checked || button.down ? LmTheme.selected
                  : button.hovered ? LmTheme.elevated : "transparent"
            border.color: button.activeFocus ? LmTheme.accent : "transparent"
            border.width: button.activeFocus ? LmTheme.focusWidth : 1
            radius: LmTheme.radius
        }
        contentItem: Image {
            objectName: "sidebarIcon"
            source: button.icon.source
            width: button.icon.width
            height: button.icon.height
            sourceSize.width: Math.ceil(width * Screen.devicePixelRatio)
            sourceSize.height: Math.ceil(height * Screen.devicePixelRatio)
            fillMode: Image.PreserveAspectFit
            opacity: button.enabled ? 1 : 0.4
        }
        ToolTip.visible: hovered
        ToolTip.text: Accessible.description
    }

    Column {
        anchors.top: parent.top
        anchors.topMargin: 3
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 0

        RailButton {
            objectName: "classicSidebarRail-Menu"
            iconName: SidebarData.menuIcon
            text: qsTranslate("LibreOfficeSidebar", "Sidebar settings")
            enabled: false
            Accessible.description: qsTr("Sidebar settings — not implemented")
        }

        Repeater {
            id: deckRepeater
            model: SidebarData.decks
            delegate: RailButton {
                required property var modelData
                readonly property int panelDeck: root.panelDeck(modelData.id)
                objectName: "classicSidebarRail-" + modelData.id
                iconName: modelData.icon
                text: root.deckTitle(modelData.id)
                enabled: root.deckAvailable(modelData.id)
                checkable: enabled
                checked: root.expanded && panelDeck === root.currentDeck
                Accessible.description: enabled
                    ? qsTr("Open %1 sidebar deck").arg(text)
                    : qsTr("%1 sidebar deck — not implemented").arg(text)
                onClicked: {
                    if (root.expanded && panelDeck === root.currentDeck)
                        root.collapseRequested()
                    else
                        root.deckRequested(panelDeck)
                }
                Keys.onEscapePressed: event => {
                    const wasExpanded = root.expanded
                    if (wasExpanded) root.collapseRequested()
                    event.accepted = wasExpanded
                }
            }
        }
    }
}
