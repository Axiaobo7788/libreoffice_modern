import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../ClassicSidebar.js" as SidebarData
import "../ClassicIcons.js" as Icons
Rectangle {
    id: root
    objectName: "classicSidebar"
    property int deck: 0
    property string styleFamily: "Paragraph"
    property bool resizeEnabled: false
    property bool paragraphLineSpacingAvailable: false
    property bool paragraphLineSpacingMenuOpen: false
    readonly property int contentMargin: 12
    readonly property bool compactDesktopStyles: resizeEnabled && deck === 1
        && LmTheme.skin === 0 && LmTheme.density === 0
    readonly property int resizeMinimumWidth: compactDesktopStyles && stylesToolbar.implicitWidth > 0
        ? Math.ceil(stylesToolbar.implicitWidth + 2 * contentMargin)
        : LmTheme.panelWidth
    signal widthRequested(real requestedWidth)
    signal collapseRequested()
    signal navigatorCommentActivated(string commentId)
    signal commentNavigationRequested(string commentId)
    signal commentDeletionRequested(string commentId)
    signal redlineNavigationRequested(string redlineId)
    signal redlineDecisionRequested(string redlineId, bool accept)
    signal redlineBulkDecisionRequested(bool accept)
    signal paragraphStyleApplicationRequested(string styleName)
    signal characterStyleApplicationRequested(string styleName)
    signal paragraphStyleCreationRequested()
    signal paragraphStyleDeletionRequested(string styleName)
    signal formattingCompleted()
    signal paragraphLineSpacingRequested(Item anchor, bool returnToDocument)
    color: LmTheme.surface; border.color: LmTheme.border

    // LibreOffice 25.8.3.2 Sidebar.xcu deck titles. The numeric values are
    // the bounded Qt panel identities, not UNO command or protocol values.
    function deckTitle() {
        switch (root.deck) {
        case 0: return qsTranslate("LibreOfficeSidebar", "Properties")
        case 1: return qsTranslate("LibreOfficeSidebar", "Styles")
        case 3: return qsTranslate("LibreOfficeSidebar", "Navigator")
        case 4: return qsTranslate("LibreOfficeSidebar", "Comments")
        case 5: return qsTranslate("LibreOfficeSidebar", "Manage Changes")
        }
        return ""
    }

    // LibreOffice Writer style-family names. The model identities and family
    // IDs remain machine values; only these visible labels are translated.
    function styleFamilyTitle(identifier) {
        switch (identifier) {
        case "Paragraph": return qsTr("Paragraph Styles")
        case "Character": return qsTr("Character Styles")
        case "Frame": return qsTr("Frame Styles")
        case "Page": return qsTr("Page Styles")
        case "List": return qsTr("List Styles")
        case "Table": return qsTr("Table Styles")
        }
        return ""
    }

    function applyStyle(styleName) {
        if (root.styleFamily === "Character")
            root.characterStyleApplicationRequested(styleName)
        else
            root.paragraphStyleApplicationRequested(styleName)
    }

    function focusHeader() {
        if (visible)
            closeDeckButton.forceActiveFocus(Qt.ShortcutFocusReason)
    }

    function focusStyles() {
        if (!paragraphStyleList.visible)
            return
        const index = paragraphStyleList.currentParagraphIndex
        if (index >= 0 && index < paragraphStyleList.count)
            paragraphStyleList.currentIndex = index
        paragraphStyleList.forceActiveFocus(Qt.ShortcutFocusReason)
    }

    component PropertySectionHeader: Rectangle {
        id: section
        required property string title
        property string commandId: ""
        readonly property QtObject optionsCommand: commandId.length
            ? commandRegistry.get(commandId) : null
        Layout.fillWidth: true
        implicitHeight: 28
        color: LmTheme.elevated
        border.color: LmTheme.border
        Accessible.name: title
        Accessible.role: Accessible.StaticText
        Text {
            anchors.fill: parent
            anchors.leftMargin: LmTheme.spacing
            anchors.rightMargin: LmTheme.spacing + (optionsButton.visible ? optionsButton.width : 0)
            text: parent.title
            color: LmTheme.text
            font.pixelSize: LmTheme.smallSize
            font.bold: true
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        LmButton {
            id: optionsButton
            objectName: "classicSidebar-moreOptions-" + section.commandId
            visible: section.optionsCommand !== null && propertiesDeck.classicStylePanel
            enabled: section.optionsCommand?.enabled ?? false
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            width: parent.height
            height: parent.height
            padding: 0
            flatWhenIdle: true
            icon.source: Qt.resolvedUrl("../assets/classic/colibre/"
                                        + (LmTheme.effectiveDark ? "dark/" : "light/")
                                        + SidebarData.panelOptionsIcon + ".png")
            icon.width: 11
            icon.height: 11
            Accessible.name: qsTranslate("LibreOfficeSidebar", "More Options")
            Accessible.description: section.title
            ToolTip.visible: hovered
            ToolTip.text: Accessible.name
            onClicked: commandRegistry.trigger(section.commandId)
        }
    }

    component PropertyCommandButton: LmButton {
        required property string commandId
        required property string uno
        property bool returnToWriter: true
        readonly property QtObject command: commandRegistry.get(commandId)
        readonly property string iconSource: icon.source.toString()
        readonly property string iconName: Icons.formatting[uno] || Icons.standard[uno]
        objectName: "classicSidebar-" + commandId
        Layout.preferredWidth: LmTheme.controlHeight
        flatWhenIdle: true
        checkable: command.checkable
        checked: command.checked
        enabled: command.enabled
        icon.source: Qt.resolvedUrl("../assets/classic/colibre/"
                                    + (LmTheme.effectiveDark ? "dark/" : "light/")
                                    + iconName + ".svg")
        icon.width: LmTheme.iconSize
        icon.height: LmTheme.iconSize
        Accessible.name: qsTranslate("CommandLabels", command.label)
        Accessible.checkable: command.checkable
        Accessible.checked: checked
        ToolTip.visible: hovered
        ToolTip.text: Accessible.name
        onClicked: {
            if (commandRegistry.trigger(commandId) && returnToWriter)
                root.formattingCompleted()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        Rectangle {
            id: titleBar
            objectName: "classicSidebarTitleBar"
            Layout.fillWidth: true
            Layout.minimumHeight: LmTheme.controlHeight
            Layout.preferredHeight: LmTheme.controlHeight
            Layout.maximumHeight: LmTheme.controlHeight
            color: LmTheme.elevated
            border.color: LmTheme.border
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: LmTheme.spacing
                spacing: 4
                Text {
                    id: deckTitleLabel
                    objectName: "classicSidebarDeckTitle"
                    Layout.fillWidth: true
                    text: root.deckTitle()
                    color: LmTheme.text
                    font.pixelSize: LmTheme.bodySize
                    font.bold: true
                    elide: Text.ElideRight
                    Accessible.name: text
                    Accessible.role: Accessible.StaticText
                }
                LmButton {
                    id: closeDeckButton
                    objectName: "classicSidebarClose"
                    implicitWidth: LmTheme.controlHeight
                    implicitHeight: LmTheme.controlHeight
                    text: "×"
                    Accessible.name: qsTranslate("LibreOfficeSidebar", "Close Sidebar Deck")
                    ToolTip.visible: hovered
                    ToolTip.text: Accessible.name
                    onClicked: root.collapseRequested()
                }
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.margins: root.contentMargin
            spacing: LmTheme.spacing
        Flickable {
            id: propertiesViewport
            objectName: "classicPropertiesViewport"
            visible: root.deck === 0
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: width
            contentHeight: propertiesDeck.implicitHeight
            flickableDirection: Flickable.VerticalFlick
            boundsBehavior: Flickable.StopAtBounds
            interactive: contentHeight > height
            ScrollBar.vertical: ScrollBar {
                id: propertiesScrollBar
                objectName: "classicPropertiesScrollBar"
                policy: ScrollBar.AsNeeded
                active: propertiesViewport.interactive
                Accessible.name: qsTranslate("Main", "Vertical Scroll Bar")
            }
            Connections {
                target: propertiesViewport.Window.window
                enabled: propertiesViewport.visible
                function onActiveFocusItemChanged() {
                    const focus = target.activeFocusItem
                    for (let item = focus; item; item = item.parent) {
                        if (item !== propertiesDeck)
                            continue
                        const top = focus.mapToItem(propertiesDeck, 0, 0).y
                        const end = top + focus.height
                        if (top < propertiesViewport.contentY)
                            propertiesViewport.contentY = Math.max(0, top)
                        else if (end > propertiesViewport.contentY + propertiesViewport.height)
                            propertiesViewport.contentY = Math.min(end, propertiesViewport.contentHeight)
                                - propertiesViewport.height
                        break
                    }
                }
            }
            ColumnLayout {
                id: propertiesDeck
                readonly property bool classicStylePanel: root.resizeEnabled && LmTheme.skin === 0
                width: propertiesViewport.width - (propertiesViewport.contentHeight > propertiesViewport.height
                                                       ? propertiesScrollBar.width : 0)
                spacing: 4
                // Sidebar.xcu puts the Style panel before Character. Its toolbar
                // order follows the pinned svx sidebarstylespanel.ui.
                PropertySectionHeader {
                    objectName: "classicSidebarStyleHeader"
                    visible: propertiesDeck.classicStylePanel
                    title: qsTranslate("LibreOfficeSidebar", "Style")
                }
                RowLayout {
                    objectName: "classicSidebarStyleControls"
                    visible: propertiesDeck.classicStylePanel
                    Layout.fillWidth: true
                    spacing: 2
                    LmFontSelector {
                        objectName: "classicSidebarParagraphStyle"
                        objectNamePrefix: "classicSidebar-"
                        Layout.fillWidth: true
                        Layout.minimumWidth: 70
                        paragraphStyle: true
                        command: commandRegistry.get("writer.paragraphStyle")
                        onCompleted: root.formattingCompleted()
                    }
                    PropertyCommandButton { commandId: "writer.formatPaintbrush"; uno: ".uno:FormatPaintbrush" }
                    PropertyCommandButton { commandId: "writer.updateParagraphStyle"; uno: ".uno:StyleUpdateByExample" }
                    PropertyCommandButton {
                        commandId: "writer.createParagraphStyle"
                        uno: ".uno:StyleNewByExample"
                        returnToWriter: false
                    }
                }
                PropertySectionHeader {
                    objectName: "classicSidebarCharacterHeader"
                    commandId: "writer.characterDialog"
                    //: LibreOffice-originated Sidebar panel title; temporary
                    //: compatibility translation pending upstream-localized metadata.
                    title: qsTranslate("LibreOfficeSidebar", "Character")
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    LmFontSelector {
                        objectName: "classicSidebarFontFamily"
                        objectNamePrefix: "classicSidebar-"
                        Layout.fillWidth: true
                        Layout.minimumWidth: 100
                        command: commandRegistry.get("writer.fontName")
                        onCompleted: root.formattingCompleted()
                    }
                    LmFontSelector {
                        objectName: "classicSidebarFontSize"
                        objectNamePrefix: "classicSidebar-"
                        Layout.minimumWidth: 64
                        Layout.preferredWidth: 68
                        Layout.maximumWidth: 76
                        pointSize: true
                        command: commandRegistry.get("writer.fontSize")
                        onCompleted: root.formattingCompleted()
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    PropertyCommandButton { commandId: "writer.bold"; uno: ".uno:Bold" }
                    PropertyCommandButton { commandId: "writer.italic"; uno: ".uno:Italic" }
                    PropertyCommandButton { commandId: "writer.underline"; uno: ".uno:Underline" }
                    PropertyCommandButton { commandId: "writer.strikeout"; uno: ".uno:Strikeout" }
                    Item { Layout.fillWidth: true }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    LmClassicColorPicker {
                        objectName: "classicSidebar-writer.fontColor"
                        objectNamePrefix: "classicSidebar-"
                        entry: ({ label: qsTranslate("CommandLabels", "Font Color") })
                        command: commandRegistry.get("writer.fontColor")
                        onCompleted: root.formattingCompleted()
                    }
                    Item { Layout.fillWidth: true }
                    PropertyCommandButton { commandId: "writer.superscript"; uno: ".uno:SuperScript" }
                    PropertyCommandButton { commandId: "writer.subscript"; uno: ".uno:SubScript" }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    PropertyCommandButton { commandId: "writer.clearDirectFormatting"; uno: ".uno:ResetAttributes" }
                    Item { Layout.fillWidth: true }
                    PropertyCommandButton { commandId: "writer.increaseFontSize"; uno: ".uno:Grow" }
                    PropertyCommandButton { commandId: "writer.decreaseFontSize"; uno: ".uno:Shrink" }
                }
                PropertySectionHeader {
                    objectName: "classicSidebarParagraphHeader"
                    commandId: "writer.paragraphDialog"
                    title: qsTranslate("LibreOfficeSidebar", "Paragraph")
                }
                GridLayout {
                    Layout.fillWidth: true
                    columns: LmTheme.density === 2 ? 4 : 6
                    columnSpacing: 2
                    rowSpacing: 2
                    PropertyCommandButton { commandId: "writer.alignLeft"; uno: ".uno:LeftPara" }
                    PropertyCommandButton { commandId: "writer.alignCenter"; uno: ".uno:CenterPara" }
                    PropertyCommandButton { commandId: "writer.alignRight"; uno: ".uno:RightPara" }
                    PropertyCommandButton { commandId: "writer.alignJustify"; uno: ".uno:JustifyPara" }
                    PropertyCommandButton { commandId: "writer.directionLtr"; uno: ".uno:ParaLeftToRight" }
                    PropertyCommandButton { commandId: "writer.directionRtl"; uno: ".uno:ParaRightToLeft" }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        objectName: "classicSidebarSpacingLabel"
                        Layout.fillWidth: true
                        text: qsTranslate("LibreOfficeSidebar", "Spacing")
                        color: LmTheme.text
                        font.pixelSize: LmTheme.smallSize
                        Accessible.name: text
                        Accessible.role: Accessible.StaticText
                    }
                    PropertyCommandButton { commandId: "writer.paragraphSpacingIncrease"; uno: ".uno:ParaspaceIncrease" }
                    PropertyCommandButton { commandId: "writer.paragraphSpacingDecrease"; uno: ".uno:ParaspaceDecrease" }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        objectName: "classicSidebarIndentLabel"
                        Layout.fillWidth: true
                        text: qsTranslate("LibreOfficeSidebar", "Indent")
                        color: LmTheme.text
                        font.pixelSize: LmTheme.smallSize
                        Accessible.name: text
                        Accessible.role: Accessible.StaticText
                    }
                    PropertyCommandButton { commandId: "writer.indentIncrease"; uno: ".uno:IncrementIndent" }
                    PropertyCommandButton { commandId: "writer.indentDecrease"; uno: ".uno:DecrementIndent" }
                }
                LmButton {
                    id: lineSpacing
                    objectName: "classicSidebarLineSpacing"
                    visible: propertiesDeck.classicStylePanel
                    enabled: root.paragraphLineSpacingAvailable
                    implicitWidth: LmTheme.controlHeight + 14
                    leftPadding: 0
                    rightPadding: 14
                    flatWhenIdle: true
                    focusPolicy: Qt.TabFocus
                    text: qsTranslate("LmParagraphIndentDialog", "Line Spacing")
                    icon.source: Qt.resolvedUrl("../assets/classic/colibre/"
                                                + (LmTheme.effectiveDark ? "dark/" : "light/")
                                                + Icons.formatting[".uno:LineSpacing"] + ".svg")
                    icon.width: LmTheme.iconSize
                    icon.height: LmTheme.iconSize
                    ToolTip.visible: hovered && !root.paragraphLineSpacingMenuOpen
                    ToolTip.text: text
                    Text {
                        anchors.right: parent.right
                        anchors.rightMargin: 4
                        anchors.verticalCenter: parent.verticalCenter
                        text: "▾"
                        color: parent.enabled ? LmTheme.text : LmTheme.muted
                        Accessible.ignored: true
                    }
                    Keys.onPressed: event => {
                        if (event.modifiers !== Qt.NoModifier ||
                                (event.key !== Qt.Key_Return && event.key !== Qt.Key_Enter && event.key !== Qt.Key_Space))
                            return
                        event.accepted = true
                        if (!event.isAutoRepeat)
                            root.paragraphLineSpacingRequested(lineSpacing, false)
                    }
                    onClicked: root.paragraphLineSpacingRequested(lineSpacing, true)
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    PropertyCommandButton { commandId: "writer.bullets"; uno: ".uno:DefaultBullet" }
                    PropertyCommandButton { commandId: "writer.numbering"; uno: ".uno:DefaultNumbering" }
                    Item { Layout.fillWidth: true }
                }
            }
        }
        ColumnLayout {
            visible: root.deck === 1
            Layout.fillWidth: true; Layout.fillHeight: true
            spacing: 4
            RowLayout {
                id: stylesToolbar
                Layout.fillWidth: true; spacing: 2
                Repeater {
                    model: SidebarData.styleFamilies
                    delegate: LmButton {
                        required property var modelData
                        readonly property bool implemented: modelData.id === "Paragraph"
                                                            || modelData.id === "Character"
                        readonly property string iconSource: icon.source.toString()
                        objectName: "classicStylesFamily-" + modelData.id
                        // Keep the compact icon targets square so the actions button fits before the rail.
                        Layout.preferredWidth: root.compactDesktopStyles
                            ? LmTheme.controlHeight : implicitWidth
                        flatWhenIdle: true
                        checkable: true
                        checked: root.styleFamily === modelData.id
                        enabled: implemented
                        icon.source: Qt.resolvedUrl("../assets/classic/colibre/"
                                                    + (LmTheme.effectiveDark ? "dark/" : "light/")
                                                    + modelData.icon + ".svg")
                        icon.width: LmTheme.iconSize
                        icon.height: LmTheme.iconSize
                        Accessible.name: implemented
                            ? root.styleFamilyTitle(modelData.id)
                            : qsTr("%1 — not implemented").arg(root.styleFamilyTitle(modelData.id))
                        Accessible.checkable: true
                        Accessible.checked: checked
                        ToolTip.visible: hovered; ToolTip.text: Accessible.name
                        onClicked: root.styleFamily = modelData.id
                    }
                }
                Item { Layout.fillWidth: true }
                LmButton {
                    id: stylesActions
                    objectName: "classicStylesActions"
                    flatWhenIdle: true
                    checked: stylesActionsMenu.visible
                    enabled: root.styleFamily === "Paragraph"
                             && documentSession.ready
                    // Colibre maps templatepanel.ui's sc05555 to StyleNewByExample.
                    icon.source: Qt.resolvedUrl("../assets/classic/colibre/"
                        + (LmTheme.effectiveDark ? "dark/" : "light/")
                        + Icons.formatting[".uno:StyleNewByExample"] + ".svg")
                    icon.width: LmTheme.iconSize
                    icon.height: LmTheme.iconSize
                    Accessible.name: qsTranslate("LibreOfficeSidebar", "Styles actions")
                    ToolTip.visible: hovered; ToolTip.text: Accessible.name
                    onClicked: {
                        const anchor = mapToItem(null, width, height)
                        stylesActionsMenu.popup(Qt.point(
                            Math.max(4, anchor.x - stylesActionsMenu.width), anchor.y))
                    }
                    onVisibleChanged: if (!visible) stylesActionsMenu.close()
                    Text {
                        anchors.right: parent.right
                        anchors.rightMargin: 1
                        anchors.verticalCenter: parent.verticalCenter
                        text: "▾"
                        font.pixelSize: LmTheme.smallSize
                        color: stylesActions.enabled ? LmTheme.text : LmTheme.muted
                        Accessible.ignored: true
                    }
                    Menu {
                        id: stylesActionsMenu
                        objectName: "classicStylesActionsMenu"
                        parent: Overlay.overlay
                        width: 240
                        palette.disabled.windowText: LmTheme.muted
                        onClosed: if (stylesActions.visible) stylesActions.forceActiveFocus()
                        MenuItem {
                            objectName: "classicStylesNewFromSelection"
                            text: qsTranslate("LibreOfficeSidebar", "New Style from Selection")
                            enabled: commandRegistry.get("writer.createParagraphStyle").enabled
                            onTriggered: Qt.callLater(root.paragraphStyleCreationRequested)
                        }
                        MenuItem {
                            objectName: "classicStylesUpdateSelected"
                            text: qsTranslate("LibreOfficeSidebar", "Update Selected Style")
                            enabled: commandRegistry.get("writer.updateParagraphStyle").enabled
                            onTriggered: {
                                if (commandRegistry.trigger("writer.updateParagraphStyle"))
                                    Qt.callLater(root.formattingCompleted)
                            }
                        }
                        MenuSeparator {}
                        MenuItem {
                            objectName: "classicStylesLoadTemplate"
                            text: qsTranslate("LibreOfficeSidebar", "Load Styles from Template")
                            Accessible.description: qsTr("Not implemented")
                            enabled: false
                        }
                    }
                }
            }
            Text {
                objectName: "classicStylesFamilyHeading"
                Layout.fillWidth: true
                text: qsTr("%1 · All Styles").arg(root.styleFamilyTitle(root.styleFamily))
                color: LmTheme.text; font.pixelSize: LmTheme.smallSize
            }
            Text {
                objectName: "classicStylesError"
                Layout.fillWidth: true
                visible: (root.styleFamily === "Paragraph"
                          ? (documentSession.paragraphStyleDeletionError ||
                             documentSession.styleCatalogueError)
                          : documentSession.characterStyleCatalogueError) !== ""
                text: root.styleFamily === "Paragraph"
                      ? (documentSession.paragraphStyleDeletionError ||
                         documentSession.styleCatalogueError)
                      : documentSession.characterStyleCatalogueError
                color: LmTheme.error; font.pixelSize: LmTheme.smallSize
                wrapMode: Text.WordWrap
            }
            ListView {
                id: paragraphStyleList
                objectName: "classicParagraphStyleList"
                Layout.fillWidth: true; Layout.fillHeight: true
                clip: true
                // Recycled paragraph rows can disappear from AT-SPI when the deck reopens.
                reuseItems: root.styleFamily !== "Paragraph"
                model: root.styleFamily === "Paragraph"
                       ? documentSession.paragraphStyles
                       : documentSession.characterStyles
                readonly property QtObject paragraphStyle: commandRegistry.get("writer.paragraphStyle")
                readonly property bool paragraphListVisible: visible && root.styleFamily === "Paragraph"
                readonly property string currentParagraphName: root.styleFamily === "Paragraph" &&
                    paragraphStyle.stateObserved && !paragraphStyle.indeterminate ? paragraphStyle.value : ""
                readonly property int currentParagraphIndex: currentParagraphName !== ""
                    ? documentSession.paragraphStyles.indexOf(currentParagraphName) : -1
                property bool revealPending: false
                property string revealedParagraph: ""
                readonly property bool canReveal: paragraphListVisible &&
                    currentParagraphIndex >= 0 && currentParagraphIndex < count && height > 0 &&
                    (revealPending || revealedParagraph === currentParagraphName)

                // The dock can relayout after it becomes visible. Keep the opening
                // row in view across that resize until the user scrolls or moves the caret.
                function revealCurrentParagraph() {
                    if (!canReveal)
                        return
                    revealedParagraph = currentParagraphName
                    revealPending = false
                    positionViewAtIndex(currentParagraphIndex, ListView.Contain)
                }
                onParagraphListVisibleChanged: {
                    revealedParagraph = ""
                    revealPending = paragraphListVisible
                }
                onCurrentParagraphNameChanged: revealedParagraph = ""
                onCanRevealChanged: if (canReveal) Qt.callLater(revealCurrentParagraph)
                onHeightChanged: if (canReveal) Qt.callLater(revealCurrentParagraph)
                Component.onCompleted: revealPending = paragraphListVisible
                onMovementStarted: {
                    revealPending = false
                    revealedParagraph = ""
                }

                Accessible.name: qsTr("Style List")
                delegate: ItemDelegate {
                    id: styleRow
                    required property string modelData
                    required property int index
                    width: ListView.view.width
                    objectName: (root.styleFamily === "Paragraph"
                                 ? "classicParagraphStyle-"
                                 : "classicCharacterStyle-") + index
                    text: modelData
                    enabled: documentSession.ready
                    focusPolicy: Qt.StrongFocus
                    highlighted: paragraphStyleList.currentParagraphName === modelData
                    Accessible.name: modelData
                    Accessible.selected: highlighted
                    Accessible.description: root.styleFamily === "Paragraph"
                        ? (highlighted
                           ? qsTr("Current paragraph style; double-click to apply")
                           : qsTr("Double-click to apply paragraph style"))
                        : qsTr("Double-click to apply character style")
                    onClicked: paragraphStyleList.currentIndex = index
                    Keys.onReturnPressed: event => {
                        const command = commandRegistry.get(
                                root.styleFamily === "Paragraph"
                                ? "writer.paragraphStyle"
                                : "writer.characterStyle")
                        if (!event.isAutoRepeat && command.enabled)
                            root.applyStyle(modelData)
                        event.accepted = true
                    }
                    Keys.onEnterPressed: event => {
                        const command = commandRegistry.get(
                                root.styleFamily === "Paragraph"
                                ? "writer.paragraphStyle"
                                : "writer.characterStyle")
                        if (!event.isAutoRepeat && command.enabled)
                            root.applyStyle(modelData)
                        event.accepted = true
                    }
                    Keys.onPressed: event => {
                        if (root.styleFamily === "Paragraph" &&
                                (event.key === Qt.Key_Menu ||
                                (event.key === Qt.Key_F10 &&
                                 (event.modifiers & Qt.ShiftModifier)))) {
                            paragraphStyleList.currentIndex = index
                            styleMenuLoader.active = true
                            styleMenuLoader.item.popup()
                            event.accepted = true
                        }
                    }
                    TapHandler {
                        acceptedButtons: Qt.LeftButton
                        onDoubleTapped: {
                            paragraphStyleList.currentIndex = styleRow.index
                            const command = commandRegistry.get(
                                    root.styleFamily === "Paragraph"
                                    ? "writer.paragraphStyle"
                                    : "writer.characterStyle")
                            if (command.enabled)
                                root.applyStyle(styleRow.modelData)
                        }
                    }
                    TapHandler {
                        acceptedButtons: Qt.RightButton
                        enabled: root.styleFamily === "Paragraph"
                        onTapped: {
                            paragraphStyleList.currentIndex = styleRow.index
                            styleRow.forceActiveFocus()
                            styleMenuLoader.active = true
                            styleMenuLoader.item.popup()
                        }
                    }
                    Loader {
                        id: styleMenuLoader
                        objectName: "classicParagraphStyleMenuLoader"
                        // List delegates can disappear while Qt is creating
                        // their deferred menu content. Only create it once the
                        // user asks for this row's context menu.
                        active: false
                        sourceComponent: Menu {
                            parent: styleRow
                            objectName: "classicParagraphStyleMenu-" + styleRow.index
                            MenuItem {
                                objectName: "classicParagraphStyleNew-" + styleRow.index
                                text: qsTr("New…")
                                Accessible.name: text
                                enabled: commandRegistry.get("writer.createParagraphStyle").enabled
                                onTriggered: root.paragraphStyleCreationRequested()
                            }
                            MenuItem {
                                objectName: "classicParagraphStyleEdit-" + styleRow.index
                                text: qsTr("Edit Style… — not implemented")
                                Accessible.name: text
                                enabled: false
                            }
                            MenuItem {
                                objectName: "classicParagraphStyleDelete-" + styleRow.index
                                text: qsTr("Delete…")
                                Accessible.name: text
                                enabled: documentSession.paragraphStyleDeletionAvailable
                                onTriggered: root.paragraphStyleDeletionRequested(styleRow.modelData)
                            }
                        }
                    }
                }
                ScrollBar.vertical: ScrollBar {}
            }
        }
        LmNavigator {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.deck === 3
            session: documentSession
            onCommentActivated: commentId => root.navigatorCommentActivated(commentId)
            onEscapeRequested: root.collapseRequested()
        }
        ColumnLayout {
            visible: root.deck === 4; Layout.fillWidth: true; Layout.fillHeight: true; spacing: LmTheme.spacing
            Text {
                objectName: "classicCommentsError"; Layout.fillWidth: true
                visible: documentSession.commentCatalogueError !== "" || documentSession.commentNavigationError !== "" || documentSession.commentDeletionError !== ""
                text: documentSession.commentDeletionError || documentSession.commentNavigationError || documentSession.commentCatalogueError
                color: LmTheme.error; font.pixelSize: LmTheme.smallSize; wrapMode: Text.WordWrap
            }
            Text {
                objectName: "classicCommentsEmpty"; Layout.fillWidth: true
                visible: documentSession.ready && documentSession.commentCatalogueError === "" && documentSession.comments.length === 0
                text: qsTr("No comments in this document.")
                color: LmTheme.muted; font.pixelSize: LmTheme.smallSize; wrapMode: Text.WordWrap
            }
            ListView {
                id: commentList; objectName: "classicCommentsList"
                Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                model: documentSession.comments; reuseItems: true
                delegate: RowLayout {
                    id: commentRow
                    required property var modelData; required property int index
                    width: ListView.view.width
                    spacing: 4
                    LmButton {
                        id: commentButton
                        objectName: "classicComment-" + commentRow.modelData.id
                        Layout.fillWidth: true
                        text: qsTr("%1%2: %3").arg(commentRow.modelData.resolved ? "✓ " : "").arg(commentRow.modelData.author || qsTr("Unknown author")).arg(commentRow.modelData.text)
                        checked: documentSession.selectedCommentId === commentRow.modelData.id
                        enabled: documentSession.ready && !documentSession.commentNavigationPending && !documentSession.commentDeletionPending
                        Accessible.name: qsTr("Go to comment by %1: %2").arg(commentRow.modelData.author || qsTr("Unknown author")).arg(commentRow.modelData.text)
                        ToolTip.visible: hovered; ToolTip.text: text
                        onClicked: root.commentNavigationRequested(commentRow.modelData.id)
                    }
                    LmButton {
                        objectName: "classicCommentDelete-" + commentRow.modelData.id
                        text: "×"
                        enabled: documentSession.commentDeletionContextAvailable
                        Accessible.name: qsTr("Delete comment by %1: %2").arg(commentRow.modelData.author || qsTr("Unknown author")).arg(commentRow.modelData.text)
                        ToolTip.visible: hovered; ToolTip.text: qsTr("Delete comment")
                        onClicked: root.commentDeletionRequested(commentRow.modelData.id)
                    }
                }
                ScrollBar.vertical: ScrollBar {}
            }
        }
        ColumnLayout {
            visible: root.deck === 5; Layout.fillWidth: true; Layout.fillHeight: true; spacing: LmTheme.spacing
            Text {
                objectName: "classicRedlinesError"; Layout.fillWidth: true
                visible: documentSession.redlineCatalogueError !== "" || documentSession.redlineNavigationError !== "" || documentSession.redlineDecisionError !== ""
                text: documentSession.redlineDecisionError || documentSession.redlineNavigationError || documentSession.redlineCatalogueError
                color: LmTheme.error; font.pixelSize: LmTheme.smallSize; wrapMode: Text.WordWrap
            }
            Text {
                objectName: "classicRedlinesEmpty"; Layout.fillWidth: true
                visible: documentSession.ready && documentSession.redlineCatalogueError === "" && documentSession.redlines.length === 0
                text: qsTr("No tracked changes in this document.")
                color: LmTheme.muted; font.pixelSize: LmTheme.smallSize; wrapMode: Text.WordWrap
            }
            ListView {
                id: redlineList; objectName: "classicRedlinesList"
                Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                model: documentSession.redlines; reuseItems: true
                delegate: ColumnLayout {
                    id: redlineRow
                    required property var modelData; required property int index
                    width: ListView.view.width; spacing: 3
                    LmButton {
                        objectName: "classicRedline-" + redlineRow.modelData.id
                        Layout.fillWidth: true
                        text: qsTr("%1 · %2").arg(redlineRow.modelData.author || qsTr("Unknown author")).arg(redlineRow.modelData.description)
                        checked: documentSession.selectedRedlineId === redlineRow.modelData.id
                        enabled: documentSession.redlineNavigationAvailable
                        Accessible.name: qsTr("Go to tracked change by %1: %2").arg(redlineRow.modelData.author || qsTr("Unknown author")).arg(redlineRow.modelData.description)
                        ToolTip.visible: hovered; ToolTip.text: text
                        onClicked: root.redlineNavigationRequested(redlineRow.modelData.id)
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        LmButton {
                            objectName: "classicRedlineAccept-" + redlineRow.modelData.id
                            Layout.fillWidth: true; text: qsTr("Accept")
                            enabled: documentSession.redlineDecisionAvailable && documentSession.selectedRedlineId === redlineRow.modelData.id
                            Accessible.name: qsTr("Accept tracked change: %1").arg(redlineRow.modelData.description)
                            onClicked: root.redlineDecisionRequested(redlineRow.modelData.id, true)
                        }
                        LmButton {
                            objectName: "classicRedlineReject-" + redlineRow.modelData.id
                            Layout.fillWidth: true; text: qsTr("Reject")
                            enabled: documentSession.redlineDecisionAvailable && documentSession.selectedRedlineId === redlineRow.modelData.id
                            Accessible.name: qsTr("Reject tracked change: %1").arg(redlineRow.modelData.description)
                            onClicked: root.redlineDecisionRequested(redlineRow.modelData.id, false)
                        }
                    }
                }
                ScrollBar.vertical: ScrollBar {}
            }
            RowLayout {
                Layout.fillWidth: true
                LmButton {
                    objectName: "classicRedlineAcceptAll"
                    Layout.fillWidth: true
                    text: qsTr("Accept All")
                    enabled: documentSession.redlineBulkDecisionAvailable
                    Accessible.name: qsTr("Accept all tracked changes")
                    ToolTip.visible: hovered; ToolTip.text: Accessible.name
                    onClicked: root.redlineBulkDecisionRequested(true)
                }
                LmButton {
                    objectName: "classicRedlineRejectAll"
                    Layout.fillWidth: true
                    text: qsTr("Reject All")
                    enabled: documentSession.redlineBulkDecisionAvailable
                    Accessible.name: qsTr("Reject all tracked changes")
                    ToolTip.visible: hovered; ToolTip.text: Accessible.name
                    onClicked: root.redlineBulkDecisionRequested(false)
                }
            }
        }
        }
    }

    MouseArea {
        id: resizeHandle
        objectName: "classicSidebarResizeHandle"
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 6
        z: 1
        visible: root.resizeEnabled
        hoverEnabled: true
        cursorShape: Qt.SizeHorCursor
        preventStealing: true
        Accessible.role: Accessible.Splitter
        Accessible.name: qsTr("Resize Sidebar")

        property real initialPointerX: 0
        property real initialWidth: 0
        onPressed: function(event) {
            initialPointerX = mapToItem(null, event.x, event.y).x
            initialWidth = root.width
        }
        onPositionChanged: function(event) {
            if (pressed) {
                const pointerX = mapToItem(null, event.x, event.y).x
                root.widthRequested(initialWidth + initialPointerX - pointerX)
            }
        }
        Rectangle {
            width: 1
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            visible: resizeHandle.containsMouse || resizeHandle.pressed
            color: LmTheme.accent
        }
    }
}
