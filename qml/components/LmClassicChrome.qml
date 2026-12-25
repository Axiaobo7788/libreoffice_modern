import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../ClassicReference.js" as Official
import "../ClassicIcons.js" as Icons
import "../ClassicFieldPopup.js" as FieldPopup
import "../ClassicAnchorPopup.js" as AnchorPopup
Rectangle {
    id: root
    required property LmClassicStyle presentation
    property bool desktopToolbarKeyboardNavigation: false
    objectName: "classicChrome"
    property bool startCenter: false
    readonly property var menus: startCenter ? Official.data.startMenu : Official.data.menu
    onMenusChanged: {
        ++menuOpenGeneration
        if (!referenceMenu || !referenceMenu.visible)
            return
        // A context switch replaces the menu anchors and their actions.
        afterMenuClose = null
        returnToDocument = false
        referenceMenu.restoreAnchorOnClose = false
        referenceMenu.close()
    }
    required property var recentDocuments
    property var currentItems: []
    // Desktop menubar roots remain visible while their first-level submenu
    // uses a side cascade.  currentItems continues to describe the active
    // menu so existing command/state consumers do not need a parallel model.
    property var rootMenuItems: []
    property string rootMenuTitle: ""
    property var ancestors: []
    property var cascadeAncestors: []
    property string menuTitle: ""
    property Item menuAnchor
    property Item cascadeAnchor
    property var pendingDesktopHoverEntry: null
    property Item pendingDesktopHoverAnchor
    property Item dismissedCascadeAnchor
    property var nestedCascadeItems: []
    property string nestedCascadeTitle: ""
    property var nestedCascadeAncestors: []
    property Item nestedCascadeAnchor
    property var pendingNestedHoverEntry: null
    property Item pendingNestedHoverAnchor
    property point menuPosition: Qt.point(0, 0)
    property bool documentContextMenu: false
    property var imageContext: null
    property bool documentActiveFocus: false
    property bool returnToDocument: false
    property var afterMenuClose: null
    // Invalidates a deferred focus-loss close when the same Popup instance is
    // reused for a newer menubar/context-menu open.
    property int menuOpenGeneration: 0
    property Item tableQuickAnchor
    property bool sidebarAvailable: true
    property bool sidebarVisible: false
    property bool navigatorAvailable: false
    // Writer maps F5 to .uno:Navigator and F5_MOD1 to .uno:Sidebar.
    readonly property bool classicDesktopAccelerators: Qt.platform.os === "linux" || Qt.platform.os === "windows"
    readonly property string sidebarShortcut: classicDesktopAccelerators ? "Ctrl+F5" : ""
    readonly property string navigatorShortcut: classicDesktopAccelerators ? "F5" : ""
    // Writer's C_MOD2 maps to FontDialog in en-US and falls back to it in zh-CN.
    readonly property string characterFormatShortcut: classicDesktopAccelerators ? "Alt+C" : ""
    property Item tableToolbarDock
    property bool findToolbarAvailable: false
    property bool findToolbarVisible: false
    signal findToolbarVisibilityRequested(bool visible)
    enum TableToolbarVisibility { TableToolbarAutomatic, TableToolbarHidden, TableToolbarShown }
    property int tableToolbarVisibility: LmClassicChrome.TableToolbarAutomatic
    readonly property bool tableToolbarAvailable: visible && writerToolbarsAvailable
        && tableToolbarDock !== null && documentSession.ready
    // Core enables Select Table in the table shell. A caret-only update can
    // retire the typed cell context temporarily while the shell stays active.
    readonly property var selectTableCommand: commandRegistry.get("writer.tableSelectTable")
    readonly property bool tableToolbarHasContext: documentSession.tableContextGeneration > 0
        || (selectTableCommand.stateObserved && selectTableCommand.value === "enabled")
    readonly property bool tableToolbarOutsideContext: tableToolbarAvailable && !tableToolbarHasContext
    readonly property bool tableToolbarActive: tableToolbarAvailable
        && tableToolbarVisibility !== LmClassicChrome.TableToolbarHidden
        && (tableToolbarHasContext || tableToolbarVisibility === LmClassicChrome.TableToolbarShown)
    // Writer permits a manual show in body text until the next Table context.
    // An explicit hide survives leaving and re-entering a table.
    onTableToolbarOutsideContextChanged: {
        if (!tableToolbarOutsideContext && tableToolbarVisibility === LmClassicChrome.TableToolbarShown)
            tableToolbarVisibility = LmClassicChrome.TableToolbarAutomatic
    }
    readonly property int toolbarBandCount: desktopToolbarRepeater.count + 1

    function toolbarBandOf(item) {
        for (let ancestor = item; ancestor && ancestor !== root; ancestor = ancestor.parent) {
            if (ancestor.classicFocusBand !== undefined)
                return ancestor.classicFocusBand
        }
        return -1
    }

    function focusToolbarBand(index) {
        const band = index === tableBand.index ? tableBand : desktopToolbarRepeater.itemAt(index)
        return band && band.visible && band.focusFirstControl()
    }
    property bool statusBarToggleAvailable: true
    property bool statusBarVisible: true
    property bool rulerToggleAvailable: true
    property bool rulerVisible: true
    property bool verticalRulerVisible: false
    property bool verticalRulerToggleAvailable: false
    property bool scrollbarToggleAvailable: true
    property bool horizontalScrollbarVisible: true
    property bool verticalScrollbarVisible: true
    property bool fullScreenAvailable: true
    property bool writerToolbarsAvailable: true
    // WriterWindowState.xcu names the two default Writer rows Standard and
    // Formatting.  These are shell-owned visibility states, not document
    // commands, and remain recoverable through View > Toolbars.
    property bool standardToolbarVisible: true
    property bool formattingToolbarVisible: true
    // The fixed Writer opens a read-only document with Formatting hidden.
    // View > Toolbars can still reveal its disabled editing controls.
    readonly property bool readOnlyWriter: documentSession.ready && documentSession.readOnly
    property double readOnlyFormattingEpoch: -1
    readonly property bool formattingToolbarDisplayed: readOnlyWriter
        ? readOnlyFormattingEpoch === documentSession.documentEpoch
        : formattingToolbarVisible
    // Official SvxTbxCtlDraw toggles private:resource/toolbar/changes. Keep the
    // same shell-level visibility state; individual actions retain their own
    // native Registry availability and document guards.
    property bool trackChangesToolbarVisible: false
    property bool viewportZoomAvailable: false
    property bool viewportWholePageAvailable: false
    property bool viewportOptimalAvailable: false
    property real viewportZoom: 1
    readonly property bool currentMenuIsRecent: isRecentDocumentMenu(currentItems)
    readonly property bool menuVisible: referenceMenu.visible
    readonly property bool currentMenuIsToolbarOverflow: ancestors.length === 0
        && menuAnchor
        && (menuAnchor.objectName === "classicStandardOverflow"
            || menuAnchor.objectName === "classicFormatOverflow"
            || menuAnchor.objectName === "classicFrameOverflow"
            || menuAnchor.objectName === "classicTrackChangesOverflow"
            || menuAnchor.objectName === "classicTableOverflow")
    readonly property bool keyboardOpenRecent: currentMenuIsRecent
        && menuAnchor?.entry?.uno === ".uno:OpenFromWriter"
    readonly property bool currentMenuIsToolbarDropDown: menuAnchor
        && (menuAnchor.objectName.indexOf("classic-dropdown-") === 0 || keyboardOpenRecent)
    readonly property bool currentMenuIsSidebarLineSpacing: menuAnchor
        && menuAnchor.objectName === "classicSidebarLineSpacing"
    readonly property bool sidebarLineSpacingAvailable: toolbarDropDownAvailable({uno: ".uno:LineSpacing"})
    readonly property bool sidebarLineSpacingMenuOpen: referenceMenu.visible && currentMenuIsSidebarLineSpacing
    readonly property bool currentMenuUsesToolbarPresentation:
        currentMenuIsToolbarOverflow || currentMenuIsToolbarDropDown || currentMenuIsSidebarLineSpacing
    readonly property bool currentMenuIsDesktopMenubarRoot: ancestors.length === 0
        && menuAnchor
        && /^classic-menu-[0-9]+$/.test(menuAnchor.objectName)
    // Writer desktop context menus use the same side-cascade presentation as
    // menubar submenus.  Keep the narrow/mobile Back-page fallback, but do
    // not replace a desktop context root with an application-style titled
    // page when an official submenu opens.
    readonly property bool currentMenuUsesSideCascade:
        currentMenuIsDesktopMenubarRoot
        || (documentContextMenu && ancestors.length === 0 && !narrow)
    //: LibreOffice-originated top-level labels; temporary compatibility
    //: translations pending authoritative upstream-localized metadata.
    readonly property var menuNames: {
        const labels = {
            File: qsTranslate("LibreOfficeClassicMenus", "File"),
            Edit: qsTranslate("LibreOfficeClassicMenus", "Edit"),
            View: qsTranslate("LibreOfficeClassicMenus", "View"),
            Insert: qsTranslate("LibreOfficeClassicMenus", "Insert"),
            Format: qsTranslate("LibreOfficeClassicMenus", "Format"),
            Styles: qsTranslate("LibreOfficeClassicMenus", "Styles"),
            Table: qsTranslate("LibreOfficeClassicMenus", "Table"),
            Form: qsTranslate("LibreOfficeClassicMenus", "Form"),
            Tools: qsTranslate("LibreOfficeClassicMenus", "Tools"),
            Window: qsTranslate("LibreOfficeClassicMenus", "Window"),
            Help: qsTranslate("LibreOfficeClassicMenus", "Help")
        }
        return menus.map(menu => labels[menu.label] ?? menu.label)
    }
    component ClassicViewportEntry: ItemDelegate {
        id: viewportEntry
        // Qt Quick's accessible state checks item opacity and window bounds,
        // but not the enclosing ListView's clip. Keep the entry in the model
        // and report it as non-showing until it intersects the viewport.
        readonly property ListView viewport: ListView.view
        opacity: !viewport || (y + height > viewport.contentY
                               && y < viewport.contentY + viewport.height) ? 1 : 0
    }
    component ClassicMenuRow: RowLayout {
        id: menuRow
        required property LmClassicStyle presentation
        required property string entryIdentity
        required property string displayLabel
        required property string shortcut
        required property bool hasChildren
        required property bool checkable
        required property bool checked
        required property bool radioIndicator
        required property bool rowEnabled
        required property bool rowActive

        spacing: 0
        Accessible.ignored: true

        Item {
            objectName: "classic-menu-indicator-column-"
                + menuRow.entryIdentity
            Layout.minimumWidth: 30
            Layout.preferredWidth: 30
            Layout.maximumWidth: 30
            Layout.fillHeight: true

            Rectangle {
                objectName: "classic-menu-indicator-"
                    + menuRow.entryIdentity
                anchors.centerIn: parent
                width: 13
                height: 13
                radius: menuRow.radioIndicator ? width / 2 : 1
                visible: menuRow.checkable
                color: "transparent"
                border.width: 1
                border.color: menuRow.rowActive
                    ? menuRow.presentation.menuHighlightedText
                    : menuRow.rowEnabled ? LmTheme.muted : LmTheme.border

                Rectangle {
                    anchors.centerIn: parent
                    width: 5
                    height: 5
                    radius: width / 2
                    visible: menuRow.checked && menuRow.radioIndicator
                    color: menuRow.rowActive
                        ? menuRow.presentation.menuHighlightedText : LmTheme.text
                }
                Text {
                    anchors.centerIn: parent
                    visible: menuRow.checked && !menuRow.radioIndicator
                    text: "✓"
                    color: menuRow.rowActive
                        ? menuRow.presentation.menuHighlightedText : LmTheme.text
                    font.pixelSize: 11
                    font.bold: true
                }
            }
        }
        Text {
            objectName: "classic-menu-label-" + menuRow.entryIdentity
            Layout.fillWidth: true
            text: menuRow.displayLabel
            elide: Text.ElideRight
            color: menuRow.rowActive
                ? menuRow.presentation.menuHighlightedText
                : menuRow.rowEnabled ? LmTheme.text : LmTheme.muted
            verticalAlignment: Text.AlignVCenter
            font.pixelSize: LmTheme.bodySize
        }
        Text {
            objectName: "classic-menu-shortcut-" + menuRow.entryIdentity
            Layout.leftMargin: 18
            Layout.rightMargin: 8
            visible: !menuRow.hasChildren && menuRow.shortcut.length > 0
            text: menuRow.shortcut
            color: menuRow.rowActive
                ? menuRow.presentation.menuHighlightedText : LmTheme.muted
            verticalAlignment: Text.AlignVCenter
            font.pixelSize: LmTheme.bodySize
        }
        Item {
            objectName: "classic-menu-arrow-column-" + menuRow.entryIdentity
            Layout.minimumWidth: 18
            Layout.preferredWidth: 18
            Layout.maximumWidth: 18
            Layout.fillHeight: true

            Text {
                objectName: "classic-menu-arrow-"
                    + menuRow.entryIdentity
                anchors.centerIn: parent
                visible: menuRow.hasChildren
                text: "›"
                color: menuRow.rowActive
                    ? menuRow.presentation.menuHighlightedText
                    : menuRow.rowEnabled ? LmTheme.text : LmTheme.muted
                font.pixelSize: LmTheme.bodySize
            }
        }
    }
    Timer {
        id: desktopSubmenuHoverTimer
        objectName: "classicDesktopSubmenuHoverTimer"
        // Writer 25.8.3.2 initializes MouseSettings::mnMenuDelay to 150 ms;
        // MenuFloatingWindow uses that value before replacing a submenu.
        interval: 150
        repeat: false
        onTriggered: {
            const entry = root.pendingDesktopHoverEntry
            const anchor = root.pendingDesktopHoverAnchor
            root.pendingDesktopHoverEntry = null
            root.pendingDesktopHoverAnchor = null
            if (!entry || !anchor || !anchor.hovered || !anchor.enabled
                    || !root.currentMenuUsesSideCascade
                    || !referenceMenu.visible)
                return
            if (entry.children)
                root.openDesktopCascade(entry, anchor, false)
            else if (cascadeMenu.visible)
                root.closeDesktopCascade(false)
        }
    }
    Timer {
        id: nestedSubmenuHoverTimer
        objectName: "classicNestedSubmenuHoverTimer"
        // The same Writer menu-delay contract applies recursively to a child
        // row that owns another submenu.
        interval: 150
        repeat: false
        onTriggered: {
            const entry = root.pendingNestedHoverEntry
            const anchor = root.pendingNestedHoverAnchor
            root.pendingNestedHoverEntry = null
            root.pendingNestedHoverAnchor = null
            if (!entry || !anchor || !anchor.hovered || !anchor.enabled
                    || !root.currentMenuUsesSideCascade
                    || !cascadeMenu.visible)
                return
            if (entry.children)
                root.openNestedCascade(entry, anchor, false)
            else if (nestedCascadeMenu.visible)
                root.closeNestedCascade(true, false)
        }
    }
    function fullMenuWidth() {
        let result = Math.max(0, menuNames.length - 1) * 2 // Row spacing.
        for (const label of menuNames)
            result += Math.max(Math.ceil(presentation.menuMetrics.advanceWidth(label)
                                         + 2 * LmTheme.controlPadding),
                               LmTheme.controlHeight)
        return result
    }
    readonly property int fullMenuRequiredWidth: Math.ceil(fullMenuWidth())
    property bool narrow: width < fullMenuRequiredWidth
    signal newDocumentRequested()
    signal openRequested()
    signal recentDocumentRequested(url target)
    signal clearRecentDocumentsRequested()
    signal closeDocumentRequested()
    signal quitRequested()
    signal sidebarRequested()
    signal stylesRequested()
    signal paragraphStyleRequested(string styleName)
    signal characterStyleRequested(string styleName)
    signal navigatorRequested()
    signal commandPaletteRequested()
    signal helpRequested()
    signal aboutRequested()
    signal optionsRequested()
    property bool applicationOptionsAvailable: false
    signal statusBarVisibilityRequested()
    signal rulerVisibilityRequested()
    signal verticalRulerVisibilityRequested()
    signal horizontalScrollbarVisibilityRequested()
    signal verticalScrollbarVisibilityRequested()
    signal fullScreenRequested()
    signal viewportZoomRequested(real value)
    signal viewportWholePageRequested()
    signal viewportOptimalRequested()
    signal viewportPageWidthRequested()
    signal viewportZoomDialogRequested()
    signal manualBreakRequested(real epoch)
    signal formattingCompleted()
    signal startCenterMenuDismissed()
    readonly property int bandPadding: presentation.bandPadding
    readonly property int bandHeight: LmTheme.controlHeight + bandPadding
    readonly property int menubarControlHeight: presentation.menubarControlHeight
    readonly property int menubarHeight: menubarControlHeight + bandPadding
    readonly property int toolbarControlHeight: presentation.toolbarControlHeight
    readonly property int toolbarBandHeight: presentation.toolbarBandHeight
    // Writer 25.8.3.2 preserves distinct traditional widths for the style and
    // font-name boxes (21 and 23 character requests). The same-machine GTK3
    // reference, normalized from its 1.25 capture scale, also gives the size
    // box enough room for the localized point suffix. These are Classic
    // toolbar allocations only; Sidebar selectors keep their own layout.
    readonly property int paragraphStyleSelectorWidth: presentation.selectorWidth(194, 21)
    readonly property int fontFamilySelectorWidth: presentation.selectorWidth(214, 23)
    readonly property int fontSizeSelectorWidth: presentation.selectorWidth(89, 8)
    readonly property int toolbarOverflowMenuMaximumHeight: 288
    readonly property string productDisplayName: Qt.application.displayName.length > 0
        ? Qt.application.displayName : "LibreOffice Modern"
    // Same-version Writer's empty-text context menu keeps these stable rows.
    // Context-only entries from text.xml are added only when an existing
    // Registry action says that the command is currently usable. This mirrors
    // VCL's runtime visibility filtering without guessing native context.
    readonly property var textContextCommonCommands: [
        ".uno:Paste", ".uno:FormatPaintbrush", ".uno:ResetAttributes",
        ".uno:CharacterMenu", ".uno:ParagraphMenu", ".uno:NumberingMenu",
        ".uno:InsertAnnotation", ".uno:PageDialog"
    ]
    readonly property bool frameToolbarActive: writerToolbarsAvailable
        && documentSession.ready && documentSession.graphicSelectionId.length > 0
        && documentSession.graphicSelectionGeneration > 0
    function frameToolbarEntries() {
        return Official.data.frame.filter(item =>
            item.separator || Official.data.frameDockCommands.includes(item.uno))
    }
    implicitHeight: menubarHeight + toolbarBandHeight * (writerToolbarsAvailable
        ? (standardToolbarVisible ? 1 : 0) + ((formattingToolbarDisplayed || frameToolbarActive) ? 1 : 0)
          + (trackChangesToolbarVisible ? 1 : 0)
        : 0)
    color: LmTheme.surface
    function tableToolbarEntries() {
        return Official.data.table.filter(item =>
            item.separator || Official.data.tableDockCommands.includes(item.uno))
    }
    function visibleToolbarItems(items) {
        const result = []
        for (const item of items) {
            if (!item.visible) continue
            if (item.separator && (result.length === 0 || result[result.length - 1].separator)) continue
            result.push(resolveEntry(item))
        }
        // Work on the display list only; retain the original reference entries.
        if (result.length > 0 && result[result.length - 1].separator) result.pop()
        return result
    }
    function toolbarBands() {
        // Keep the Standard/Formatting delegates stable while toggling the
        // optional row. Replacing the array shape would reset the Repeater,
        // destroy the activating button and discard keyboard focus.
        return [Official.data.standard, Official.data.format,
                Official.data.changes]
    }
    function toolbarVisible(toolbarIdentity) {
        if (toolbarIdentity === "find") return findToolbarVisible
        if (toolbarIdentity === "standard") return standardToolbarVisible
        if (toolbarIdentity === "formatting") return formattingToolbarDisplayed
        if (toolbarIdentity === "table") return tableToolbarActive
        if (toolbarIdentity === "track-changes")
            return trackChangesToolbarVisible
        return false
    }
    function toolbarMenuEntries() {
        // The official 25.8.3.2 ToolbarsMenuController sorts these live
        // WriterWindowState UIName values by localized display name.  This
        // bounded implementation exposes only rows that the Qt shell really
        // owns; Configure/Restore/Lock and arbitrary installed toolbars remain
        // outside this slice.
        return [
            {uno: "", label: qsTranslate("LibreOfficeClassicMenus", "Find"),
             separator: false, visible: true, registryId: "",
             menuId: "toolbar-find", toolbarIdentity: "find",
             toolbarResource: "private:resource/toolbar/findbar"},
            {uno: "", label: "Formatting", separator: false, visible: true,
             registryId: "", menuId: "toolbar-formatting",
             toolbarIdentity: "formatting",
             toolbarResource: "private:resource/toolbar/textobjectbar"},
            {uno: "", label: "Standard", separator: false, visible: true,
             registryId: "", menuId: "toolbar-standard",
             toolbarIdentity: "standard",
             toolbarResource: "private:resource/toolbar/standardbar"},
            {uno: "", label: qsTranslate("LibreOfficeClassicMenus", "Table"),
             separator: false, visible: true, registryId: "", menuId: "toolbar-table",
             toolbarIdentity: "table",
             toolbarResource: "private:resource/toolbar/tableobjectbar"},
            {uno: "", label: "Track Changes", separator: false, visible: true,
             registryId: "", menuId: "toolbar-track-changes",
             toolbarIdentity: "track-changes",
             toolbarResource: "private:resource/toolbar/changes"}
        ].filter(entry => entry.toolbarIdentity !== "table" || tableToolbarDock !== null)
    }
    function translatedReferenceMenuLabel(entry) {
        if (entry.uno === ".uno:ArrangeMenu" || entry.uno === ".uno:ArrangeFrameMenu")
            return qsTranslate("LibreOfficeClassicMenus", "Arrange")
        if (entry.uno === ".uno:ObjectAlign")
            return qsTranslate("LibreOfficeClassicMenus", "Align Objects")
        if (entry.uno === ".uno:FormatBulletsMenu")
            return qsTranslate("LibreOfficeClassicMenus", "Lists")
        if (entry.uno === ".uno:NumberingMenu")
            return qsTranslate("LibreOfficeClassicMenus", "List")
        if (entry.uno === ".uno:TableAutoFitMenu")
            return qsTranslate("LibreOfficeClassicMenus", "Size")
        return entry.label
    }
    function commandAccessibleDescription(command) {
        if (!command)
            return ""
        if (command.id.indexOf("writer.tableCellVert") === 0)
            return qsTranslate("Main", "Applies an official Writer cell vertical-alignment action; current checked state is unavailable")
        if (command.id === "writer.tableDistributeRows")
            return qsTr("Equalizes the height of selected rows in a writable single-level table")
        return ""
    }
    function resolveEntry(entry) {
        if (entry.uno === ".uno:ArrangeMenu" || entry.uno === ".uno:ArrangeFrameMenu")
            return Object.assign({}, entry, {
                label: qsTranslate("LibreOfficeClassicMenus", "Arrange")
            })
        if (entry.uno === ".uno:ObjectAlign")
            return Object.assign({}, entry, {
                children: entry.children || objectAlignPopupEntries()
            })
        if (entry.uno === ".uno:OptionsTreeDialog")
            return Object.assign({}, entry, {
                label: qsTranslate("LibreOfficeClassicMenus", "Options..."),
                shortcut: applicationOptionsAvailable ? "Alt+F12" : ""
            })
        if (startCenter && entry.uno === ".uno:AddDirect")
            return Object.assign({}, entry, {children: toolbarDropDownEntries(entry)})
        if (entry.uno === ".uno:AvailableToolbars")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "", order: entry.order,
                    attributes: entry.attributes,
                    children: toolbarMenuEntries()}
        if (entry.uno === ".uno:ViewTrackChanges")
            // WriterCommands.xcu defines this View-menu identity as a
            // TargetURL alias of .uno:ShowTrackedChanges.  Bind the existing
            // typed/native-backed Registry action while preserving the
            // View-specific official label instead of substituting the
            // changes-toolbar label.
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "writer.showTrackedChanges",
                    referenceLabel: true, order: entry.order,
                    attributes: entry.attributes}
        if (entry.uno === ".uno:PasteSpecial")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "edit.pasteSpecial", order: entry.order,
                    attributes: entry.attributes}
        if (entry.uno === ".uno:LineSpacing")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: entry.registryId, order: entry.order,
                    attributes: entry.attributes,
                    // Writer 25.8.3.2 registers this toolbar item as a
                    // DROPDOWNONLY ParaLineSpacingControl. Expose only the
                    // preset rows whose existing typed Registry contracts are
                    // already authoritative; 1.15 remains visible/disabled.
                    children: lineSpacingToolbarEntries()}
        if (entry.uno === ".uno:RecentFileList")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "", order: entry.order,
                    attributes: entry.attributes,
                    children: recentDocumentEntries()}
        if (entry.uno === ".uno:SetLanguageSelectionMenu") return languageScopeEntry(entry, "Current")
        if (entry.uno === ".uno:SetLanguageParagraphMenu") return languageScopeEntry(entry, "Paragraph")
        if (entry.uno === ".uno:SetLanguageAllTextMenu") return languageScopeEntry(entry, "Default")
        if (entry.uno === ".uno:SelectionModeDefault" ||
                entry.uno === ".uno:SelectionModeBlock")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "", order: entry.order,
                    attributes: entry.attributes,
                    selectionMode: entry.uno === ".uno:SelectionModeDefault"
                                   ? 0 : 3}
        const viewLayoutModes = {
            ".uno:SinglePagePerRow": "single",
            ".uno:MultiplePagesPerRow": "automatic",
            ".uno:BookView": "book"
        }
        if (viewLayoutModes[entry.uno] !== undefined)
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "", order: entry.order,
                    attributes: entry.attributes,
                    viewLayoutMode: viewLayoutModes[entry.uno]}
        if (entry.uno === ".uno:InsertBreak")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "", order: entry.order,
                    attributes: entry.attributes,
                    manualBreakDialog: true}
        // Keep the generated LibreOffice reference immutable. These display
        // mappings connect the verified typed slices at their official positions.
        if (entry.uno === ".uno:ConvertTextToTable")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "writer.textToTable", order: entry.order,
                    attributes: entry.attributes}
        if (entry.uno === ".uno:ConvertTableToText")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "writer.tableToText", order: entry.order,
                    attributes: entry.attributes}
        if (entry.uno === ".uno:TableSort")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "writer.tableSort", order: entry.order,
                    attributes: entry.attributes}
        if (entry.uno === ".uno:SortDialog")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "writer.sortSelection", order: entry.order,
                    attributes: entry.attributes}
        if (entry.uno === ".uno:WordCountDialog")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "writer.wordCount", order: entry.order,
                    attributes: entry.attributes}
        if (entry.uno === ".uno:SearchDialog")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "edit.findReplace", order: entry.order,
                    attributes: entry.attributes}
        if (entry.uno === ".uno:UpdateFields")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "writer.updateFields", order: entry.order,
                    attributes: entry.attributes}
        if (entry.uno === ".uno:UpdateSelectedField")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "writer.updateSelectedField", order: entry.order,
                    attributes: entry.attributes}
        if (entry.uno === ".uno:SaveACopy")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "file.saveCopy", order: entry.order,
                    attributes: entry.attributes}
        if (entry.uno === ".uno:SetDocumentProperties")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "file.documentProperties", order: entry.order,
                    attributes: entry.attributes}
        if (entry.uno === ".uno:ParagraphDialog")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "writer.paragraphDialog", order: entry.order,
                    attributes: entry.attributes}
        if (entry.uno === ".uno:ExportDirectToEPUB")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "file.exportEpub", order: entry.order,
                    attributes: entry.attributes}
        if (entry.uno === ".uno:ExportToPDF")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "file.exportPdfOptions", order: entry.order,
                    attributes: entry.attributes}
        if (entry.uno === ".uno:ExportTo")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "file.exportGeneric", order: entry.order,
                    attributes: entry.attributes}
        if (entry.uno === ".uno:InsertNonBreakingSpace")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "writer.nonBreakingSpace", order: entry.order,
                    attributes: entry.attributes}
        if (entry.uno === ".uno:InsertHardHyphen")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "writer.nonBreakingHyphen", order: entry.order,
                    attributes: entry.attributes}
        if (entry.uno === ".uno:InsertSoftHyphen")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "writer.softHyphen", order: entry.order,
                    attributes: entry.attributes}
        if (entry.uno === ".uno:InsertCaptionDialog")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "writer.insertTableCaption", order: entry.order,
                    attributes: entry.attributes}
        if (entry.uno === ".uno:InsertIndexesEntry")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "writer.insertIndexEntry", order: entry.order,
                    attributes: entry.attributes}
        if (entry.uno === ".uno:SpellOnline")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "writer.spellOnline", order: entry.order,
                    attributes: entry.attributes}
        if (entry.uno === ".uno:SpellingAndGrammarDialog")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "writer.spellingGrammar", order: entry.order,
                    attributes: entry.attributes}
        if (entry.uno === ".uno:ThesaurusDialog")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "writer.thesaurus", order: entry.order,
                    attributes: entry.attributes}
        if (entry.uno === ".uno:ParaLeftToRight")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "writer.directionLtr", order: entry.order,
                    attributes: entry.attributes}
        if (entry.uno === ".uno:ParaRightToLeft")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "writer.directionRtl", order: entry.order,
                    attributes: entry.attributes}
        const fixedZooms = {
            ".uno:Zoom50Percent": 0.5,
            ".uno:Zoom75Percent": 0.75,
            ".uno:Zoom100Percent": 1.0,
            ".uno:Zoom150Percent": 1.5,
            ".uno:Zoom200Percent": 2.0
        }
        if (fixedZooms[entry.uno] !== undefined)
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "", order: entry.order,
                    attributes: entry.attributes,
                    viewportZoomValue: fixedZooms[entry.uno]}
        if (entry.uno === ".uno:ZoomPageWidth")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "", order: entry.order,
                    attributes: entry.attributes,
                    viewportZoomMode: "page-width"}
        if (entry.uno === ".uno:ZoomPage")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "", order: entry.order,
                    attributes: entry.attributes,
                    viewportZoomMode: "whole-page"}
        if (entry.uno === ".uno:ZoomOptimal")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "", order: entry.order,
                    attributes: entry.attributes,
                    viewportZoomMode: "optimal"}
        if (entry.uno === ".uno:Zoom")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "", order: entry.order,
                    attributes: entry.attributes,
                    viewportZoomDialog: true}
        if (entry.uno === ".uno:Quit")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "", order: entry.order,
                    attributes: entry.attributes, shortcut: "Ctrl+Q"}
        if (entry.uno === ".uno:Sidebar" || entry.uno === ".uno:Navigator")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "", order: entry.order,
                    attributes: entry.attributes, shortcut: entry.uno === ".uno:Sidebar"
                        ? root.sidebarShortcut : root.navigatorShortcut}
        if (entry.uno === ".uno:FullScreen")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "", order: entry.order,
                    attributes: entry.attributes,
                    // Writer 25.8.3.2 Accelerators.xcu maps
                    // J_SHIFT_MOD1 to .uno:FullScreen on Linux/Windows.
                    shortcut: "Ctrl+Shift+J"}
        if (entry.uno === ".uno:AnchorMenu")
            return {uno: entry.uno, label: entry.label,
                    separator: entry.separator, visible: entry.visible,
                    registryId: "", order: entry.order,
                    attributes: entry.attributes,
                    children: AnchorPopup.items}
        if (entry.uno !== ".uno:InsertFieldCtrl") return entry
        return {uno: entry.uno, label: entry.label, separator: entry.separator,
                visible: entry.visible, registryId: entry.registryId,
                order: entry.order, attributes: entry.attributes,
                children: FieldPopup.items}
    }
    function languageScopeEntry(entry, scope) {
        return {uno: entry.uno, label: entry.label, separator: false,
                visible: entry.visible, registryId: "", order: entry.order,
                attributes: entry.attributes, children: languageEntries(scope)}
    }
    function languageEntries(scope) {
        return [
            {uno: ".uno:LanguageStatus", label: "English (USA)", visible: true, separator: false, registryId: "", menuId: "language-" + scope + "-English-USA", languageScope: scope, languageName: "English (USA)"},
            {uno: ".uno:LanguageStatus", label: "French (France)", visible: true, separator: false, registryId: "", menuId: "language-" + scope + "-French-France", languageScope: scope, languageName: "French (France)"},
            {uno: ".uno:LanguageStatus", label: "Chinese (simplified)", visible: true, separator: false, registryId: "", menuId: "language-" + scope + "-Chinese-simplified", languageScope: scope, languageName: "Chinese (simplified)"}
        ]
    }
    function recentDocumentEntries() {
        const result = []
        if (recentDocuments && recentDocuments.storageError)
            return [{uno: "", label: recentDocuments.storageError,
                     separator: false, visible: true, registryId: "",
                     menuId: "recent-document-error", recentPlaceholder: true}]
        const source = recentDocuments ? recentDocuments.entries : []
        for (let index = 0; index < source.length; ++index) {
            const item = source[index]
            result.push({uno: "", label: (index + 1) + ". " + item.displayName,
                         separator: false, visible: true, registryId: "",
                         menuId: "recent-document-" + index,
                         recentDocument: true, recentUrl: item.url,
                         available: item.available, toolTip: item.displayPath})
        }
        if (result.length === 0)
            return [{uno: "", label: "No Documents", separator: false,
                     visible: true, registryId: "", menuId: "recent-document-empty",
                     recentPlaceholder: true}]
        result.push({uno: "", label: "", separator: true, visible: true,
                     registryId: "", menuId: "recent-document-separator"})
        result.push({uno: ".uno:ClearRecentFileList",
                     label: "Clear List", separator: false,
                     visible: true, registryId: "", menuId: "recent-document-clear",
                     toolTip: "Clears the list with the most recently opened files. This action can not be undone.",
                     clearRecentDocuments: true})
        return result
    }
    function findOfficialEntry(items, uno) {
        for (const item of items) {
            if (item.uno === uno) return item
            if (item.children) {
                const match = findOfficialEntry(item.children, uno)
                if (match) return match
            }
        }
        return null
    }
    function officialToolbarMenuEntry(uno) {
        const entry = findOfficialEntry(root.menus, uno)
        return entry ? resolveEntry(entry) : null
    }
    function toolbarDropDownEntries(entry) {
        if (entry.uno === ".uno:AnchorMenu") return entry.children || []
        if (entry.uno === ".uno:ObjectAlign")
            return entry.children || objectAlignPopupEntries()
        if (entry.uno === ".uno:AddDirect")
            return visibleToolbarItems(Official.data.newMenu || [])
        if (entry.uno === ".uno:Undo" || entry.uno === ".uno:Redo") {
            const undo = entry.uno === ".uno:Undo"
            const history = undo ? documentSession.undoHistory
                                 : documentSession.redoHistory
            const commandId = undo ? "edit.undo" : "edit.redo"
            const result = []
            for (let index = 0; index < history.length; ++index) {
                result.push({uno: "", label: history[index], separator: false,
                             visible: true, registryId: "",
                             menuId: commandId + "-history-" + index,
                             historyCommandId: commandId,
                             historySteps: index + 1,
                             historyEpoch: documentSession.documentEpoch,
                             historyGeneration:
                                 documentSession.undoRedoHistoryGeneration})
            }
            return result
        }
        if (entry.uno === ".uno:OpenFromWriter")
            return recentDocumentEntries()
        if (entry.uno === ".uno:Save") {
            // SaveToolbarController uses the official .uno:SaveAsMenu popup:
            // Save As, Export, Save a Copy, Save as Template, separator,
            // Save Remote. Keep unsupported rows visible but disabled.
            const result = []
            for (const uno of [".uno:SaveAs", ".uno:ExportTo",
                               ".uno:SaveACopy", ".uno:SaveAsTemplate"]) {
                const item = officialToolbarMenuEntry(uno)
                if (item) result.push(item)
            }
            result.push({uno: "", label: "", separator: true,
                         visible: true, registryId: "",
                         menuId: "save-toolbar-separator"})
            const remote = officialToolbarMenuEntry(".uno:SaveAsRemote")
            if (remote) result.push(remote)
            return visibleToolbarItems(result)
        }
        if (entry.uno === ".uno:Paste") {
            // VCL builds this popup from the available clipboard formats.
            // Keep the verified direct plain-text route and the official
            // generic chooser entry. The chooser itself lists only formats
            // backed by the current typed Qt paste contracts.
            const plain = officialToolbarMenuEntry(".uno:PasteUnformatted")
            const special = officialToolbarMenuEntry(".uno:PasteSpecial")
            const result = []
            if (plain) result.push(plain)
            if (special) result.push(special)
            return visibleToolbarItems(result)
        }
        if (entry.uno === ".uno:LineSpacing")
            return entry.children || lineSpacingToolbarEntries()
        return []
    }
    function openSidebarLineSpacing(anchor, returnToDocument) {
        if (!anchor || !anchor.visible || !sidebarLineSpacingAvailable)
            return
        referenceMenu.sidebarSpacingEpoch = documentSession.documentEpoch
        openMenu(lineSpacingToolbarEntries(),
                 qsTranslate("LmParagraphIndentDialog", "Line Spacing"), anchor, returnToDocument)
    }
    function lineSpacingToolbarEntries() {
        const spacing = findOfficialEntry(root.menus, ".uno:FormatSpacingMenu")
        if (!spacing || !spacing.children) return []
        const result = []
        for (const uno of [".uno:SpacePara1", ".uno:SpacePara115",
                           ".uno:SpacePara15", ".uno:SpacePara2"]) {
            const entry = findOfficialEntry(spacing.children, uno)
            if (entry) result.push(entry)
        }
        return result
    }
    function objectAlignPopupEntries() {
        const align = findOfficialEntry(Official.data.imageContext || [], ".uno:ObjectAlign")
        return align && align.children ? align.children : []
    }
    function hasToolbarDropDown(entry) {
        return entry.uno === ".uno:AnchorMenu"
            || entry.uno === ".uno:ObjectAlign"
            || entry.uno === ".uno:AddDirect"
            || entry.uno === ".uno:OpenFromWriter"
            || entry.uno === ".uno:Undo"
            || entry.uno === ".uno:Redo"
            || entry.uno === ".uno:Save"
            || entry.uno === ".uno:Paste"
            || entry.uno === ".uno:InsertTable"
            || entry.uno === ".uno:LineSpacing"
    }
    function toolbarDropDownAvailable(entry) {
        if (entry.uno === ".uno:AddDirect") return true
        if (entry.uno === ".uno:OpenFromWriter") return true
        if (entry.uno === ".uno:Undo" || entry.uno === ".uno:Redo") {
            const command = commandRegistry.get(
                entry.uno === ".uno:Undo" ? "edit.undo" : "edit.redo")
            const history = entry.uno === ".uno:Undo"
                ? documentSession.undoHistory : documentSession.redoHistory
            return command && command.enabled
                && documentSession.undoRedoHistoryKnown
                && history.length > 0
        }
        if (entry.uno === ".uno:InsertTable") {
            const command = commandRegistry.get("writer.insertTable")
            return command && command.enabled
        }
        const items = toolbarDropDownEntries(entry)
        for (const item of items) {
            if (item.separator) continue
            if (item.children) return true
            if (item.registryId) {
                const command = commandRegistry.get(item.registryId)
                if (command && command.enabled) return true
                continue
            }
            if (root.available(item)) return true
        }
        return false
    }
    function openToolbarDropDown(entry, anchor) {
        if (entry.uno === ".uno:InsertTable") {
            referenceMenu.close()
            tableQuickAnchor = anchor
            tableQuickPopup.requestEpoch = documentSession.documentEpoch
            tableQuickPopup.selectedColumns = 0
            tableQuickPopup.selectedRows = 0
            tableQuickPopup.restoreDocumentFocus = false
            tableQuickPopup.afterClose = null
            tableQuickPopup.open()
            return
        }
        if (entry.uno === ".uno:OpenFromWriter" && recentDocuments)
            recentDocuments.refreshAvailability()
        // In Writer, escaping a pointer-opened Line Spacing popup from
        // the document returns to its editing caret.
        openMenu(toolbarDropDownEntries(entry), root.translatedReferenceMenuLabel(entry), anchor,
                 entry.uno === ".uno:LineSpacing" && documentActiveFocus)
    }
    function isRecentDocumentMenu(items) {
        if (!items || items.length === 0) return false
        for (const item of items) {
            if (item.recentDocument !== true && item.recentPlaceholder !== true
                    && item.clearRecentDocuments !== true
                    && item.menuId !== "recent-document-separator")
                return false
        }
        return true
    }
    function recentDocumentMenuHeight(items) {
        let rows = 0
        for (const item of items)
            rows += item.separator ? 8 : LmTheme.rowHeight
        // Header, popup padding and layout spacing. The generic menu footer is
        // hidden for this fully implemented submenu.
        return LmTheme.controlHeight + rows + 40
    }
    function toolbarOverflowMenuHeight(items) {
        let rows = 0
        for (const item of items)
            rows += item.separator ? 8 : LmTheme.rowHeight
        // ToolBox overflow is a compact command popup: no title bar, close
        // button or explanatory footer. Padding is the only vertical chrome.
        return rows + 16
    }
    function classicMenuHeight(items, includeHeader) {
        let rows = 0
        for (const item of items)
            rows += item.separator ? 8 : LmTheme.rowHeight
        // Official desktop menubar roots are ordinary menus, not titled
        // application panels.  Nested pages retain the bounded Back/title
        // navigation until real cascading submenus replace that presentation.
        // Long menus remain capped by the available window height and scroll.
        return (includeHeader ? LmTheme.controlHeight + LmTheme.spacing : 0)
            + rows + 16
    }
    function textContextMenuHeight(items) {
        let rows = 0
        for (const item of items)
            rows += item.separator ? 8 : LmTheme.rowHeight
        // The root context menu has no application title row. Nested official
        // submenus retain the shared Back/title header.
        return rows + 16
    }
    function resolveEntries(items) {
        const result = []
        for (const item of items) result.push(resolveEntry(item))
        return result
    }
    function expandProductTokens(label) {
        // LibreOffice keeps product identity as a runtime configuration value
        // and expands %PRODUCTNAME in localized UI text. Keep the pinned
        // reference label immutable and perform the equivalent substitution
        // only at the Qt presentation boundary.
        return String(label || "").split("%PRODUCTNAME")
            .join(productDisplayName)
    }
    function textContextEntryVisible(entry) {
        if (entry.separator) return true
        if (textContextCommonCommands.indexOf(entry.uno) >= 0) return true
        if (entry.registryId) {
            const command = commandRegistry.get(entry.registryId)
            return !!command && command.enabled
        }
        if (entry.children) {
            for (const child of entry.children)
                if (textContextEntryVisible(resolveEntry(child))) return true
        }
        return false
    }
    function textContextEntries(items) {
        const result = []
        for (const source of items) {
            let item = resolveEntry(source)
            if (!textContextEntryVisible(item)) continue
            // The 25.8.3.2 Writer runtime specializes this otherwise shared
            // command label in the text popup. Copy the presentation entry so
            // the pinned generated metadata and global Registry label remain
            // unchanged.
            if (item.uno === ".uno:InsertAnnotation") {
                const contextual = {}
                for (const key in item) contextual[key] = item[key]
                // This is the observed LibreOffice runtime label, not a
                // Modern-owned string. Do not invent a parallel translation;
                // localized Classic labels require official LO provenance.
                contextual.contextLabel = "Insert Comment"
                item = contextual
            }
            if (item.separator && (result.length === 0
                                   || result[result.length - 1].separator))
                continue
            result.push(item)
        }
        if (result.length > 0 && result[result.length - 1].separator)
            result.pop()
        return result
    }
    function navigableMenuIndex(items, start, direction) {
        for (let index = start; index >= 0 && index < items.length; index += direction) {
            const entry = items[index]
            const command = entry.registryId ? commandRegistry.get(entry.registryId) : null
            if (!entry.separator && (entry.children
                    || (command ? command.enabled : available(entry))))
                return index
        }
        return -1
    }
    function advanceUnavailableKeyboardRow() {
        const current = menuList.currentItem
        const index = menuList.currentIndex
        if (!referenceMenu.visible || !currentMenuIsDesktopMenubarRoot
                || !referenceMenu.openedFromF10 || index < 0 || !current || current.enabled)
            return
        const items = referenceMenu.displayItems
        const next = navigableMenuIndex(items, index + 1, 1)
        const replacement = next >= 0 ? next : navigableMenuIndex(items, index - 1, -1)
        if (replacement >= 0) {
            menuList.currentIndex = replacement
            menuList.positionViewAtIndex(replacement, ListView.Contain)
        } else {
            resetMenuViewport(true, -1)
        }
    }
    function handleMenuNavigationKey(list, event) {
        const boundary = event.key === Qt.Key_Home || event.key === Qt.Key_End
        const arrow = event.key === Qt.Key_Up || event.key === Qt.Key_Down
        // The bounded desktop scroll path follows Writer's non-wrapping
        // traversal. Other menus retain their existing arrow navigation.
        const keyboardRoot = list === menuList && referenceMenu.openedFromF10
        if (!boundary && !(arrow && currentMenuIsDesktopMenubarRoot
                           && (keyboardRoot || list.contentHeight > list.height)))
            return
        event.accepted = true
        const items = list.model
        const direction = event.key === Qt.Key_End || event.key === Qt.Key_Up ? -1 : 1
        const start = boundary || list.currentIndex < 0
            ? (direction < 0 ? items.length - 1 : 0)
            : list.currentIndex + direction
        const index = navigableMenuIndex(items, start, direction)
        if (index >= 0) {
            list.currentIndex = index
            list.positionViewAtIndex(index, ListView.Contain)
        }
    }
    function resetMenuViewport(focusMenu, selectedRow) {
        menuList.currentIndex = selectedRow === undefined ? 0 : selectedRow
        menuList.positionViewAtBeginning()
        if (menuList.currentIndex > 0)
            menuList.positionViewAtIndex(menuList.currentIndex, ListView.Contain)
        if (focusMenu && referenceMenu.visible) {
            menuList.forceActiveFocus()
            // ListView can keep focus in its old delegate with index -1.
            // An unopened keyboard row must leave focus on the list itself.
            if (menuList.currentIndex < 0) {
                const focused = menuList.Window.window?.activeFocusItem
                if (focused && focused.viewport === menuList)
                    focused.focus = false
            }
        }
    }
    function resetCascadeViewport(focusMenu) {
        cascadeList.currentIndex = 0
        cascadeList.positionViewAtBeginning()
        if (focusMenu && cascadeMenu.visible)
            cascadeList.forceActiveFocus()
    }
    function resetNestedCascadeViewport(focusMenu) {
        nestedCascadeList.currentIndex = 0
        nestedCascadeList.positionViewAtBeginning()
        if (focusMenu && nestedCascadeMenu.visible)
            nestedCascadeList.forceActiveFocus()
    }
    function scheduleDesktopSubmenuHover(entry, anchor) {
        if (!entry || !anchor || !anchor.enabled
                || anchor === dismissedCascadeAnchor
                || !currentMenuUsesSideCascade
                || !referenceMenu.visible)
            return
        pendingDesktopHoverEntry = entry
        pendingDesktopHoverAnchor = anchor
        desktopSubmenuHoverTimer.restart()
    }
    function cancelDesktopSubmenuHover(anchor) {
        if (pendingDesktopHoverAnchor !== anchor)
            return
        desktopSubmenuHoverTimer.stop()
        pendingDesktopHoverEntry = null
        pendingDesktopHoverAnchor = null
    }
    function scheduleNestedSubmenuHover(entry, anchor) {
        if (!entry || !anchor || !anchor.enabled
                || !currentMenuUsesSideCascade
                || !cascadeMenu.visible)
            return
        pendingNestedHoverEntry = entry
        pendingNestedHoverAnchor = anchor
        nestedSubmenuHoverTimer.restart()
    }
    function cancelNestedSubmenuHover(anchor) {
        if (pendingNestedHoverAnchor !== anchor)
            return
        nestedSubmenuHoverTimer.stop()
        pendingNestedHoverEntry = null
        pendingNestedHoverAnchor = null
    }
    function openNestedCascade(entry, anchor, focusMenu) {
        if (!entry || !entry.children || !anchor
                || !currentMenuUsesSideCascade
                || !cascadeMenu.visible)
            return false
        const focusNested = focusMenu === undefined ? true : focusMenu
        nestedCascadeAnchor = anchor
        nestedCascadeItems = resolveEntries(entry.children)
        nestedCascadeTitle = entry.label
        nestedCascadeAncestors = []
        nestedCascadeMenu.focusOnOpen = focusNested
        if (!nestedCascadeMenu.visible) {
            nestedCascadeMenu.open()
        } else {
            resetNestedCascadeViewport(focusNested)
        }
        return true
    }
    function closeNestedCascade(keepParent, restoreAnchor) {
        if (!nestedCascadeMenu.visible)
            return
        nestedCascadeMenu.keepParentOnClose = keepParent === undefined
            ? true : keepParent
        nestedCascadeMenu.restoreAnchorOnClose = restoreAnchor === undefined
            ? true : restoreAnchor
        nestedCascadeMenu.close()
    }
    function activateNestedFrom(entry, sourceItem) {
        cancelNestedSubmenuHover(sourceItem)
        if (entry.children) {
            nestedCascadeAncestors = nestedCascadeAncestors.concat(
                [{items: nestedCascadeItems, title: nestedCascadeTitle}])
            nestedCascadeItems = resolveEntries(entry.children)
            nestedCascadeTitle = entry.label
            resetNestedCascadeViewport(true)
            return
        }
        activateFrom(entry, sourceItem, true)
    }
    function openDesktopCascade(entry, anchor, focusMenu) {
        if (!entry || !entry.children || !anchor
                || !currentMenuUsesSideCascade
                || !referenceMenu.visible)
            return false
        const focusCascade = focusMenu === undefined ? true : focusMenu
        cancelNestedSubmenuHover(pendingNestedHoverAnchor)
        if (nestedCascadeMenu.visible)
            closeNestedCascade(true, false)
        cascadeAnchor = anchor
        cascadeMenu.focusOnOpen = focusCascade
        if (!cascadeMenu.visible) {
            rootMenuItems = currentItems
            rootMenuTitle = menuTitle
            // Make the parent switch to rootMenuItems before currentItems
            // becomes the child model.  Otherwise the root delegate is
            // briefly destroyed and the focus-restoration anchor is lost.
            cascadeMenu.open()
        }
        currentItems = resolveEntries(entry.children)
        menuTitle = translatedReferenceMenuLabel(entry)
        cascadeAncestors = []
        if (cascadeMenu.visible)
            resetCascadeViewport(focusCascade)
        return true
    }
    function closeDesktopCascade(restoreAnchor, fromKeyboard) {
        if (cascadeMenu.visible) {
            if (fromKeyboard && cascadeAnchor
                    && (cascadeAnchor.hovered
                        || (cascadePointer.hovered && cascadeAnchor.contains(
                            cascadeAnchor.mapFromItem(cascadePointer.parent,
                                                      cascadePointer.point.position))))) {
                // Uncovering the hovered parent row must not reopen its child.
                dismissedCascadeAnchor = cascadeAnchor
                cancelDesktopSubmenuHover(cascadeAnchor)
            }
            cancelNestedSubmenuHover(pendingNestedHoverAnchor)
            if (nestedCascadeMenu.visible)
                closeNestedCascade(true, false)
            cascadeMenu.keepParentOnClose = true
            cascadeMenu.restoreAnchorOnClose = restoreAnchor === undefined
                ? true : restoreAnchor
            cascadeMenu.close()
        }
    }
    function switchDesktopMenu(index, focusMenu) {
        if (root.narrow || !referenceMenu.visible
                || !currentMenuIsDesktopMenubarRoot
                || index < 0 || index >= root.menus.length)
            return false
        cancelDesktopSubmenuHover(pendingDesktopHoverAnchor)
        const anchor = desktopMenuRepeater.itemAt(index)
        if (!anchor || root.menuAnchor === anchor)
            return false
        // MenuBar::SelectItem in Writer 25.8 enables auto-popup and replaces
        // the highlighted root. Close the old child first so its deferred
        // focus restoration cannot overwrite the new root selection.
        if (cascadeMenu.visible) {
            root.cascadeAnchor = null
            root.closeDesktopCascade()
        }
        currentItems = resolveEntries(root.menus[index].children)
        rootMenuItems = currentItems
        menuTitle = root.menuNames[index]
        rootMenuTitle = menuTitle
        ancestors = []
        cascadeAncestors = []
        menuAnchor = anchor
        cascadeAnchor = null
        resetMenuViewport(focusMenu, referenceMenu.openedFromF10
                          ? navigableMenuIndex(currentItems, 0, 1) : 0)
        return true
    }
    function switchDesktopMenuByOffset(offset, focusMenu) {
        if (!currentMenuIsDesktopMenubarRoot || !root.menuAnchor)
            return false
        const match = /^classic-menu-([0-9]+)$/.exec(
            root.menuAnchor.objectName)
        if (!match)
            return false
        const current = Number(match[1])
        const target = (current + offset + root.menus.length)
            % root.menus.length
        return switchDesktopMenu(target, focusMenu)
    }
    function openFileMenuFromKeyboard() {
        if (root.narrow || referenceMenu.visible)
            return
        const file = desktopMenuRepeater.itemAt(0)
        if (file)
            openMenu(root.menus[0].children, root.menuNames[0], file, !root.startCenter, !root.startCenter)
    }
    function openMenu(items, title, anchor, restoreDocumentOnEscape, fromF10) {
        cancelDesktopSubmenuHover(pendingDesktopHoverAnchor)
        for (const item of items)
            if (item.uno === ".uno:RecentFileList" && recentDocuments)
                recentDocuments.refreshAvailability()
        returnToDocument = false
        referenceMenu.restoreDocumentOnEscape = restoreDocumentOnEscape === true
        referenceMenu.openedFromF10 = fromF10 === true
        closeDesktopCascade()
        currentItems = resolveEntries(items); rootMenuItems = currentItems
        menuTitle = title; rootMenuTitle = title; ancestors = []
        cascadeAncestors = []; menuAnchor = anchor; cascadeAnchor = null
        ++menuOpenGeneration
        if (referenceMenu.visible)
            resetMenuViewport(true)
        else
            referenceMenu.open()
    }
    function currentImageContext(context, entry) {
        return context && documentSession.ready
            && context.epoch === documentSession.documentEpoch
            && context.id === documentSession.graphicSelectionId
            && context.generation === documentSession.graphicSelectionGeneration
            && (!entry || (entry.uno !== ".uno:Copy" && entry.uno !== ".uno:Cut")
                || documentSession.imageCopyAvailable)
    }
    function imageContextEntryLabel(entry) {
        if (entry.uno === ".uno:Cut")
            return qsTranslate("CommandLabels", "Cut")
        if (entry.uno === ".uno:Copy")
            return qsTranslate("CommandLabels", "Copy")
        if (entry.uno === ".uno:ChangePicture")
            return qsTranslate("LibreOfficeClassicImageContext", "Replace...")
        if (entry.uno === ".uno:InsertCaptionDialog")
            return qsTranslate("LibreOfficeClassicImageContext", "Insert Caption...")
        return entry.contextLabel
    }
    function imageContextEntries(entries) {
        const items = []
        for (const source of entries) {
            const item = resolveEntry(source)
            const wrap = item.registryId.startsWith("writer.imageWrap")
            const arrange = item.registryId.startsWith("writer.imageArrange")
            const align = item.registryId.startsWith("writer.imageAlign")
            if (item.uno === ".uno:Cut" || item.uno === ".uno:Copy"
                    || item.uno === ".uno:AnchorMenu"
                    || item.uno === ".uno:ChangePicture"
                    || item.uno === ".uno:InsertCaptionDialog" || wrap || item.separator)
                items.push(Object.assign({}, item, { contextLabel: source.label }))
            else if (arrange || align)
                items.push(item)
            else if (item.uno === ".uno:WrapMenu" || item.uno === ".uno:ArrangeFrameMenu"
                     || item.uno === ".uno:ObjectAlign")
                items.push(Object.assign({}, item, { children: imageContextEntries(item.children) }))
            else
                items.push(Object.assign({}, source, { registryId: "", children: undefined }))
        }
        return items
    }
    function openImageContextMenu(anchor, position) {
        const id = documentSession.graphicSelectionId
        if (!id || !Official.data.imageContext) return
        const context = { epoch: documentSession.documentEpoch,
                          generation: documentSession.graphicSelectionGeneration,
                          id: id }
        openDocumentContextMenu(anchor, position,
            imageContextEntries(Official.data.imageContext), qsTr("Image context menu"), context)
    }
    function openTextContextMenu(anchor, position) {
        if (!Official.data.textContext) return
        openDocumentContextMenu(anchor, position,
            textContextEntries(Official.data.textContext), qsTr("Text context menu"), null)
    }
    function openDocumentContextMenu(anchor, position, items, title, imageContext) {
        if (!anchor) return
        const mapped = anchor.mapToItem(referenceMenu.parent,
                                        position.x, position.y)
        returnToDocument = documentSession.ready
        referenceMenu.restoreDocumentOnEscape = false
        referenceMenu.openedFromF10 = false
        root.imageContext = imageContext
        currentItems = items
        rootMenuItems = currentItems
        menuTitle = title
        rootMenuTitle = menuTitle
        ancestors = []
        cascadeAncestors = []
        menuAnchor = anchor
        cascadeAnchor = null
        menuPosition = mapped
        documentContextMenu = true
        ++menuOpenGeneration
        if (referenceMenu.visible)
            resetMenuViewport(true)
        else
            referenceMenu.open()
    }
    function quickStyleCommandId(entry) {
        return entry.styleFamily === "ParagraphStyles"
            ? "writer.paragraphStyle"
            : entry.styleFamily === "CharacterStyles"
            ? "writer.characterStyle" : ""
    }
    function quickStyleAvailable(entry) {
        const commandId = quickStyleCommandId(entry)
        if (!commandId || entry.styleName === undefined)
            return false
        const command = commandRegistry.get(commandId)
        const catalogue = entry.styleFamily === "ParagraphStyles"
            ? documentSession.paragraphStyles : documentSession.characterStyles
        return command && command.enabled
            && catalogue.indexOf(entry.styleName) >= 0
    }
    function quickStyleChecked(entry) {
        if (entry.styleFamily !== "ParagraphStyles")
            return false
        const command = commandRegistry.get("writer.paragraphStyle")
        return command && command.stateObserved
            && command.value === entry.styleName
    }
    function closesDocument(entry) {
        // The last Writer document view returns to the start workspace.
        return entry.uno === ".uno:CloseDoc" || entry.uno === ".uno:CloseWin"
    }
    function supported(entry) { return entry.styleName !== undefined || entry.toolbarIdentity !== undefined || entry.selectionMode !== undefined || entry.viewLayoutMode !== undefined || entry.historyCommandId !== undefined || entry.manualBreakDialog === true || entry.newWriterDocument === true || entry.recentPlaceholder === true || entry.recentDocument === true || entry.clearRecentDocuments === true || entry.languageName !== undefined || entry.viewportZoomValue !== undefined || entry.viewportZoomMode !== undefined || entry.viewportZoomDialog === true || entry.registryId !== "" || entry.uno === ".uno:AddDirect" || entry.uno === ".uno:Open" || entry.uno === ".uno:OpenFromWriter" || closesDocument(entry) || entry.uno === ".uno:Quit" || entry.uno === ".uno:Sidebar" || entry.uno === ".uno:ViewSidebarStyles" || entry.uno === ".uno:DesignerDialog" || entry.uno === ".uno:Navigator" || entry.uno === ".uno:CommandPopup" || entry.uno === ".uno:HelpIndex" || entry.uno === ".uno:OptionsTreeDialog" || entry.uno === ".uno:About" || entry.uno === ".uno:StatusBarVisible" || entry.uno === ".uno:Ruler" || entry.uno === ".uno:VRuler" || entry.uno === ".uno:HScroll" || entry.uno === ".uno:VScroll" || entry.uno === ".uno:TrackChangesBar" || entry.uno === ".uno:FullScreen" }
    function available(entry) {
        if (entry.uno === ".uno:OptionsTreeDialog") return applicationOptionsAvailable
        if (entry.styleName !== undefined) return quickStyleAvailable(entry)
        if (entry.toolbarIdentity === "find") return findToolbarAvailable
        if (entry.toolbarIdentity === "table") return tableToolbarAvailable
        if (entry.toolbarIdentity !== undefined || entry.uno === ".uno:TrackChangesBar")
            return writerToolbarsAvailable
        if (entry.newWriterDocument === true) return true
        if (entry.historyCommandId !== undefined)
            return commandRegistry.get(entry.historyCommandId).enabled
                && entry.historyEpoch === documentSession.documentEpoch
                && entry.historyGeneration === documentSession.undoRedoHistoryGeneration
                && documentSession.undoRedoHistoryKnown
        if (entry.recentPlaceholder === true) return false
        if (entry.recentDocument === true) return entry.available === true
        if (entry.clearRecentDocuments === true) return recentDocuments && recentDocuments.count > 0
        if (entry.selectionMode !== undefined)
            return documentSession.selectionModeAvailable
        if (entry.viewLayoutMode !== undefined)
            return documentSession.viewLayoutAvailable
        if (entry.manualBreakDialog === true) {
            const page = commandRegistry.get("writer.pageBreak")
            const line = commandRegistry.get("writer.lineBreak")
            const column = commandRegistry.get("writer.columnBreak")
            return (page && page.enabled) || (line && line.enabled)
                    || (column && column.enabled)
        }
        if (entry.uno === ".uno:Sidebar") return sidebarAvailable
        if (entry.uno === ".uno:ViewSidebarStyles" || entry.uno === ".uno:DesignerDialog")
            return writerToolbarsAvailable && sidebarAvailable
        if (entry.uno === ".uno:Navigator") return navigatorAvailable
        if (entry.uno === ".uno:StatusBarVisible") return statusBarToggleAvailable
        if (entry.uno === ".uno:Ruler") return rulerToggleAvailable
        if (entry.uno === ".uno:VRuler") return verticalRulerToggleAvailable
        if (entry.uno === ".uno:HScroll" || entry.uno === ".uno:VScroll")
            return scrollbarToggleAvailable
        if (entry.uno === ".uno:FullScreen") return fullScreenAvailable
        if (entry.viewportZoomMode === "whole-page")
            return viewportWholePageAvailable
        if (entry.viewportZoomMode === "optimal")
            return viewportOptimalAvailable
        if (entry.viewportZoomValue !== undefined ||
                entry.viewportZoomMode === "page-width" ||
                entry.viewportZoomDialog === true)
            return viewportZoomAvailable
        return entry.languageName !== undefined ? documentSession.languageSelectionAvailable : supported(entry) && (!closesDocument(entry) || documentSession.ready)
    }
    function glyph(entry) {
        if (entry.registryId) return LmTheme.glyph(commandRegistry.get(entry.registryId).icon)
        const marks = {".uno:AddDirect":"+", ".uno:OpenFromWriter":"↗", ".uno:ExportDirectToPDF":"PDF", ".uno:Print":"▣", ".uno:PrintPreview":"▤", ".uno:FormatPaintbrush":"▰", ".uno:InsertTable":"▦", ".uno:InsertGraphic":"▧", ".uno:HyperlinkDialog":"↗", ".uno:ControlCodes":"¶"}
        return marks[entry.uno] || entry.label.replace(/[^A-Za-z]/g, "").slice(0,2)
    }
    // Keep the one-argument activation contract used by existing toolbar,
    // test and accessibility callers.  Delegate-specific cascade context is
    // an internal presentation detail.
    function activate(entry) {
        activateFrom(entry, null, false)
    }
    function activateFrom(entry, sourceItem, cascadeEntry) {
        if (root.imageContext && !currentImageContext(root.imageContext, entry)) {
            referenceMenu.close()
            return
        }
        if (entry.children) {
            root.cancelDesktopSubmenuHover(sourceItem)
            root.cancelNestedSubmenuHover(sourceItem)
            if (!cascadeEntry && openDesktopCascade(entry, sourceItem))
                return
            if (cascadeEntry && openNestedCascade(entry, sourceItem)) {
                return
            }
            ancestors = ancestors.concat([{items:currentItems,title:menuTitle}])
            currentItems = resolveEntries(entry.children)
            menuTitle = translatedReferenceMenuLabel(entry)
            resetMenuViewport(true)
            return
        }
        if (entry.recentDocument === true) {
            if (!entry.available) return
            const target = entry.recentUrl
            afterMenuClose = function() { root.recentDocumentRequested(target) }
            referenceMenu.close()
            return
        }
        if (entry.clearRecentDocuments === true) {
            afterMenuClose = function() { root.clearRecentDocumentsRequested() }
            referenceMenu.close()
            return
        }
        if (entry.newWriterDocument === true) {
            afterMenuClose = function() { root.newDocumentRequested() }
            referenceMenu.close()
            return
        }
        if (entry.historyCommandId !== undefined) {
            const commandId = entry.historyCommandId
            const steps = entry.historySteps
            const epoch = entry.historyEpoch
            const generation = entry.historyGeneration
            returnToDocument = documentSession.ready
            afterMenuClose = function() {
                if (documentSession.documentEpoch === epoch
                        && documentSession.undoRedoHistoryGeneration === generation)
                    documentSession.applyUndoRedoHistory(
                        commandId, steps, epoch, generation)
            }
            referenceMenu.close()
            return
        }
        if (entry.selectionMode !== undefined) {
            const mode = entry.selectionMode
            const epoch = documentSession.documentEpoch
            returnToDocument = documentSession.ready
            afterMenuClose = function() {
                if (documentSession.documentEpoch === epoch)
                    documentSession.setSelectionMode(mode, epoch)
            }
            referenceMenu.close()
            return
        }
        if (entry.viewLayoutMode !== undefined) {
            const mode = entry.viewLayoutMode
            const epoch = documentSession.documentEpoch
            returnToDocument = documentSession.ready
            afterMenuClose = function() {
                if (documentSession.documentEpoch === epoch)
                    documentSession.setViewLayoutMode(mode, epoch)
            }
            referenceMenu.close()
            return
        }
        if (entry.manualBreakDialog === true) {
            const epoch = documentSession.documentEpoch
            afterMenuClose = function() {
                if (documentSession.documentEpoch === epoch)
                    root.manualBreakRequested(epoch)
            }
            referenceMenu.close()
            return
        }
        if (entry.languageName !== undefined) {
            const epoch = documentSession.documentEpoch
            const generation = documentSession.textContextGeneration
            returnToDocument = true
            afterMenuClose = function() {
                if (documentSession.documentEpoch === epoch && documentSession.textContextGeneration === generation)
                    documentSession.setLanguage(entry.languageScope, entry.languageName, epoch, generation)
            }
            referenceMenu.close()
            return
        }
        if (entry.styleName !== undefined) {
            if (!quickStyleAvailable(entry)) return
            const styleName = entry.styleName
            const styleFamily = entry.styleFamily
            const epoch = documentSession.documentEpoch
            const generation = documentSession.textContextGeneration
            returnToDocument = true
            const applyStyle = function() {
                if (documentSession.documentEpoch !== epoch
                        || documentSession.textContextGeneration !== generation)
                    return
                if (styleFamily === "ParagraphStyles")
                    root.paragraphStyleRequested(styleName)
                else if (styleFamily === "CharacterStyles")
                    root.characterStyleRequested(styleName)
            }
            if (!referenceMenu.visible) applyStyle()
            else {
                afterMenuClose = applyStyle
                referenceMenu.close()
            }
            return
        }
        if (entry.viewportZoomValue !== undefined ||
                entry.viewportZoomMode === "page-width" ||
                entry.viewportZoomMode === "whole-page" ||
                entry.viewportZoomMode === "optimal") {
            const epoch = documentSession.documentEpoch
            const zoom = entry.viewportZoomValue
            const pageWidth = entry.viewportZoomMode === "page-width"
            const wholePage = entry.viewportZoomMode === "whole-page"
            const optimal = entry.viewportZoomMode === "optimal"
            returnToDocument = wholePage ? viewportWholePageAvailable
                : optimal ? viewportOptimalAvailable : viewportZoomAvailable
            afterMenuClose = function() {
                if (documentSession.documentEpoch !== epoch ||
                        (wholePage ? !root.viewportWholePageAvailable
                         : optimal ? !root.viewportOptimalAvailable
                                   : !root.viewportZoomAvailable))
                    return
                if (wholePage) root.viewportWholePageRequested()
                else if (optimal) root.viewportOptimalRequested()
                else if (pageWidth) root.viewportPageWidthRequested()
                else root.viewportZoomRequested(zoom)
            }
            referenceMenu.close()
            return
        }
        if (entry.viewportZoomDialog === true) {
            const epoch = documentSession.documentEpoch
            afterMenuClose = function() {
                if (documentSession.documentEpoch === epoch &&
                        root.viewportZoomAvailable)
                    root.viewportZoomDialogRequested()
            }
            referenceMenu.close()
            return
        }
        if (entry.toolbarIdentity !== undefined) {
            const toolbarIdentity = entry.toolbarIdentity
            const toolbarEpoch = documentSession.documentEpoch
            returnToDocument = documentSession.ready
            const toggleToolbar = function() {
                if (toolbarIdentity === "find" && root.findToolbarAvailable)
                    root.findToolbarVisibilityRequested(!root.findToolbarVisible)
                else if (toolbarIdentity === "standard")
                    root.standardToolbarVisible = !root.standardToolbarVisible
                else if (toolbarIdentity === "formatting" && toolbarEpoch === documentSession.documentEpoch) {
                    if (root.readOnlyWriter)
                        root.readOnlyFormattingEpoch = root.formattingToolbarDisplayed ? -1 : toolbarEpoch
                    else
                        root.formattingToolbarVisible = !root.formattingToolbarVisible
                }
                else if (toolbarIdentity === "table" && root.tableToolbarAvailable) {
                    root.tableToolbarVisibility = root.tableToolbarActive
                        ? LmClassicChrome.TableToolbarHidden
                        : root.tableToolbarOutsideContext ? LmClassicChrome.TableToolbarShown
                                                          : LmClassicChrome.TableToolbarAutomatic
                } else if (toolbarIdentity === "track-changes")
                    root.trackChangesToolbarVisible =
                        !root.trackChangesToolbarVisible
            }
            if (!referenceMenu.visible) toggleToolbar()
            else {
                afterMenuClose = toggleToolbar
                referenceMenu.close()
            }
            return
        }
        if (entry.uno === ".uno:StatusBarVisible" || entry.uno === ".uno:Ruler"
                || entry.uno === ".uno:VRuler" || entry.uno === ".uno:HScroll" || entry.uno === ".uno:VScroll") {
            returnToDocument = documentSession.ready
            const statusBar = entry.uno === ".uno:StatusBarVisible"
            const horizontalScrollbar = entry.uno === ".uno:HScroll"
            const verticalScrollbar = entry.uno === ".uno:VScroll"
            const verticalRuler = entry.uno === ".uno:VRuler"
            afterMenuClose = function() {
                if (statusBar) root.statusBarVisibilityRequested()
                else if (horizontalScrollbar)
                    root.horizontalScrollbarVisibilityRequested()
                else if (verticalScrollbar)
                    root.verticalScrollbarVisibilityRequested()
                else if (verticalRuler)
                    root.verticalRulerVisibilityRequested()
                else root.rulerVisibilityRequested()
            }
            referenceMenu.close()
            return
        }
        if (entry.uno === ".uno:TrackChangesBar") {
            if (!referenceMenu.visible) {
                trackChangesToolbarVisible = !trackChangesToolbarVisible
                return
            }
            afterMenuClose = function() {
                root.trackChangesToolbarVisible = !root.trackChangesToolbarVisible
            }
            referenceMenu.close()
            return
        }
        if (entry.uno === ".uno:FullScreen") {
            if (!referenceMenu.visible) {
                fullScreenRequested()
                return
            }
            afterMenuClose = function() { root.fullScreenRequested() }
            referenceMenu.close()
            return
        }
        if (entry.uno === ".uno:HelpIndex") {
            if (!referenceMenu.visible) {
                helpRequested()
                return
            }
            afterMenuClose = function() { root.helpRequested() }
            referenceMenu.close()
            return
        }
        if (entry.uno === ".uno:OptionsTreeDialog") {
            if (!referenceMenu.visible) {
                optionsRequested()
                return
            }
            afterMenuClose = () => root.optionsRequested()
            referenceMenu.close()
            return
        }
        if (entry.uno === ".uno:About") {
            if (!referenceMenu.visible) {
                aboutRequested()
                return
            }
            afterMenuClose = function() { root.aboutRequested() }
            referenceMenu.close()
            return
        }
        if (!referenceMenu.visible) {
            if (entry.registryId) commandRegistry.trigger(entry.registryId)
            else if (entry.uno === ".uno:AddDirect") newDocumentRequested()
            else if (entry.uno === ".uno:Open" || entry.uno === ".uno:OpenFromWriter") openRequested()
            else if (closesDocument(entry)) closeDocumentRequested()
            else if (entry.uno === ".uno:Quit") quitRequested()
            else if (entry.uno === ".uno:Sidebar") sidebarRequested()
            else if (entry.uno === ".uno:ViewSidebarStyles" ||
                     entry.uno === ".uno:DesignerDialog") stylesRequested()
            else if (entry.uno === ".uno:Navigator") navigatorRequested()
            else if (entry.uno === ".uno:CommandPopup") commandPaletteRequested()
            return
        }
        if (entry.registryId) {
            const command = commandRegistry.get(entry.registryId)
            const id = entry.registryId
            returnToDocument = command && command.enabled
                && (command.category === "Character" || command.category === "Paragraph" || command.category === "Styles" || command.category === "Table" || command.category === "Image" || command.category === "Review" || command.id === "edit.pasteUnformatted" || command.id === "view.formattingMarks" || command.id === "writer.spellOnline" || command.id === "writer.onlineAutoFormat" || command.id === "writer.pageBreak" || command.id === "writer.lineBreak" || command.id === "writer.columnBreak" || command.id === "writer.nonBreakingSpace" || command.id === "writer.nonBreakingHyphen" || command.id === "writer.softHyphen" || command.id === "writer.insertPageNumberField" || command.id === "writer.insertPageCountField" || command.id === "writer.insertFixedDateField" || command.id === "writer.insertTitleField" || command.id === "writer.insertFootnote" || command.id === "writer.insertEndnote" || command.id === "writer.insertPlainTextContentControl" || command.id === "writer.insertBookmark" || command.id === "writer.insertSection" || command.id === "writer.editSections" || command.id === "writer.insertHyperlink" || command.id === "writer.insertReference" || command.id === "writer.insertSpecialCharacter" || command.id === "writer.insertTableOfContents" || command.id === "writer.insertIndexEntry" || command.id === "writer.insertTableCaption" || command.id === "writer.updateTableOfContents" || command.id === "writer.updateFields" || command.id === "writer.updateSelectedField" || command.id === "writer.insertFormulaObject" || command.id === "writer.insertComment" || command.id === "writer.deleteComment")
            // Mutating dispatch is deferred until popup focus is restored.
            // Never apply that captured action to a document opened in between.
            const epoch = documentSession.documentEpoch
            const sidebarSpacingEpoch = root.currentMenuIsSidebarLineSpacing
                ? referenceMenu.sidebarSpacingEpoch : null
            const imageContext = root.imageContext
            afterMenuClose = function() {
                if (imageContext && !currentImageContext(imageContext, entry)) return
                if (sidebarSpacingEpoch !== null && documentSession.documentEpoch !== sidebarSpacingEpoch)
                    return
                if ((!id.startsWith("writer.changeCase") && !id.startsWith("writer.imageArrange") && !id.startsWith("writer.imageAlign") && !id.startsWith("writer.list") && !id.startsWith("writer.tableCellVert") && id !== "writer.tableDistributeRows" && id !== "edit.pasteUnformatted" && id !== "view.formattingMarks" && id !== "writer.spellOnline" && id !== "writer.onlineAutoFormat" && id !== "writer.pageBreak" && id !== "writer.lineBreak" && id !== "writer.columnBreak" && id !== "writer.nonBreakingSpace" && id !== "writer.nonBreakingHyphen" && id !== "writer.softHyphen" && id !== "writer.insertPageNumberField" && id !== "writer.insertPageCountField" && id !== "writer.insertFixedDateField" && id !== "writer.insertTitleField" && id !== "writer.insertFootnote" && id !== "writer.insertEndnote" && id !== "writer.insertPlainTextContentControl" && id !== "writer.insertBookmark" && id !== "writer.insertSection" && id !== "writer.editSections" && id !== "writer.insertHyperlink" && id !== "writer.insertReference" && id !== "writer.insertSpecialCharacter" && id !== "writer.insertTableOfContents" && id !== "writer.insertIndexEntry" && id !== "writer.insertTableCaption" && id !== "writer.updateTableOfContents" && id !== "writer.updateFields" && id !== "writer.updateSelectedField" && id !== "writer.insertFormulaObject" && id !== "writer.insertComment" && id !== "writer.deleteComment" && id !== "writer.tableSplitTable" && id !== "writer.textToTable" && id !== "writer.tableToText" && id !== "writer.sortSelection" && id !== "writer.tableSort" && id !== "writer.wordCount" && id !== "writer.spellingGrammar" && id !== "file.documentProperties" && id !== "writer.paragraphDialog" && id !== "writer.pageColumns" && id !== "writer.characterDialog" && id !== "writer.imageAnchorParagraph" && id !== "writer.imageAnchorCharacter" && id !== "writer.imageAnchorAsCharacter" && id !== "writer.shadow" && id !== "writer.outlineFont" && id !== "writer.reinstateTrackedChange") || documentSession.documentEpoch === epoch)
                    commandRegistry.trigger(id)
            }
        }
        else if (entry.uno === ".uno:AddDirect") afterMenuClose = function() { root.newDocumentRequested() }
        else if (entry.uno === ".uno:Open" || entry.uno === ".uno:OpenFromWriter") afterMenuClose = function() { root.openRequested() }
        else if (closesDocument(entry)) afterMenuClose = function() { root.closeDocumentRequested() }
        else if (entry.uno === ".uno:Quit") {
            // Restore the editor before the close request can open protection.
            returnToDocument = documentSession.ready
            afterMenuClose = function() { root.quitRequested() }
        }
        else if (entry.uno === ".uno:Sidebar") afterMenuClose = function() { root.sidebarRequested() }
        else if (entry.uno === ".uno:ViewSidebarStyles" ||
                 entry.uno === ".uno:DesignerDialog") afterMenuClose = function() { root.stylesRequested() }
        else if (entry.uno === ".uno:Navigator") afterMenuClose = function() { root.navigatorRequested() }
        else if (entry.uno === ".uno:CommandPopup") afterMenuClose = function() { root.commandPaletteRequested() }
        referenceMenu.close()
    }
    Popup {
        id: tableQuickPopup
        objectName: "classicTableQuickPopup"
        parent: Overlay.overlay
        property double requestEpoch: -1
        property int selectedColumns: 0
        property int selectedRows: 0
        property bool restoreDocumentFocus: false
        property var afterClose: null
        readonly property int cellSize: 15
        readonly property int columnCount: 10
        readonly property int rowCount: 15
        readonly property bool selectionValid: selectedColumns > 0
                                                && selectedRows > 0
        readonly property QtObject command: commandRegistry.get("writer.insertTable")
        width: columnCount * cellSize + 16
        height: rowCount * cellSize + LmTheme.controlHeight * 2 + 24
        x: Math.max(12, Math.min(parent.width - width - 12,
                                 root.tableQuickAnchor
                                 ? root.tableQuickAnchor.mapToItem(
                                       parent,
                                       root.tableQuickAnchor.width - width,
                                       0).x
                                 : 12))
        y: Math.max(12, Math.min(parent.height - height - 12,
                                 root.tableQuickAnchor
                                 ? root.tableQuickAnchor.mapToItem(
                                       parent, 0,
                                       root.tableQuickAnchor.height).y
                                 : 12))
        padding: 8
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        background: Rectangle {
            color: LmTheme.surface
            border.color: LmTheme.border
            radius: LmTheme.radius
        }
        function closeAndInsert() {
            if (!selectionValid || !command || !command.enabled) return
            const rows = selectedRows
            const columns = selectedColumns
            const epoch = requestEpoch
            restoreDocumentFocus = true
            afterClose = function() {
                if (documentSession.documentEpoch === epoch)
                    documentSession.insertTable(rows, columns, epoch)
            }
            close()
        }
        function closeAndShowDialog() {
            const epoch = requestEpoch
            restoreDocumentFocus = false
            afterClose = function() {
                if (documentSession.documentEpoch === epoch)
                    commandRegistry.trigger("writer.insertTable")
            }
            close()
        }
        function moveSelection(horizontal, vertical) {
            let columns = selectedColumns
            let rows = selectedRows
            if (horizontal > 0) {
                if (columns >= columnCount) {
                    closeAndShowDialog()
                    return
                }
                columns += 1
                if (rows === 0) rows = 1
            } else if (horizontal < 0) {
                if (columns <= 1) {
                    close()
                    return
                }
                columns -= 1
            }
            if (vertical > 0) {
                if (rows >= rowCount) {
                    closeAndShowDialog()
                    return
                }
                rows += 1
                if (columns === 0) columns = 1
            } else if (vertical < 0) {
                if (rows <= 1) {
                    close()
                    return
                }
                rows -= 1
            }
            selectedColumns = columns
            selectedRows = rows
        }
        onOpened: tableQuickGrid.forceActiveFocus()
        onClosed: {
            root.cancelDesktopSubmenuHover(root.pendingDesktopHoverAnchor)
            const action = afterClose
            afterClose = null
            if (restoreDocumentFocus) root.formattingCompleted()
            else if (root.tableQuickAnchor) root.tableQuickAnchor.forceActiveFocus()
            restoreDocumentFocus = false
            if (action) Qt.callLater(action)
        }
        Connections {
            target: documentSession
            function onChanged() {
                if (tableQuickPopup.visible
                        && (documentSession.documentEpoch
                            !== tableQuickPopup.requestEpoch
                            || !tableQuickPopup.command
                            || !tableQuickPopup.command.enabled))
                    tableQuickPopup.close()
            }
        }
        contentItem: Column {
            spacing: 6
            FocusScope {
                id: tableQuickGrid
                objectName: "classicTableQuickGrid"
                width: tableQuickPopup.columnCount * tableQuickPopup.cellSize
                height: tableQuickPopup.rowCount * tableQuickPopup.cellSize
                activeFocusOnTab: true
                Accessible.role: Accessible.Table
                Accessible.name: tableQuickPopup.selectionValid
                    ? qsTr("Insert %1 × %2 table")
                          .arg(tableQuickPopup.selectedColumns)
                          .arg(tableQuickPopup.selectedRows)
                    : qsTr("Choose table size")
                Accessible.description: qsTr("10 columns by 15 rows; use arrow keys and Enter")
                Keys.onLeftPressed: event => {
                    tableQuickPopup.moveSelection(-1, 0)
                    event.accepted = true
                }
                Keys.onRightPressed: event => {
                    tableQuickPopup.moveSelection(1, 0)
                    event.accepted = true
                }
                Keys.onUpPressed: event => {
                    tableQuickPopup.moveSelection(0, -1)
                    event.accepted = true
                }
                Keys.onDownPressed: event => {
                    tableQuickPopup.moveSelection(0, 1)
                    event.accepted = true
                }
                Keys.onReturnPressed: event => {
                    if (!event.isAutoRepeat) tableQuickPopup.closeAndInsert()
                    event.accepted = true
                }
                Keys.onEnterPressed: event => {
                    if (!event.isAutoRepeat) tableQuickPopup.closeAndInsert()
                    event.accepted = true
                }
                Grid {
                    anchors.fill: parent
                    columns: tableQuickPopup.columnCount
                    spacing: 0
                    Repeater {
                        model: tableQuickPopup.columnCount
                               * tableQuickPopup.rowCount
                        delegate: Rectangle {
                            required property int index
                            readonly property int tableColumn:
                                index % tableQuickPopup.columnCount + 1
                            readonly property int tableRow:
                                Math.floor(index
                                           / tableQuickPopup.columnCount) + 1
                            objectName: "classicTableQuickCell-"
                                        + tableColumn + "-" + tableRow
                            width: tableQuickPopup.cellSize
                            height: tableQuickPopup.cellSize
                            color: tableColumn
                                       <= tableQuickPopup.selectedColumns
                                   && tableRow
                                       <= tableQuickPopup.selectedRows
                                   ? LmTheme.selected : LmTheme.surface
                            border.color: LmTheme.border
                            border.width: 1
                            Accessible.ignored: true
                            MouseArea {
                                anchors.fill: parent
                                hoverEnabled: true
                                enabled: tableQuickPopup.command
                                         && tableQuickPopup.command.enabled
                                onEntered: {
                                    tableQuickPopup.selectedColumns
                                            = parent.tableColumn
                                    tableQuickPopup.selectedRows
                                            = parent.tableRow
                                }
                                onReleased: tableQuickPopup.closeAndInsert()
                            }
                        }
                    }
                }
            }
            Text {
                objectName: "classicTableQuickSize"
                width: parent.width
                height: LmTheme.controlHeight
                text: tableQuickPopup.selectionValid
                    ? qsTr("%1 × %2 table")
                          .arg(tableQuickPopup.selectedColumns)
                          .arg(tableQuickPopup.selectedRows)
                    : qsTr("Choose table size")
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                color: LmTheme.text
                font.pixelSize: LmTheme.bodySize
            }
            LmButton {
                classicStyle: root.presentation
                objectName: "classicTableQuickMoreOptions"
                width: parent.width
                height: LmTheme.controlHeight
                text: qsTr("More Options...")
                enabled: tableQuickPopup.command
                         && tableQuickPopup.command.enabled
                Accessible.name: qsTr("More table options")
                Accessible.description: qsTr("Open the full Insert Table dialog")
                onClicked: tableQuickPopup.closeAndShowDialog()
            }
        }
    }
    Column {
        anchors.fill: parent; spacing: 0
        Row {
            objectName: "classicMenubar"; width: parent.width; height: root.menubarHeight; spacing: 2
            LmButton {
                classicStyle: root.presentation
                objectName: "classicCollapsedMenu"; visible: root.narrow; text: qsTr("Menus")
                flatWhenIdle: true
                labelFont: root.presentation.menuFont
                height: root.menubarControlHeight
                anchors.verticalCenter: parent.verticalCenter
                onClicked: root.openMenu(root.menus, root.startCenter ? text : qsTr("Writer menus"), this)
            }
            Repeater {
                id: desktopMenuRepeater
                // Keep the menu buttons alive while changing modules. A
                // context switch can occur while a popup still owns focus.
                model: root.narrow ? 0 : Official.data.menu.length
                delegate: LmButton {
                    classicStyle: root.presentation
                    required property int index
                    objectName: "classic-menu-" + index
                    visible: index < root.menus.length
                    flatWhenIdle: true
                    text: root.menuNames[index] ?? ""
                    labelFont: root.presentation.menuFont
                    height: root.menubarControlHeight
                    anchors.verticalCenter: parent.verticalCenter
                    onClicked: root.openMenu(root.menus[index].children, text, this)
                    onHoveredChanged: if (hovered)
                        root.switchDesktopMenu(index, true)
                }
            }
        }
        Repeater {
            id: desktopToolbarRepeater
            model: root.toolbarBands()
            delegate: ToolbarBand {}
        }
    }
    ToolbarBand {
        id: tableBand
        parent: root.tableToolbarDock || root
        index: desktopToolbarRepeater.count
        modelData: root.tableToolbarEntries()
    }
    component ToolbarBand: Item {
        id: toolbarBand
        required property var modelData
        required property int index
        readonly property int classicFocusBand: index
        readonly property bool frameBand: index === 1 && root.frameToolbarActive
        readonly property bool tableBand: index === desktopToolbarRepeater.count
        readonly property bool rowVisible: tableBand ? root.tableToolbarActive
            : root.writerToolbarsAvailable
              && (index === 0 ? root.standardToolbarVisible
                  : index === 1 ? (root.formattingToolbarDisplayed || frameBand)
                  : root.trackChangesToolbarVisible)
        readonly property bool compactFormatting: root.presentation.compactFields && index === 1
        visible: rowVisible
        width: tableBand && root.tableToolbarDock ? root.tableToolbarDock.width : root.width
        height: rowVisible ? root.toolbarBandHeight : 0
        clip: true
        readonly property bool overflowed: toolbarRow.width > width
        function keyboardStops() {
            const stops = []
            for (let i = 0; i < toolbarRepeater.count; ++i) {
                const loader = toolbarRepeater.itemAt(i)
                if (!loader || loader.clipped || loader.entry.separator || !loader.item)
                    continue
                const target = loader.item.toolbarFocusItem || loader.item
                // An editable ComboBox is one Tab stop. Its explicit
                // pane entry is the field inside that control.
                if (target.visible && target.enabled
                        && (target !== loader.item || target.activeFocusOnTab))
                    stops.push({item: target, group: loader.item})
            }
            if (overflowButton.visible && overflowButton.enabled)
                stops.push({item: overflowButton, group: overflowButton})
            return stops
        }
        function focusFirstControl() {
            const first = keyboardStops()[0]
            if (!first)
                return false
            first.item.forceActiveFocus(Qt.ShortcutFocusReason)
            return true
        }
        Keys.onPressed: event => {
            if (!root.desktopToolbarKeyboardNavigation || root.narrow)
                return
            if (index < 2 && !frameBand && event.matches(StandardKey.Save)) {
                event.accepted = true
                if (!event.isAutoRepeat)
                    commandRegistry.trigger("file.save")
                return
            }
            if ((index > 1 && !tableBand) || event.modifiers !== Qt.NoModifier)
                return
            if (event.key === Qt.Key_Escape) {
                root.formattingCompleted()
                event.accepted = true
                return
            }
            const key = event.key
            const horizontalArrow = key === Qt.Key_Left || key === Qt.Key_Right
            const standardEdge = index === 0 && (key === Qt.Key_Home || key === Qt.Key_End)
            if (!horizontalArrow && !standardEdge)
                return
            const stops = keyboardStops()
            let current = -1
            // The primary and arrow of a split control share a stop.
            for (let item = toolbarBand.Window.window?.activeFocusItem;
                    item && item !== toolbarBand && current < 0; item = item.parent)
                current = stops.findIndex(stop => stop.group === item)
            // An editable Formatting combo owns text navigation even
            // when its editor leaves a boundary key unhandled.
            if (current < 0 || stops[current].group.editable === true)
                return
            const last = stops.length - 1
            const next = key === Qt.Key_Home ? 0 : key === Qt.Key_End ? last
                         : Math.max(0, Math.min(last, current + (key === Qt.Key_Right ? 1 : -1)))
            stops[next].item.forceActiveFocus(Qt.ShortcutFocusReason)
            event.accepted = true
        }
        Flickable {
            id: bar
            property var modelData: toolbarBand.frameBand
                ? root.frameToolbarEntries() : toolbarBand.modelData
            objectName: toolbarBand.index === 0 ? "classicStandardToolbar"
                : toolbarBand.index === 1 ? (toolbarBand.frameBand ? "classicFrameToolbar" : "classicFormatToolbar")
                : toolbarBand.tableBand ? "classicTableToolbar" : "classicTrackChangesToolbar"
            Accessible.role: toolbarBand.frameBand || toolbarBand.tableBand
                ? Accessible.ToolBar : Accessible.NoRole
            Accessible.name: toolbarBand.tableBand ? qsTranslate("LibreOfficeClassicMenus", "Table")
                : toolbarBand.frameBand ? qsTr("Frame") : ""
            width: toolbarBand.width - (toolbarBand.overflowed ? overflowButton.width : 0)
            height: parent.height; clip: true
            contentWidth: toolbarRow.width; contentHeight: height
            interactive: false
            flickableDirection: Flickable.HorizontalFlick; boundsBehavior: Flickable.StopAtBounds
            function itemClipped(loader) {
                if (!loader) return false
                return loader.x < contentX || loader.x + loader.width > contentX + width
            }
            function clippedEntries() {
                const result = []
                for (let i = 0; i < toolbarRepeater.count; ++i) {
                    const loader = toolbarRepeater.itemAt(i)
                    if (loader && loader.entry && !loader.entry.separator && itemClipped(loader))
                        result.push(loader.entry)
                }
                return result
            }
            Row {
                id: toolbarRow
                // VCL advances by the item or separator width itself.
                spacing: toolbarBand.compactFormatting ? 0 : 3
                height: root.toolbarControlHeight
                anchors.verticalCenter: parent.verticalCenter
                Repeater {
                    id: toolbarRepeater
                    model: root.visibleToolbarItems(bar.modelData)
                    delegate: Loader {
                        required property var modelData
                        property var entry: modelData
                        readonly property bool clipped: bar.itemClipped(this)
                        height: root.toolbarControlHeight
                        sourceComponent: entry.separator ? separator
                            : entry.uno === ".uno:CharFontName" || entry.uno === ".uno:FontHeight" || entry.uno === ".uno:StyleApply" ? fontSelector
                            : entry.uno === ".uno:Color" ? colorSelector : tool
                        Component { id: separator; Rectangle { visible: !parent.clipped; width: 8; height: root.toolbarControlHeight; color: "transparent"; Rectangle { anchors.centerIn: parent; width: 1; height: 18; color: LmTheme.border } } }
                        Component {
                            id: fontSelector
                            LmFontSelector {
                                classicStyle: root.presentation
                                readonly property var entry: parent.entry
                                visible: !parent.clipped
                                pointSize: entry.uno === ".uno:FontHeight"
                                paragraphStyle: entry.uno === ".uno:StyleApply"
                                command: commandRegistry.get(paragraphStyle ? "writer.paragraphStyle" : pointSize ? "writer.fontSize" : "writer.fontName")
                                objectName: "classic-reference-" + entry.uno
                                width: paragraphStyle ? root.paragraphStyleSelectorWidth
                                    : pointSize ? root.fontSizeSelectorWidth
                                    : root.fontFamilySelectorWidth
                                height: root.toolbarControlHeight
                                onCompleted: root.formattingCompleted()
                            }
                        }
                        Component {
                            id: colorSelector
                            LmClassicColorPicker {
                                classicStyle: root.presentation
                                visible: !parent.clipped
                                entry: parent.entry
                                command: commandRegistry.get("writer.fontColor")
                                objectName: "classic-reference-" + entry.uno
                                onCompleted: root.formattingCompleted()
                            }
                        }
                        Component {
                            id: tool
                            Item {
                                id: toolRoot
                                readonly property var entry: parent.entry
                                readonly property QtObject command: entry.registryId ? commandRegistry.get(entry.registryId) : null
                                readonly property bool listIndent: command && command.id.indexOf("writer.indent") === 0
                                readonly property bool contextualLabel: command && (command.id.indexOf("writer.paragraphSpacing") === 0 || listIndent || command.id === "writer.clearDirectFormatting" || command.id === "writer.formatPaintbrush")
                                // These command labels use their verified
                                // Writer translations for tooltips and accessibility.
                                readonly property bool localizedOfficialLabel: command
                                    && (toolbarBand.tableBand || command.id === "writer.directionLtr"
                                        || command.id === "writer.directionRtl"
                                        || entry.uno === ".uno:ExportDirectToPDF")
                                readonly property bool dropDownOnly: entry.uno === ".uno:LineSpacing"
                                    || entry.uno === ".uno:AnchorMenu"
                                    || entry.uno === ".uno:ObjectAlign"
                                readonly property string translatedCommandLabel: command && uiLanguage.locale.length > 0
                                    ? qsTranslate("CommandLabels", command.label) : command ? command.label : ""
                                readonly property string displayLabel: {
                                    const label = root.expandProductTokens(
                                        toolbarBand.frameBand && entry.uno === ".uno:AnchorMenu"
                                        ? qsTr("Anchor Menu")
                                        : contextualLabel || localizedOfficialLabel || (toolbarBand.frameBand && command)
                                        ? translatedCommandLabel : root.translatedReferenceMenuLabel(entry))
                                    return toolbarBand.tableBand && label.endsWith("...")
                                        ? label.slice(0, -3) : label
                                }
                                readonly property bool hasDropDown: root.hasToolbarDropDown(entry)
                                readonly property bool commandEnabled: primary.enabled
                                readonly property Item toolbarFocusItem: primary.enabled ? primary : dropDown
                                readonly property bool checked: primary.checked
                                // A split ToolBox item adds its arrow allocation to the
                                // primary button. Do not shrink the 16 px Colibre icon
                                // into the primary button's horizontal padding.
                                // Compact rows keep the density minimum and add any split
                                // arrow outside the primary icon target.
                                implicitWidth: Math.max(
                                    primary.implicitWidth + (hasDropDown ? dropDown.width : 0),
                                    LmTheme.controlHeight + (root.presentation.compactFields
                                        && toolbarBand.index < 2 ? 0 : 10))
                                implicitHeight: root.toolbarControlHeight
                                width: implicitWidth
                                height: implicitHeight
                                visible: !parent.clipped
                                LmButton {
                                    classicStyle: root.presentation
                                    id: primary
                                    readonly property var entry: toolRoot.entry
                                    objectName: command ? "tool-" + command.id : "classic-reference-" + entry.uno
                                    x: 0; y: 0
                                    width: toolRoot.width - (toolRoot.hasDropDown ? dropDown.width : 0)
                                    height: toolRoot.height
                                    flatWhenIdle: true
                                    // Mouse formatting keeps the document typing target;
                                    // toolbar keyboard traversal still uses Tab focus.
                                    // A resize can clip the currently focused ToolBox
                                    // item. Keep that one focus owner stable until focus
                                    // moves; only then remove it from Tab traversal.
                                    focusPolicy: parent.parent.clipped && !activeFocus
                                        ? Qt.NoFocus : Qt.TabFocus
                                    text: entry.label
                                    icon.source: Qt.resolvedUrl("../assets/classic/colibre/" + (LmTheme.effectiveDark ? "dark/" : "light/") + (Icons.standard[entry.uno] || Icons.formatting[entry.uno] || Icons.frame[entry.uno] || Icons.changes[entry.uno] || Icons.table[entry.uno]) + ".svg")
                                    icon.width: 16; icon.height: 16
                                    horizontalPadding: toolbarBand.compactFormatting
                                        ? Math.floor((LmTheme.controlHeight - icon.width) / 2)
                                        : LmTheme.controlPadding
                                    font.pixelSize: 13
                                    enabled: entry.uno === ".uno:TrackChangesBar" ? true
                                        : toolRoot.dropDownOnly
                                        ? root.toolbarDropDownAvailable(entry)
                                        : command ? command.enabled : !!entry.children || entry.uno === ".uno:AddDirect" || entry.uno === ".uno:OpenFromWriter"
                                    checked: entry.uno === ".uno:TrackChangesBar"
                                        ? root.trackChangesToolbarVisible
                                        : command ? command.checked : false
                                    Accessible.ignored: parent.parent.clipped
                                    Accessible.checkable: entry.uno === ".uno:TrackChangesBar"
                                        || (command ? command.checkable : false)
                                    Accessible.checked: checked
                                    Accessible.description: command && command.id === "writer.insertTable" ? qsTr("Basic table at a text cursor; up to 32 rows/columns and 256 cells") : command && command.id === "writer.insertImage" ? qsTr("Embed a PNG or JPEG at the current text cursor") : command && command.id === "writer.replaceImage" ? qsTr("Replace the currently selected image with an embedded PNG or JPEG") : command && command.id.indexOf("writer.tableCellVert") === 0 ? qsTranslate("Main", "Applies an official Writer cell vertical-alignment action; current checked state is unavailable") : listIndent ? qsTr("List levels only; paragraph indent is not implemented") : ""
                                    // Official ContextLabel/TooltipLabel disambiguate
                                    // these short Label="Increase"/"Decrease" entries.
                                    Accessible.name: root.supported(entry) || entry.children
                                        ? displayLabel : qsTr("%1 — not implemented").arg(displayLabel)
                                    ToolTip.visible: hovered
                                    ToolTip.text: listIndent
                                        ? qsTr("%1 · list levels only; paragraph indent not implemented").arg(displayLabel)
                                        : root.supported(entry) || entry.children
                                        ? displayLabel : qsTr("%1 · reference slot; not implemented").arg(displayLabel)
                                    // Official ToolBox::KeyInput activates the focused item on Return.
                                    Keys.onReturnPressed: event => { if (!event.isAutoRepeat) click() }
                                    Keys.onEnterPressed: event => { if (!event.isAutoRepeat) click() }
                                    Keys.onDownPressed: event => {
                                        event.accepted = false
                                        if (entry.uno !== ".uno:OpenFromWriter" || root.narrow
                                                || !root.desktopToolbarKeyboardNavigation
                                                || event.modifiers !== Qt.NoModifier || event.isAutoRepeat
                                                || !dropDown.enabled || referenceMenu.visible)
                                            return
                                        // The primary focus target is also the Escape destination.
                                        root.openToolbarDropDown(entry, primary)
                                        event.accepted = true
                                    }
                                    onClicked: toolRoot.dropDownOnly
                                        ? root.openToolbarDropDown(entry, dropDown)
                                        : entry.children && !referenceMenu.visible
                                        ? root.openMenu(entry.children, entry.label, this)
                                        : root.activate(entry)
                                }
                                LmButton {
                                    classicStyle: root.presentation
                                    id: dropDown
                                    objectName: "classic-dropdown-" + entry.uno
                                    visible: toolRoot.hasDropDown
                                    x: toolRoot.width - width; y: 0
                                    width: Math.max(10, Math.round(LmTheme.controlHeight * 0.34))
                                    height: toolRoot.height
                                    flatWhenIdle: true
                                    leftPadding: 0; rightPadding: 0
                                    text: "▾"
                                    font.pixelSize: 8
                                    enabled: visible && root.toolbarDropDownAvailable(entry)
                                    focusPolicy: parent.parent.clipped && !activeFocus
                                        ? Qt.NoFocus : Qt.TabFocus
                                    Accessible.ignored: parent.parent.clipped || !visible
                                    Accessible.name: qsTr("%1 options").arg(toolRoot.displayLabel)
                                    Accessible.description: qsTr("Show the official toolbar options for %1").arg(toolRoot.displayLabel)
                                    ToolTip.visible: hovered
                                    ToolTip.text: Accessible.name
                                    Keys.onReturnPressed: event => { if (!event.isAutoRepeat) click() }
                                    Keys.onEnterPressed: event => { if (!event.isAutoRepeat) click() }
                                    onClicked: root.openToolbarDropDown(entry, this)
                                }
                            }
                        }
                    }
                }
            }
        }
        LmButton {
            classicStyle: root.presentation
            id: overflowButton
            objectName: toolbarBand.index === 0 ? "classicStandardOverflow"
                : toolbarBand.index === 1 ? (toolbarBand.frameBand ? "classicFrameOverflow" : "classicFormatOverflow")
                : toolbarBand.tableBand ? "classicTableOverflow" : "classicTrackChangesOverflow"
            z: 2
            anchors.right: parent.right; anchors.top: parent.top
            width: LmTheme.controlHeight; height: root.toolbarControlHeight
            visible: toolbarBand.overflowed
            readonly property bool overflowMenuOpen: referenceMenu.visible && root.menuAnchor === overflowButton
            readonly property string overflowMenuTitle: root.menuTitle
            readonly property var overflowMenuItems: root.currentItems
            flatWhenIdle: true
            text: "»"
            Accessible.name: qsTr("More commands")
            Accessible.description: qsTr("Show commands clipped by the toolbar width")
            ToolTip.visible: hovered
            ToolTip.text: qsTr("More commands")
            Keys.onReturnPressed: event => {
                if (!event.isAutoRepeat) click()
            }
            Keys.onEnterPressed: event => {
                if (!event.isAutoRepeat) click()
            }
            onClicked: {
                const items = bar.clippedEntries()
                Qt.callLater(() => {
                    if (toolbarBand.rowVisible)
                        root.openMenu(items, qsTr("More commands"), overflowButton)
                })
            }
        }
    }
    Popup {
        id: referenceMenu; objectName: "classicReferenceMenu"
        parent: Overlay.overlay
        // Preserve the narrower overflow-specific observable contract while
        // split-button popups share the same compact ToolBox presentation.
        readonly property bool toolbarOverflowPresentation: root.currentMenuIsToolbarOverflow
        readonly property bool toolbarPresentation: root.currentMenuUsesToolbarPresentation
        property bool restoreAnchorOnClose: true
        property bool restoreDocumentOnEscape: false
        property bool openedFromF10: false
        property double sidebarSpacingEpoch: -1
        // A newly shown Popup can report a transient focus loss before its
        // ListView receives focus. Only auto-close a generation that really
        // owned active focus, otherwise the menu can close on its first frame.
        property int focusedGeneration: -1
        readonly property var displayItems: cascadeMenu.visible
            ? root.rootMenuItems : root.currentItems
        readonly property bool menuHeaderVisible: !toolbarPresentation
            && (!root.documentContextMenu || root.ancestors.length > 0)
            && !root.currentMenuIsDesktopMenubarRoot
        TextMetrics {
            id: sidebarSpacingCaption
            font.pixelSize: LmTheme.bodySize
            text: root.currentMenuIsSidebarLineSpacing
                ? root.currentItems.find(item => item.uno === ".uno:SpacePara115")?.label || ""
                : ""
        }
        // The official long labels plus their shortcut column do not fit in
        // the old 280 px document-context width once the state/arrow columns
        // are represented faithfully. Keep toolbar overflow compact, while
        // giving the production text context menu the same readable scale as
        // Writer's roughly 315 px Classic menu reference.
        // The Sidebar preset caption needs room for the standard indicator,
        // arrow column and popup padding as well as the current font width.
        width: Math.min(
            root.currentMenuIsSidebarLineSpacing
                ? Math.max(180, Math.ceil(sidebarSpacingCaption.advanceWidth) + 68)
                : toolbarPresentation ? 280 : root.documentContextMenu ? 310 : 370,
            parent.width - 24)
        height: Math.min(toolbarPresentation
                         ? (toolbarOverflowPresentation
                            ? Math.min(root.toolbarOverflowMenuHeight(root.currentItems),
                                       root.toolbarOverflowMenuMaximumHeight)
                            : root.toolbarOverflowMenuHeight(root.currentItems))
                         : root.currentMenuIsRecent && !cascadeMenu.visible
                         ? root.recentDocumentMenuHeight(displayItems)
                         : root.documentContextMenu && root.ancestors.length === 0
                         ? root.textContextMenuHeight(displayItems)
                         : root.classicMenuHeight(displayItems,
                                                  menuHeaderVisible),
                         parent.height - 24)
        x: root.documentContextMenu
           ? Math.max(12, Math.min(parent.width - width - 12,
                                   root.menuPosition.x))
           : Math.max(12, Math.min(parent.width - width - 12,
                                 root.menuAnchor
                                 ? root.menuAnchor.mapToItem(
                                       parent,
                                       root.currentMenuIsSidebarLineSpacing
                                           ? (root.menuAnchor.width - width) / 2
                                           : toolbarPresentation
                                           ? root.menuAnchor.width - width : 0,
                                       0).x
                                 : 12))
        y: {
            if (root.currentMenuIsSidebarLineSpacing && root.menuAnchor) {
                const top = root.menuAnchor.mapToItem(parent, 0, 0).y
                const bottom = top + root.menuAnchor.height
                return Math.max(12, bottom + height <= parent.height - 12 ? bottom : top - height)
            }
            return root.documentContextMenu
                ? Math.max(12, Math.min(parent.height - height - 12,
                                        root.menuPosition.y))
                : Math.max(12, Math.min(parent.height - height - 12,
                                 toolbarPresentation && root.menuAnchor
                                 ? root.menuAnchor.mapToItem(
                                       parent, 0, root.menuAnchor.height).y
                                 : root.mapToItem(
                                       parent, 0,
                                       LmTheme.controlHeight + 8).y))
        }
        Connections {
            target: referenceMenu.visible && root.currentMenuIsSidebarLineSpacing
                ? root.menuAnchor : null
            function onVisibleChanged() {
                if (target.visible)
                    return
                referenceMenu.restoreAnchorOnClose = false
                referenceMenu.close()
            }
        }
        Connections {
            target: documentSession
            enabled: referenceMenu.visible && root.currentMenuIsSidebarLineSpacing
            function onChanged() {
                if (documentSession.ready && documentSession.documentEpoch === referenceMenu.sidebarSpacingEpoch)
                    return
                referenceMenu.restoreAnchorOnClose = false
                referenceMenu.close()
            }
        }
        padding: 8
        // While the side cascade is open it owns pointer-outside dismissal;
        // otherwise the parent would treat a click inside the child popup as
        // outside and close before the command can activate.
        closePolicy: cascadeMenu.visible ? Popup.NoAutoClose
                                         : Popup.CloseOnEscape | Popup.CloseOnPressOutside
        background: Rectangle {
            color: root.presentation.menuSurface
            radius: root.presentation.controlRadius
            border.color: root.presentation.controlBorder
        }
        onOpened: {
            restoreAnchorOnClose = true
            root.resetMenuViewport(true, openedFromF10 || root.keyboardOpenRecent ? -1 : 0)
            if (activeFocus)
                focusedGeneration = root.menuOpenGeneration
        }
        onActiveFocusChanged: {
            if (activeFocus) {
                focusedGeneration = root.menuOpenGeneration
            } else if (visible && !cascadeMenu.visible &&
                       focusedGeneration === root.menuOpenGeneration) {
                const generation = root.menuOpenGeneration
                Qt.callLater(() => {
                    if (referenceMenu.visible && !referenceMenu.activeFocus
                            && !cascadeMenu.visible
                            && root.menuOpenGeneration === generation) {
                        referenceMenu.restoreAnchorOnClose = false
                        referenceMenu.close()
                    }
                })
            }
        }
        onClosed: {
            if (cascadeMenu.visible) {
                // The parent owns command dispatch.  Restore its root model
                // synchronously before a deferred command can open another
                // document or the user can reopen the same menubar root.
                root.currentItems = root.rootMenuItems
                root.menuTitle = root.rootMenuTitle
                root.cascadeAncestors = []
                cascadeMenu.keepParentOnClose = true
                cascadeMenu.close()
            }
            // Closing restores menu focus. Dispatch only afterwards so a new
            // modal picker keeps its own keyboard focus and Escape handling.
            const action = root.afterMenuClose
            root.afterMenuClose = null
            if (root.returnToDocument) root.formattingCompleted()
            else if (restoreAnchorOnClose && root.menuAnchor)
                root.menuAnchor.forceActiveFocus()
            restoreAnchorOnClose = true
            restoreDocumentOnEscape = false
            openedFromF10 = false
            focusedGeneration = -1
            root.dismissedCascadeAnchor = null
            root.returnToDocument = false
            root.documentContextMenu = false
            root.imageContext = null
            if (action) {
                const generation = root.menuOpenGeneration
                Qt.callLater(() => {
                    if (root.menuOpenGeneration === generation)
                        action()
                })
            }
        }
        contentItem: ColumnLayout {
            spacing: referenceMenu.menuHeaderVisible ? LmTheme.spacing : 0
            RowLayout {
                objectName: "classicMenuHeader"
                visible: referenceMenu.menuHeaderVisible
                Layout.fillWidth: true
                Layout.preferredHeight: visible ? implicitHeight : 0
                Layout.maximumHeight: Layout.preferredHeight
                LmButton { classicStyle: root.presentation; text: "‹"; Accessible.name: qsTr("Back"); visible: root.ancestors.length > 0; onClicked: { const previous = root.ancestors[root.ancestors.length - 1]; root.ancestors = root.ancestors.slice(0,-1); root.currentItems = previous.items; root.menuTitle = previous.title; root.resetMenuViewport(true) } }
                Text { Layout.fillWidth: true; text: root.menuTitle; font.bold: true; color: LmTheme.text; elide: Text.ElideRight }
                LmButton { classicStyle: root.presentation; text: "×"; Accessible.name: qsTr("Close menu"); onClicked: referenceMenu.close() }
            }
            ListView {
                id: menuList
                objectName: cascadeMenu.visible
                    ? "classicMenuRootEntries" : "classicMenuEntries"
                Layout.fillWidth: true; Layout.fillHeight: true
                clip: true; model: referenceMenu.displayItems; reuseItems: true
                Keys.onEscapePressed: {
                    if (root.startCenter && root.currentMenuIsDesktopMenubarRoot) {
                        referenceMenu.restoreAnchorOnClose = false
                        root.afterMenuClose = () => root.startCenterMenuDismissed()
                    } else if (referenceMenu.restoreDocumentOnEscape && documentSession.ready) {
                        root.returnToDocument = true
                    }
                    referenceMenu.close()
                }
                Keys.onLeftPressed: event => {
                    if (root.switchDesktopMenuByOffset(-1, true))
                        event.accepted = true
                }
                Keys.onReturnPressed: if (currentItem && currentItem.enabled)
                    root.activateFrom(currentItem.modelData, currentItem, false)
                Keys.onRightPressed: event => {
                    if (currentIndex >= 0 && currentItem && currentItem.enabled
                            && currentItem.modelData.children) {
                        root.activateFrom(currentItem.modelData, currentItem, false)
                        event.accepted = true
                    } else if (root.switchDesktopMenuByOffset(1, true)) {
                        event.accepted = true
                    }
                }
                Keys.onPressed: event => root.handleMenuNavigationKey(menuList, event)
                ScrollBar.vertical: ScrollBar {
                    id: rootMenuScrollbar
                    readonly property bool occupiesGutter:
                        root.currentMenuIsDesktopMenubarRoot && size < 1
                    policy: occupiesGutter ? ScrollBar.AlwaysOn : ScrollBar.AsNeeded
                }
                delegate: ClassicViewportEntry {
                    id: rootMenuEntry
                    required property var modelData
                    readonly property string entryIdentity: modelData.menuId
                        || modelData.registryId || modelData.uno
                    objectName: "classic-menu-entry-" + entryIdentity
                    width: menuList.width - (rootMenuScrollbar.occupiesGutter
                                             ? rootMenuScrollbar.width : 0)
                    height: modelData.separator ? 8 : LmTheme.rowHeight
                    leftPadding: 0
                    rightPadding: 0
                    readonly property QtObject command: modelData.registryId ? commandRegistry.get(modelData.registryId) : null
                    readonly property string translatedCommandLabel: command && uiLanguage.locale.length > 0
                        ? qsTranslate("CommandLabels", command.label) : command ? command.label : ""
                    readonly property string displayLabel: root.expandProductTokens(root.documentContextMenu
                        && modelData.contextLabel
                        ? (root.imageContext && uiLanguage.locale.length > 0
                           ? root.imageContextEntryLabel(modelData) : modelData.contextLabel)
                        : modelData.referenceLabel === true ? modelData.label
                        : command ? translatedCommandLabel : root.translatedReferenceMenuLabel(modelData))
                    checked: modelData.uno === ".uno:Sidebar" ? root.sidebarVisible
                        : modelData.uno === ".uno:StatusBarVisible" ? root.statusBarVisible
                        : modelData.uno === ".uno:Ruler" ? root.rulerVisible
                        : modelData.uno === ".uno:VRuler" ? root.verticalRulerVisible
                        : modelData.uno === ".uno:HScroll" ? root.horizontalScrollbarVisible
                        : modelData.uno === ".uno:VScroll" ? root.verticalScrollbarVisible
                        : modelData.uno === ".uno:TrackChangesBar" ? root.trackChangesToolbarVisible
                        : modelData.toolbarIdentity !== undefined
                        ? root.toolbarVisible(modelData.toolbarIdentity)
                        : modelData.viewportZoomValue !== undefined
                        ? Math.abs(root.viewportZoom - modelData.viewportZoomValue) < 0.001
                        : modelData.languageName !== undefined && modelData.languageScope === "Current"
                        ? documentSession.languageStatus === (modelData.languageName === "English (USA)" ? "English (USA);en-US" : modelData.languageName === "French (France)" ? "French (France);fr-FR" : "Chinese (simplified);zh-CN")
                        : modelData.selectionMode !== undefined
                        ? documentSession.selectionModeKnown &&
                          documentSession.selectionMode === modelData.selectionMode
                        : modelData.viewLayoutMode !== undefined
                        ? documentSession.viewLayoutKnown &&
                          documentSession.viewLayoutMode === modelData.viewLayoutMode
                        : modelData.styleName !== undefined
                        ? root.quickStyleChecked(modelData)
                        : command ? command.checked : false
                    readonly property bool menuCheckable: modelData.uno === ".uno:Sidebar" ? true
                        : modelData.uno === ".uno:StatusBarVisible" || modelData.uno === ".uno:Ruler"
                          || modelData.uno === ".uno:VRuler"
                          || modelData.uno === ".uno:HScroll" || modelData.uno === ".uno:VScroll"
                          || modelData.uno === ".uno:TrackChangesBar" ? true
                        : modelData.toolbarIdentity !== undefined ? true
                        : modelData.viewportZoomValue !== undefined ? true
                        : modelData.languageName !== undefined
                        ? modelData.languageScope === "Current"
                        : modelData.selectionMode !== undefined ? true
                        : modelData.viewLayoutMode !== undefined ? true
                        : modelData.styleName !== undefined ? true
                        : command ? command.checkable : false
                    readonly property bool radioIndicator:
                        modelData.viewportZoomValue !== undefined
                        || (modelData.languageName !== undefined
                            && modelData.languageScope === "Current")
                        || modelData.selectionMode !== undefined
                        || modelData.viewLayoutMode !== undefined
                        || modelData.styleName !== undefined
                    readonly property bool menuVisualActive: enabled
                        && !modelData.separator
                        && (hovered
                            || (referenceMenu.activeFocus
                                && (highlighted || activeFocus))
                            || (cascadeMenu.visible
                                && root.cascadeAnchor === rootMenuEntry))
                    Accessible.checkable: menuCheckable
                    Accessible.checked: checked
                    enabled: !modelData.separator
                        && (!root.imageContext || root.currentImageContext(root.imageContext, modelData))
                        && (!!modelData.children || (command ? command.enabled : root.available(modelData)))
                    onEnabledChanged: {
                        if (!enabled && referenceMenu.openedFromF10 && ListView.isCurrentItem)
                            Qt.callLater(root.advanceUnavailableKeyboardRow)
                    }
                    onClicked: root.activateFrom(modelData, this, false)
                    onHoveredChanged: {
                        if (hovered)
                            root.scheduleDesktopSubmenuHover(modelData, this)
                        else {
                            if (!cascadeMenu.visible && root.dismissedCascadeAnchor === this)
                                root.dismissedCascadeAnchor = null
                            root.cancelDesktopSubmenuHover(this)
                        }
                    }
                    Keys.onReturnPressed: if (enabled) root.activateFrom(modelData, this, false)
                    Keys.onEnterPressed: if (enabled) root.activateFrom(modelData, this, false)
                    Keys.onSpacePressed: if (enabled) root.activateFrom(modelData, this, false)
                    Keys.onRightPressed: event => {
                        event.accepted = menuList.currentIndex >= 0
                            && enabled && !!modelData.children
                        if (event.accepted)
                            root.activateFrom(modelData, this, false)
                    }
                    hoverEnabled: true
                    ToolTip.visible: hovered && !!modelData.toolTip
                    ToolTip.text: modelData.toolTip || ""
                    Accessible.ignored: modelData.separator
                    Accessible.description: root.commandAccessibleDescription(command)
                    Accessible.name: modelData.separator ? ""
                        : root.supported(modelData) || modelData.children
                        ? displayLabel : qsTr("%1 — not implemented").arg(displayLabel)
                    contentItem: ClassicMenuRow {
                        presentation: root.presentation
                        visible: !modelData.separator
                        entryIdentity: rootMenuEntry.entryIdentity
                        displayLabel: rootMenuEntry.displayLabel
                        shortcut: modelData.registryId === "writer.characterDialog"
                            ? root.characterFormatShortcut
                            : command ? command.shortcut : modelData.shortcut || ""
                        hasChildren: !!modelData.children
                        checkable: rootMenuEntry.menuCheckable
                        checked: rootMenuEntry.checked
                        radioIndicator: rootMenuEntry.radioIndicator
                        rowEnabled: rootMenuEntry.enabled
                        rowActive: rootMenuEntry.menuVisualActive
                    }
                    background: Rectangle {
                        objectName: "classic-menu-background-"
                            + rootMenuEntry.entryIdentity
                        color: rootMenuEntry.menuVisualActive
                            ? root.presentation.menuHighlight : "transparent"
                        border.color: "transparent"
                        border.width: 0
                        Rectangle {
                            visible: modelData.separator
                            anchors.centerIn: parent
                            width: parent.width
                            height: 1
                            color: LmTheme.border
                        }
                    }
                }
            }
            Text {
                objectName: "classicMenuFooter"
                Layout.fillWidth: true
                Layout.preferredHeight: visible ? implicitHeight : 0
                Layout.maximumHeight: Layout.preferredHeight
                // Disabled rows already expose implementation status through
                // their accessible label. Keep internal implementation notes
                // out of the production Classic menu surface.
                visible: false
                text: ""
                color: LmTheme.muted
                font.pixelSize: LmTheme.smallSize
                wrapMode: Text.WordWrap
            }
        }
    }
    // Use the visible ancestor menus as the logical outside-click boundary.
    // The items still cover the overlay for unchanged popup positioning.
    component CascadeParent: Item {
        id: area
        property Popup additionalAncestor: null
        parent: root.Overlay.overlay
        anchors.fill: parent
        Accessible.ignored: true
        function inside(menu: Popup, position: point): bool {
            return menu !== null && menu.visible && position.x >= menu.x
                && position.y >= menu.y && position.x < menu.x + menu.width
                && position.y < menu.y + menu.height
        }
        containmentMask: QtObject {
            function contains(position: point): bool {
                return area.inside(referenceMenu, position)
                    || area.inside(area.additionalAncestor, position)
            }
        }
    }
    CascadeParent { id: cascadeParent }
    CascadeParent { id: nestedCascadeParent; additionalAncestor: cascadeMenu }
    Popup {
        id: cascadeMenu
        objectName: "classicCascadeMenu"
        parent: cascadeParent
        z: referenceMenu.z + 1
        focus: true
        // Escape/Left are parent-navigation gestures.  An automatic outside
        // dismissal, in contrast, must close the complete menu stack.
        property bool keepParentOnClose: false
        property bool restoreAnchorOnClose: true
        property bool focusOnOpen: true
        readonly property bool menuHeaderVisible: root.cascadeAncestors.length > 0
        width: Math.min(root.documentContextMenu ? 310 : 370,
                        parent.width - 24)
        height: Math.min(root.classicMenuHeight(root.currentItems,
                                                menuHeaderVisible),
                         parent.height - 24)
        readonly property real rightSideX: referenceMenu.x
            + referenceMenu.width - 2
        x: rightSideX + width <= parent.width - 12
            ? rightSideX
            : Math.max(12, referenceMenu.x - width + 2)
        y: Math.max(12, Math.min(parent.height - height - 12,
             root.cascadeAnchor
             ? root.cascadeAnchor.mapToItem(parent, 0, 0).y - 8
             : referenceMenu.y))
        padding: 8
        closePolicy: nestedCascadeMenu.visible ? Popup.NoAutoClose
            : Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
        background: Rectangle {
            color: root.presentation.menuSurface
            radius: root.presentation.controlRadius
            border.color: root.presentation.controlBorder
        }
        onOpened: {
            keepParentOnClose = false
            restoreAnchorOnClose = true
            root.resetCascadeViewport(focusOnOpen)
        }
        onAboutToHide: {
            root.cancelNestedSubmenuHover(root.pendingNestedHoverAnchor)
            if (nestedCascadeMenu.visible)
                root.closeNestedCascade(true, false)
            // Restore the parent's active model before visible becomes false.
            // Otherwise referenceMenu.displayItems would briefly select the
            // child array and destroy the root delegate that owns focus.
            root.currentItems = root.rootMenuItems
            root.menuTitle = root.rootMenuTitle
            root.cascadeAncestors = []
        }
        onClosed: {
            const anchor = root.cascadeAnchor
            const keepParent = keepParentOnClose
            const restoreAnchor = restoreAnchorOnClose
            keepParentOnClose = false
            restoreAnchorOnClose = true
            focusOnOpen = true
            root.cascadeAnchor = null
            if (referenceMenu.visible && !keepParent) {
                referenceMenu.close()
                return
            }
            // onClosed runs after Popup's own focus restoration. Restore the
            // exact menubar entry synchronously so a subsequent document
            // focus request is not stolen by a delayed callback.
            if (referenceMenu.visible && anchor && restoreAnchor)
                anchor.forceActiveFocus()
        }
        contentItem: ColumnLayout {
            spacing: cascadeMenu.menuHeaderVisible ? LmTheme.spacing : 0
            // The child can cover its parent row while the pointer stays still.
            HoverHandler { id: cascadePointer }
            RowLayout {
                objectName: "classicCascadeMenuHeader"
                visible: cascadeMenu.menuHeaderVisible
                Layout.fillWidth: true
                Layout.preferredHeight: visible ? implicitHeight : 0
                Layout.maximumHeight: Layout.preferredHeight
                LmButton {
                    classicStyle: root.presentation
                    text: "‹"
                    Accessible.name: qsTr("Back")
                    visible: root.cascadeAncestors.length > 0
                    onClicked: {
                        const previous = root.cascadeAncestors[
                            root.cascadeAncestors.length - 1]
                        root.cascadeAncestors = root.cascadeAncestors.slice(0, -1)
                        root.currentItems = previous.items
                        root.menuTitle = previous.title
                        root.resetCascadeViewport(true)
                    }
                }
                Text {
                    Layout.fillWidth: true
                    text: root.menuTitle
                    font.bold: true
                    color: LmTheme.text
                    elide: Text.ElideRight
                }
                LmButton {
                    classicStyle: root.presentation
                    text: "×"
                    Accessible.name: qsTr("Close submenu")
                    onClicked: root.closeDesktopCascade()
                }
            }
            ListView {
                id: cascadeList
                objectName: "classicMenuEntries"
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: root.currentItems
                reuseItems: true
                Keys.onPressed: event => root.handleMenuNavigationKey(cascadeList, event)
                ScrollBar.vertical: ScrollBar {}
                Keys.onEscapePressed: event => {
                    if (root.cascadeAncestors.length > 0) {
                        const previous = root.cascadeAncestors[
                            root.cascadeAncestors.length - 1]
                        root.cascadeAncestors = root.cascadeAncestors.slice(0, -1)
                        root.currentItems = previous.items
                        root.menuTitle = previous.title
                        root.resetCascadeViewport(true)
                    } else {
                        root.closeDesktopCascade(true, true)
                    }
                    event.accepted = true
                }
                Keys.onLeftPressed: event => {
                    if (root.cascadeAncestors.length > 0) {
                        const previous = root.cascadeAncestors[
                            root.cascadeAncestors.length - 1]
                        root.cascadeAncestors = root.cascadeAncestors.slice(0, -1)
                        root.currentItems = previous.items
                        root.menuTitle = previous.title
                        root.resetCascadeViewport(true)
                    } else {
                        root.closeDesktopCascade(true, true)
                    }
                    event.accepted = true
                }
                Keys.onReturnPressed: if (currentItem && currentItem.enabled)
                    root.activateFrom(currentItem.modelData, currentItem, true)
                Keys.onRightPressed: event => {
                    if (currentItem && currentItem.enabled
                            && currentItem.modelData.children) {
                        root.activateFrom(currentItem.modelData, currentItem, true)
                        event.accepted = true
                    }
                }
                delegate: ClassicViewportEntry {
                    id: cascadeMenuEntry
                    required property var modelData
                    readonly property string entryIdentity: modelData.menuId
                        || modelData.registryId || modelData.uno
                    objectName: "classic-menu-entry-" + entryIdentity
                    width: cascadeList.width
                    height: modelData.separator ? 8 : LmTheme.rowHeight
                    leftPadding: 0
                    rightPadding: 0
                    readonly property QtObject command: modelData.registryId
                        ? commandRegistry.get(modelData.registryId) : null
                    readonly property string translatedCommandLabel:
                        command && uiLanguage.locale.length > 0
                        ? qsTranslate("CommandLabels", command.label)
                        : command ? command.label : ""
                    readonly property string displayLabel: root.expandProductTokens(
                        modelData.referenceLabel === true ? modelData.label
                        : command ? translatedCommandLabel : root.translatedReferenceMenuLabel(modelData))
                    checked: modelData.uno === ".uno:Sidebar"
                        ? root.sidebarVisible
                        : modelData.uno === ".uno:StatusBarVisible"
                        ? root.statusBarVisible
                        : modelData.uno === ".uno:Ruler"
                        ? root.rulerVisible
                        : modelData.uno === ".uno:VRuler"
                        ? root.verticalRulerVisible
                        : modelData.uno === ".uno:HScroll"
                        ? root.horizontalScrollbarVisible
                        : modelData.uno === ".uno:VScroll"
                        ? root.verticalScrollbarVisible
                        : modelData.uno === ".uno:TrackChangesBar"
                        ? root.trackChangesToolbarVisible
                        : modelData.toolbarIdentity !== undefined
                        ? root.toolbarVisible(modelData.toolbarIdentity)
                        : modelData.viewportZoomValue !== undefined
                        ? Math.abs(root.viewportZoom
                                   - modelData.viewportZoomValue) < 0.001
                        : modelData.languageName !== undefined
                          && modelData.languageScope === "Current"
                        ? documentSession.languageStatus ===
                          (modelData.languageName === "English (USA)"
                           ? "English (USA);en-US"
                           : modelData.languageName === "French (France)"
                           ? "French (France);fr-FR"
                           : "Chinese (simplified);zh-CN")
                        : modelData.selectionMode !== undefined
                        ? documentSession.selectionModeKnown
                          && documentSession.selectionMode
                             === modelData.selectionMode
                        : modelData.viewLayoutMode !== undefined
                        ? documentSession.viewLayoutKnown
                          && documentSession.viewLayoutMode
                             === modelData.viewLayoutMode
                        : modelData.styleName !== undefined
                        ? root.quickStyleChecked(modelData)
                        : command ? command.checked : false
                    readonly property bool menuCheckable:
                        modelData.uno === ".uno:Sidebar"
                        || modelData.uno === ".uno:StatusBarVisible"
                        || modelData.uno === ".uno:Ruler"
                        || modelData.uno === ".uno:VRuler"
                        || modelData.uno === ".uno:HScroll"
                        || modelData.uno === ".uno:VScroll"
                        || modelData.uno === ".uno:TrackChangesBar"
                        || modelData.toolbarIdentity !== undefined
                        || modelData.viewportZoomValue !== undefined
                        || (modelData.languageName !== undefined
                            && modelData.languageScope === "Current")
                        || modelData.selectionMode !== undefined
                        || modelData.viewLayoutMode !== undefined
                        || modelData.styleName !== undefined
                        || (command ? command.checkable : false)
                    readonly property bool radioIndicator:
                        modelData.viewportZoomValue !== undefined
                        || (modelData.languageName !== undefined
                            && modelData.languageScope === "Current")
                        || modelData.selectionMode !== undefined
                        || modelData.viewLayoutMode !== undefined
                        || modelData.styleName !== undefined
                    readonly property bool menuVisualActive: enabled
                        && !modelData.separator
                        && (hovered
                            || (cascadeMenu.focusOnOpen
                                && (highlighted || activeFocus))
                            || (nestedCascadeMenu.visible
                                && root.nestedCascadeAnchor
                                   === cascadeMenuEntry))
                    Accessible.checkable: menuCheckable
                    Accessible.checked: checked
                    enabled: !modelData.separator
                        && (!root.imageContext || root.currentImageContext(root.imageContext, modelData))
                        && (!!modelData.children
                            || (command ? command.enabled
                                        : root.available(modelData)))
                    onClicked: root.activateFrom(modelData, this, true)
                    onHoveredChanged: {
                        if (hovered)
                            root.scheduleNestedSubmenuHover(modelData, this)
                        else
                            root.cancelNestedSubmenuHover(this)
                    }
                    Keys.onReturnPressed: if (enabled)
                        root.activateFrom(modelData, this, true)
                    Keys.onEnterPressed: if (enabled)
                        root.activateFrom(modelData, this, true)
                    Keys.onSpacePressed: if (enabled)
                        root.activateFrom(modelData, this, true)
                    Keys.onRightPressed: event => {
                        if (enabled && modelData.children) {
                            root.activateFrom(modelData, this, true)
                            event.accepted = true
                        }
                    }
                    hoverEnabled: true
                    ToolTip.visible: hovered && !!modelData.toolTip
                    ToolTip.text: modelData.toolTip || ""
                    Accessible.ignored: modelData.separator
                    Accessible.description: root.commandAccessibleDescription(command)
                    Accessible.name: modelData.separator ? ""
                        : root.supported(modelData) || modelData.children
                        ? displayLabel
                        : qsTr("%1 — not implemented").arg(displayLabel)
                    contentItem: ClassicMenuRow {
                        presentation: root.presentation
                        visible: !modelData.separator
                        entryIdentity: cascadeMenuEntry.entryIdentity
                        displayLabel: cascadeMenuEntry.displayLabel
                        shortcut: command ? command.shortcut
                                          : modelData.shortcut || ""
                        hasChildren: !!modelData.children
                        checkable: cascadeMenuEntry.menuCheckable
                        checked: cascadeMenuEntry.checked
                        radioIndicator: cascadeMenuEntry.radioIndicator
                        rowEnabled: cascadeMenuEntry.enabled
                        rowActive: cascadeMenuEntry.menuVisualActive
                    }
                    background: Rectangle {
                        objectName: "classic-menu-background-"
                            + cascadeMenuEntry.entryIdentity
                        color: cascadeMenuEntry.menuVisualActive
                            ? root.presentation.menuHighlight : "transparent"
                        border.color: "transparent"
                        border.width: 0
                        Rectangle {
                            visible: modelData.separator
                            anchors.centerIn: parent
                            width: parent.width
                            height: 1
                            color: LmTheme.border
                        }
                    }
                }
            }
        }
    }
    Popup {
        id: nestedCascadeMenu
        objectName: "classicNestedCascadeMenu"
        parent: nestedCascadeParent
        z: cascadeMenu.z + 1
        focus: true
        property bool keepParentOnClose: false
        property bool restoreAnchorOnClose: true
        property bool focusOnOpen: true
        readonly property bool menuHeaderVisible:
            root.nestedCascadeAncestors.length > 0
        readonly property real rightSideX: cascadeMenu.x
            + cascadeMenu.width - 2
        readonly property real rightCapacity: parent.width - 12 - rightSideX
        // Prefer the official side-cascade direction. At a constrained
        // desktop edge, reduce only this deepest popup before reversing it
        // over an ancestor menu.
        width: rightCapacity >= 220
            ? Math.min(370, rightCapacity)
            : Math.min(370, parent.width - 24)
        height: Math.min(root.classicMenuHeight(root.nestedCascadeItems,
                                                menuHeaderVisible),
                         parent.height - 24)
        x: rightCapacity >= 220
            ? rightSideX
            : Math.max(12, cascadeMenu.x - width + 2)
        y: Math.max(12, Math.min(parent.height - height - 12,
             root.nestedCascadeAnchor
             ? root.nestedCascadeAnchor.mapToItem(parent, 0, 0).y - 8
             : cascadeMenu.y))
        padding: 8
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
        background: Rectangle {
            color: root.presentation.menuSurface
            radius: root.presentation.controlRadius
            border.color: root.presentation.controlBorder
        }
        onOpened: {
            keepParentOnClose = false
            restoreAnchorOnClose = true
            root.resetNestedCascadeViewport(focusOnOpen)
        }
        onClosed: {
            const anchor = root.nestedCascadeAnchor
            const keepParent = keepParentOnClose
            const restoreAnchor = restoreAnchorOnClose
            keepParentOnClose = false
            restoreAnchorOnClose = true
            focusOnOpen = true
            root.nestedCascadeAnchor = null
            root.nestedCascadeAncestors = []
            if (cascadeMenu.visible && !keepParent) {
                cascadeMenu.keepParentOnClose = false
                cascadeMenu.close()
                return
            }
            if (cascadeMenu.visible && anchor && restoreAnchor)
                anchor.forceActiveFocus()
        }
        contentItem: ColumnLayout {
            spacing: nestedCascadeMenu.menuHeaderVisible
                ? LmTheme.spacing : 0
            RowLayout {
                objectName: "classicNestedCascadeMenuHeader"
                visible: nestedCascadeMenu.menuHeaderVisible
                Layout.fillWidth: true
                Layout.preferredHeight: visible ? implicitHeight : 0
                Layout.maximumHeight: Layout.preferredHeight
                LmButton {
                    classicStyle: root.presentation
                    text: "‹"
                    Accessible.name: qsTr("Back")
                    visible: root.nestedCascadeAncestors.length > 0
                    onClicked: {
                        const previous = root.nestedCascadeAncestors[
                            root.nestedCascadeAncestors.length - 1]
                        root.nestedCascadeAncestors =
                            root.nestedCascadeAncestors.slice(0, -1)
                        root.nestedCascadeItems = previous.items
                        root.nestedCascadeTitle = previous.title
                        root.resetNestedCascadeViewport(true)
                    }
                }
                Text {
                    Layout.fillWidth: true
                    text: root.nestedCascadeTitle
                    font.bold: true
                    color: LmTheme.text
                    elide: Text.ElideRight
                }
                LmButton {
                    classicStyle: root.presentation
                    text: "×"
                    Accessible.name: qsTr("Close submenu")
                    onClicked: root.closeNestedCascade(true, true)
                }
            }
            ListView {
                id: nestedCascadeList
                objectName: "classicNestedMenuEntries"
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: root.nestedCascadeItems
                reuseItems: true
                Keys.onPressed: event => root.handleMenuNavigationKey(nestedCascadeList, event)
                ScrollBar.vertical: ScrollBar {}
                Keys.onEscapePressed: event => {
                    if (root.nestedCascadeAncestors.length > 0) {
                        const previous = root.nestedCascadeAncestors[
                            root.nestedCascadeAncestors.length - 1]
                        root.nestedCascadeAncestors =
                            root.nestedCascadeAncestors.slice(0, -1)
                        root.nestedCascadeItems = previous.items
                        root.nestedCascadeTitle = previous.title
                        root.resetNestedCascadeViewport(true)
                    } else {
                        root.closeNestedCascade(true, true)
                    }
                    event.accepted = true
                }
                Keys.onLeftPressed: event => {
                    if (root.nestedCascadeAncestors.length > 0) {
                        const previous = root.nestedCascadeAncestors[
                            root.nestedCascadeAncestors.length - 1]
                        root.nestedCascadeAncestors =
                            root.nestedCascadeAncestors.slice(0, -1)
                        root.nestedCascadeItems = previous.items
                        root.nestedCascadeTitle = previous.title
                        root.resetNestedCascadeViewport(true)
                    } else {
                        root.closeNestedCascade(true, true)
                    }
                    event.accepted = true
                }
                Keys.onReturnPressed: if (currentItem && currentItem.enabled)
                    root.activateNestedFrom(currentItem.modelData, currentItem)
                Keys.onRightPressed: event => {
                    if (currentItem && currentItem.enabled
                            && currentItem.modelData.children) {
                        root.activateNestedFrom(currentItem.modelData,
                                                currentItem)
                        event.accepted = true
                    }
                }
                delegate: ClassicViewportEntry {
                    id: nestedMenuEntry
                    required property var modelData
                    readonly property string entryIdentity: modelData.menuId
                        || modelData.registryId || modelData.uno
                    objectName: "classic-nested-menu-entry-" + entryIdentity
                    width: nestedCascadeList.width
                    height: modelData.separator ? 8 : LmTheme.rowHeight
                    leftPadding: 0
                    rightPadding: 0
                    readonly property QtObject command: modelData.registryId
                        ? commandRegistry.get(modelData.registryId) : null
                    readonly property string translatedCommandLabel:
                        command && uiLanguage.locale.length > 0
                        ? qsTranslate("CommandLabels", command.label)
                        : command ? command.label : ""
                    readonly property string displayLabel: root.expandProductTokens(
                        modelData.referenceLabel === true ? modelData.label
                        : command ? translatedCommandLabel : root.translatedReferenceMenuLabel(modelData))
                    checked: modelData.uno === ".uno:Sidebar"
                        ? root.sidebarVisible
                        : modelData.uno === ".uno:StatusBarVisible"
                        ? root.statusBarVisible
                        : modelData.uno === ".uno:Ruler"
                        ? root.rulerVisible
                        : modelData.uno === ".uno:VRuler"
                        ? root.verticalRulerVisible
                        : modelData.uno === ".uno:HScroll"
                        ? root.horizontalScrollbarVisible
                        : modelData.uno === ".uno:VScroll"
                        ? root.verticalScrollbarVisible
                        : modelData.uno === ".uno:TrackChangesBar"
                        ? root.trackChangesToolbarVisible
                        : modelData.toolbarIdentity !== undefined
                        ? root.toolbarVisible(modelData.toolbarIdentity)
                        : modelData.viewportZoomValue !== undefined
                        ? Math.abs(root.viewportZoom
                                   - modelData.viewportZoomValue) < 0.001
                        : modelData.languageName !== undefined
                          && modelData.languageScope === "Current"
                        ? documentSession.languageStatus ===
                          (modelData.languageName === "English (USA)"
                           ? "English (USA);en-US"
                           : modelData.languageName === "French (France)"
                           ? "French (France);fr-FR"
                           : "Chinese (simplified);zh-CN")
                        : modelData.selectionMode !== undefined
                        ? documentSession.selectionModeKnown
                          && documentSession.selectionMode
                             === modelData.selectionMode
                        : modelData.viewLayoutMode !== undefined
                        ? documentSession.viewLayoutKnown
                          && documentSession.viewLayoutMode
                             === modelData.viewLayoutMode
                        : modelData.styleName !== undefined
                        ? root.quickStyleChecked(modelData)
                        : command ? command.checked : false
                    readonly property bool menuCheckable:
                        modelData.uno === ".uno:Sidebar"
                        || modelData.uno === ".uno:StatusBarVisible"
                        || modelData.uno === ".uno:Ruler"
                        || modelData.uno === ".uno:VRuler"
                        || modelData.uno === ".uno:HScroll"
                        || modelData.uno === ".uno:VScroll"
                        || modelData.uno === ".uno:TrackChangesBar"
                        || modelData.toolbarIdentity !== undefined
                        || modelData.viewportZoomValue !== undefined
                        || (modelData.languageName !== undefined
                            && modelData.languageScope === "Current")
                        || modelData.selectionMode !== undefined
                        || modelData.viewLayoutMode !== undefined
                        || modelData.styleName !== undefined
                        || (command ? command.checkable : false)
                    readonly property bool radioIndicator:
                        modelData.viewportZoomValue !== undefined
                        || (modelData.languageName !== undefined
                            && modelData.languageScope === "Current")
                        || modelData.selectionMode !== undefined
                        || modelData.viewLayoutMode !== undefined
                        || modelData.styleName !== undefined
                    readonly property bool menuVisualActive: enabled
                        && !modelData.separator
                        && (hovered
                            || (nestedCascadeMenu.focusOnOpen
                                && (highlighted || activeFocus)))
                    Accessible.checkable: menuCheckable
                    Accessible.checked: checked
                    enabled: !modelData.separator
                        && (!root.imageContext || root.currentImageContext(root.imageContext, modelData))
                        && (!!modelData.children
                            || (command ? command.enabled
                                        : root.available(modelData)))
                    onClicked: root.activateNestedFrom(modelData, this)
                    Keys.onReturnPressed: if (enabled)
                        root.activateNestedFrom(modelData, this)
                    Keys.onEnterPressed: if (enabled)
                        root.activateNestedFrom(modelData, this)
                    Keys.onSpacePressed: if (enabled)
                        root.activateNestedFrom(modelData, this)
                    Keys.onRightPressed: event => {
                        if (enabled && modelData.children) {
                            root.activateNestedFrom(modelData, this)
                            event.accepted = true
                        }
                    }
                    hoverEnabled: true
                    ToolTip.visible: hovered && !!modelData.toolTip
                    ToolTip.text: modelData.toolTip || ""
                    Accessible.ignored: modelData.separator
                    Accessible.description: root.commandAccessibleDescription(command)
                    Accessible.name: modelData.separator ? ""
                        : root.supported(modelData) || modelData.children
                        ? displayLabel
                        : qsTr("%1 — not implemented").arg(displayLabel)
                    contentItem: ClassicMenuRow {
                        presentation: root.presentation
                        visible: !modelData.separator
                        entryIdentity: nestedMenuEntry.entryIdentity
                        displayLabel: nestedMenuEntry.displayLabel
                        shortcut: command ? command.shortcut
                                          : modelData.shortcut || ""
                        hasChildren: !!modelData.children
                        checkable: nestedMenuEntry.menuCheckable
                        checked: nestedMenuEntry.checked
                        radioIndicator: nestedMenuEntry.radioIndicator
                        rowEnabled: nestedMenuEntry.enabled
                        rowActive: nestedMenuEntry.menuVisualActive
                    }
                    background: Rectangle {
                        objectName: "classic-nested-menu-background-"
                            + nestedMenuEntry.entryIdentity
                        color: nestedMenuEntry.menuVisualActive
                            ? root.presentation.menuHighlight : "transparent"
                        border.color: "transparent"
                        border.width: 0
                        Rectangle {
                            visible: modelData.separator
                            anchors.centerIn: parent
                            width: parent.width
                            height: 1
                            color: LmTheme.border
                        }
                    }
                }
            }
        }
    }
}
