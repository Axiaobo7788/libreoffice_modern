import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
Rectangle {
    id: root
    property LmClassicStyle classicStyle: null
    component StatusDivider: Rectangle {
        Layout.preferredWidth: 1
        Layout.minimumWidth: 1
        Layout.maximumWidth: 1
        Layout.fillHeight: true
        Layout.topMargin: 4
        Layout.bottomMargin: 4
        Layout.leftMargin: 3
        Layout.rightMargin: 3
        color: LmTheme.border
        Accessible.ignored: true
    }
    component StatusLabelAction: LmButton {
        id: labelAction
        classicStyle: root.classicStyle
        font.pixelSize: LmTheme.smallSize
        focusPolicy: enabled ? Qt.StrongFocus : Qt.NoFocus
        flatWhenIdle: true
        padding: 0
        horizontalPadding: 0
        verticalPadding: 0
        clip: true
        Layout.fillHeight: true
        Accessible.role: enabled ? Accessible.Button : Accessible.StaticText
        Accessible.name: text
        contentItem: Text {
            text: labelAction.text
            color: LmTheme.muted
            font: labelAction.font
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
    }
    property string status: ""
    property string pageDetail: ""
    property bool pageNavigationEnabled: false
    property string detail: ""
    property bool wordCountEnabled: false
    property string pageStyleName: ""
    property string languageStatus: ""
    property bool languageEnabled: false
    property bool languagePending: false
    property bool documentAvailable: false
    property bool wholePageFitAvailable: false
    property bool optimalFitAvailable: false
    property bool modified: false
    property var writerSession: null
    property bool modifiedStateUnknown: false
    property bool saveEnabled: false
    property bool viewLayoutKnown: false
    property string viewLayoutMode: ""
    property bool viewLayoutEnabled: false
    property bool viewLayoutPending: false
    property bool selectionModeKnown: false
    property int selectionMode: -1
    property bool selectionModeEnabled: false
    property bool selectionModePending: false
    property bool objectSizeAvailable: false
    property rect objectBoundsTwips: Qt.rect(0, 0, 0, 0)
    property string objectStatusText: ""
    property string measurementUnit: ""
    property bool compact: false
    property bool narrow: false
    property bool showPageViewModes: !compact
    property real zoom: 1
    property bool modifiedFeedbackActive: false
    property bool previousModified: false
    readonly property real statusControlHeight: LmTheme.density === 2 ? 48 : 24
    readonly property string modifiedIconState: modifiedStateUnknown || modifiedFeedbackActive
        ? "feedback" : modified ? "yes" : "no"
    signal zoomRequested(real value)
    signal wholePageFitRequested()
    signal optimalFitRequested()
    signal fitRequested()
    signal languageRequested(string scope, string language)
    signal saveRequested()
    signal wordCountRequested()
    signal pageNavigationRequested()
    signal viewLayoutRequested(string mode)
    signal selectionModeRequested(int mode)
    signal focusRestoreRequested()
    readonly property bool objectSizeUnitAvailable:
        measurementUnit === "cm" || measurementUnit === "\""
    readonly property string objectSizeUnitLabel:
        measurementUnit === "cm" ? qsTr("cm") : qsTr("in")
    function formatObjectMetric(twips) {
        const value = measurementUnit === "cm"
            ? twips * 2.54 / 1440.0 : twips / 1440.0
        return Number(value).toLocaleString(Qt.locale(), "f", 2)
    }
    function selectionModeStem(mode) {
        return mode === 0 ? "standard" : mode === 1 ? "extending"
             : mode === 2 ? "adding" : mode === 3 ? "block" : "standard"
    }
    function selectionModeLabel(mode) {
        return mode === 0
            ? qsTranslate("LibreOfficeClassicMenus", "Standard selection")
            : mode === 1
            ? qsTranslate("LibreOfficeClassicMenus", "Extending selection")
            : mode === 2
            ? qsTranslate("LibreOfficeClassicMenus", "Adding selection")
            : mode === 3
            ? qsTranslate("LibreOfficeClassicMenus", "Block selection")
            : qsTranslate("LibreOfficeClassicMenus", "Selection mode")
    }
    function chooseSelectionMode(mode) {
        selectionModePopup.close()
        selectionModeRequested(mode)
    }
    function openZoomDialog() {
        if (!documentAvailable)
            return
        zoomDialog.prepare(zoom, viewLayoutMode,
                           viewLayoutEnabled && !viewLayoutPending)
    }
    onDocumentAvailableChanged: if (!documentAvailable && zoomDialog.visible)
        zoomDialog.close()
    function clearModifiedFeedback() {
        if (!modified)
            modifiedFeedbackActive = false
    }
    onModifiedChanged: {
        const saved = previousModified && !modified && !modifiedStateUnknown
        previousModified = modified
        if (saved) {
            // Writer shows its feedback image for one low-priority idle turn.
            // Defer once rather than inventing a fixed animation duration.
            modifiedFeedbackActive = true
            Qt.callLater(clearModifiedFeedback)
        } else if (modified) {
            modifiedFeedbackActive = false
        }
    }
    function languageLabel(value) {
        if (value === "*") return qsTr("Multiple Languages")
        const split = value.lastIndexOf(";")
        return split > 0 ? value.slice(0, split) : value
    }
    // The 25.8 Classic status bar is a dense, single-line strip. Density may
    // enlarge its targets, but ordinary desktop chrome must not consume a
    // second toolbar row of document height.
    implicitHeight: LmTheme.density === 2 ? 48 : LmTheme.density === 1 ? 28 : 24
    color: LmTheme.surface
    Accessible.name: qsTr("Document status")
    RowLayout {
        anchors.fill: parent
        spacing: 0
        Control {
            id: modifiedStatus
            objectName: "statusBarModifiedStatus"
            enabled: root.documentAvailable
            focusPolicy: Qt.StrongFocus
            activeFocusOnTab: enabled
            Layout.preferredWidth: LmTheme.density === 2 ? 48 : 24
            Layout.minimumWidth: Layout.preferredWidth
            Layout.fillHeight: true
            Accessible.role: Accessible.Button
            Accessible.name: root.modifiedStateUnknown
                ? qsTr("Document modification state is uncertain")
                : root.modified ? qsTr("Document modified") : qsTr("Document not modified")
            Accessible.description: root.modified || root.modifiedStateUnknown
                ? qsTr("Activate to save the document") : qsTr("No changes need saving")
            Keys.onPressed: function(event) {
                if ((event.key === Qt.Key_Space || event.key === Qt.Key_Return || event.key === Qt.Key_Enter)
                        && root.saveEnabled && (root.modified || root.modifiedStateUnknown)) {
                    root.saveRequested()
                    event.accepted = true
                }
            }
            background: Rectangle {
                color: modifiedTap.pressed ? LmTheme.selected
                    : modifiedHover.hovered ? LmTheme.elevated : "transparent"
                border.color: modifiedStatus.activeFocus ? LmTheme.accent : "transparent"
                border.width: modifiedStatus.activeFocus ? LmTheme.focusWidth : 0
                radius: LmTheme.radius
            }
            contentItem: Item {
                Image {
                    objectName: "statusBarModifiedIcon"
                    anchors.centerIn: parent
                    width: 16
                    height: 16
                    source: Qt.resolvedUrl("../assets/classic/colibre/"
                        + (LmTheme.effectiveDark ? "dark/" : "light/")
                        + "doc_modified_" + root.modifiedIconState + ".svg")
                    sourceSize.width: Math.ceil(width * Screen.devicePixelRatio)
                    sourceSize.height: Math.ceil(height * Screen.devicePixelRatio)
                    fillMode: Image.PreserveAspectFit
                }
            }
            HoverHandler { id: modifiedHover; enabled: modifiedStatus.enabled }
            TapHandler {
                id: modifiedTap
                enabled: modifiedStatus.enabled
                acceptedButtons: Qt.LeftButton
                onTapped: if (root.saveEnabled && (root.modified || root.modifiedStateUnknown))
                    root.saveRequested()
            }
        }
        StatusDivider {
            objectName: "statusDividerModified"
            visible: modifiedStatus.visible
        }
        StatusLabelAction {
            id: pageDetailStatus
            objectName: "statusBarPageDetail"
            text: root.pageDetail
            visible: !root.narrow && text.length > 0
            enabled: root.pageNavigationEnabled && text.length > 0
            Layout.minimumWidth: 54
            Layout.preferredWidth: Math.min(160, Math.max(54, implicitContentWidth))
            Layout.maximumWidth: 160
            Accessible.description: enabled ? qsTr("Open the Go to Page dialog") : ""
            onClicked: root.pageNavigationRequested()
        }
        StatusDivider {
            objectName: "statusDividerPageDetail"
            visible: pageDetailStatus.visible
        }
        StatusLabelAction {
            id: detailStatus
            objectName: "statusBarDetail"
            text: root.detail
            visible: !root.narrow
            enabled: root.wordCountEnabled && text.length > 0
            Layout.minimumWidth: 60
            Layout.preferredWidth: Math.min(260, Math.max(60, implicitContentWidth))
            Layout.maximumWidth: 260
            Accessible.description: enabled ? qsTr("Open word count statistics") : ""
            onClicked: root.wordCountRequested()
        }
        StatusDivider {
            objectName: "statusDividerDetail"
            visible: detailStatus.visible
        }
        Text {
            id: pageStyleStatus
            objectName: "statusBarPageStyle"
            text: root.pageStyleName
            color: LmTheme.muted
            font.pixelSize: LmTheme.smallSize
            visible: !root.narrow && !root.compact && text.length > 0
            elide: Text.ElideRight
            clip: true
            Layout.minimumWidth: 79
            Layout.preferredWidth: Math.min(160, Math.max(79, implicitWidth))
            Layout.maximumWidth: 160
            Accessible.name: qsTr("Page Style: %1").arg(text)
            Accessible.description: qsTr("Current Writer page style")
        }
        StatusDivider {
            objectName: "statusDividerPageStyle"
            visible: pageStyleStatus.visible
        }
        LmButton {
            id: languageStatusControl
            objectName: "statusBarLanguage"
            visible: !root.narrow && root.languageStatus.length > 0
            enabled: root.languageEnabled && !root.languagePending
            // Writer renders LanguageStatus as a status-bar segment rather
            // than a persistent dialog-style button. LmButton still supplies
            // hover, press and keyboard-focus feedback on interaction.
            flatWhenIdle: true
            text: root.languagePending ? qsTr("Language…") : root.languageLabel(root.languageStatus)
            Accessible.name: qsTr("Language: %1").arg(root.languageLabel(root.languageStatus))
            Accessible.description: qsTr("Set the language for the current selection")
            Layout.preferredHeight: root.statusControlHeight
            onClicked: languagePopup.open()
        }
        StatusDivider {
            objectName: "statusDividerLanguage"
            visible: languageStatusControl.visible
        }
        Control {
            id: selectionModeControl
            objectName: "statusSelectionMode"
            visible: !root.narrow && !root.compact && root.selectionModeKnown
            enabled: root.selectionModeEnabled && !root.selectionModePending
            focusPolicy: Qt.StrongFocus
            activeFocusOnTab: enabled
            Layout.preferredWidth: 32
            Layout.minimumWidth: 32
            Layout.maximumWidth: 32
            Layout.fillHeight: true
            Accessible.role: Accessible.Button
            Accessible.name: root.selectionModePending
                ? qsTr("Changing selection mode")
                : root.selectionModeLabel(root.selectionMode)
            Accessible.description: qsTr("Choose how Writer extends a text selection")
            ToolTip.visible: selectionModeHover.hovered && !selectionModePopup.visible
            ToolTip.delay: 500
            ToolTip.text: Accessible.name
            onVisibleChanged: if (!visible && selectionModePopup?.visible)
                selectionModePopup.close()
            Keys.onPressed: function(event) {
                if (event.key === Qt.Key_Space || event.key === Qt.Key_Return ||
                        event.key === Qt.Key_Enter) {
                    selectionModePopup.open()
                    event.accepted = true
                }
            }
            background: Rectangle {
                color: selectionModeTap.pressed ? LmTheme.selected
                    : selectionModeHover.hovered ? LmTheme.elevated
                    : "transparent"
                border.color: selectionModeControl.activeFocus
                    ? LmTheme.accent : "transparent"
                border.width: selectionModeControl.activeFocus
                    ? LmTheme.focusWidth : 0
            }
            contentItem: Item {
                Image {
                    objectName: "statusSelectionModeIcon"
                    anchors.centerIn: parent
                    width: 16
                    height: 16
                    source: Qt.resolvedUrl(
                        "../assets/classic/colibre/" +
                        (LmTheme.effectiveDark ? "dark/" : "light/") +
                        "selection-mode-" +
                        root.selectionModeStem(root.selectionMode) +
                        "-selection.png")
                    sourceSize.width: Math.ceil(
                        width * Screen.devicePixelRatio)
                    sourceSize.height: Math.ceil(
                        height * Screen.devicePixelRatio)
                    fillMode: Image.PreserveAspectFit
                }
            }
            HoverHandler {
                id: selectionModeHover
                enabled: selectionModeControl.enabled
            }
            TapHandler {
                id: selectionModeTap
                enabled: selectionModeControl.enabled
                acceptedButtons: Qt.LeftButton
                onTapped: selectionModePopup.open()
            }
        }
        StatusDivider {
            objectName: "statusDividerSelectionMode"
            visible: selectionModeControl.visible
        }
        Control {
            id: objectSizeStatus
            objectName: "statusObjectSize"
            visible: !root.narrow && !root.compact &&
                     root.objectSizeAvailable && root.objectSizeUnitAvailable
            focusPolicy: Qt.NoFocus
            Layout.preferredWidth: Math.min(
                160, Math.max(96, objectSizeRow.implicitWidth + 10))
            Layout.minimumWidth: 96
            Layout.maximumWidth: 160
            Layout.fillHeight: true
            Accessible.role: Accessible.StaticText
            Accessible.name: qsTr("Object size: %1 by %2 %3")
                .arg(root.formatObjectMetric(root.objectBoundsTwips.width))
                .arg(root.formatObjectMetric(root.objectBoundsTwips.height))
                .arg(root.objectSizeUnitLabel)
            // Writer 25.8.3.2's .uno:Size status controller uses the official
            // Colibre sc_size image. Embedding the pinned 257-byte PNG keeps
            // this read-only status slice package-local without inventing a
            // replacement icon. Light SHA256:
            // bf5df84001042c0b2ebf7f1201f9ddcb17b4a90581f904c83ff3de784b8ca8af
            // Dark SHA256:
            // 5e288b0df02c869143bb0af01467dc8f1f47f858db38946ef4180544f883e99c
            readonly property string lightSizeIcon:
                "data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAABAAAAALBAMAAACEzBAKAAAAA3NCSVQICAjb4U/gAAAACXBIWXMAAA7EAAAOxAGVKw4bAAAAGXRFWHRTb2Z0d2FyZQB3d3cuaW5rc2NhcGUub3Jnm+48GgAAACRQTFRFAAAAQEBAMzMzLi4uOzs5Ojo4Ozs3Ojo4HovNHovNOjo4+vr6pZSlBAAAAAl0Uk5TAAgKC4KDlMPaJjd61QAAADpJREFUCFtjYGDgYGCAEJwgBojgnAkCyCJQNZ0zG7NWrVoVxMAwgW03EOwCMrgwGCwQRufMZqDaVcsBnykdkrJ8hyMAAAAASUVORK5CYII="
            readonly property string darkSizeIcon:
                "data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAABAAAAALBAMAAACEzBAKAAAAA3NCSVQICAjb4U/gAAAACXBIWXMAAA7EAAAOxAGVKw4bAAAAGXRFWHRTb2Z0d2FyZQB3d3cuaW5rc2NhcGUub3Jnm+48GgAAACFQTFRFAAAA////////////+fn5+fn5+vr6+vr6HovNHovN+vr6xfmr6QAAAAl0Uk5TAAgKC4KDlMPaJjd61QAAADlJREFUCFtjYGDgYGCAEJwMUIJzJgggi0DVdM5szFq1alUQA8MENpAIF5DBhcFggTA6ZzYD1a5aDgAumg8i0KsgIAAAAABJRU5ErkJggg=="
            background: Item {}
            contentItem: Row {
                id: objectSizeRow
                spacing: 5
                Image {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 16
                    height: 11
                    source: LmTheme.effectiveDark
                        ? objectSizeStatus.darkSizeIcon
                        : objectSizeStatus.lightSizeIcon
                    sourceSize.width: Math.ceil(
                        width * Screen.devicePixelRatio)
                    sourceSize.height: Math.ceil(
                        height * Screen.devicePixelRatio)
                    fillMode: Image.PreserveAspectFit
                }
                Text {
                    objectName: "statusObjectSizeText"
                    anchors.verticalCenter: parent.verticalCenter
                    text: root.formatObjectMetric(
                              root.objectBoundsTwips.width) + " x " +
                          root.formatObjectMetric(
                              root.objectBoundsTwips.height)
                    color: LmTheme.text
                    font.pixelSize: LmTheme.smallSize
                }
            }
        }
        Text {
            id: objectStatus
            objectName: "statusObjectInfo"
            text: root.objectStatusText
            textFormat: Text.PlainText
            visible: !root.narrow && !objectSizeStatus.visible && text.length > 0
            color: LmTheme.text
            font.pixelSize: LmTheme.smallSize
            elide: Text.ElideRight
            clip: true
            Layout.preferredWidth: Math.min(160, implicitWidth)
            Layout.maximumWidth: 160
            Accessible.role: Accessible.StaticText
            Accessible.name: text
        }
        StatusDivider {
            objectName: "statusDividerObjectSize"
            visible: objectSizeStatus.visible || objectStatus.visible
        }
        Text {
            id: stateStatus
            objectName: "statusBarState"
            text: root.status
            color: LmTheme.muted
            font.pixelSize: LmTheme.smallSize
            elide: Text.ElideRight
            clip: true
            visible: text.length > 0
            Layout.fillWidth: true
            Accessible.name: text
        }
        StatusDivider {
            objectName: "statusDividerState"
            visible: stateStatus.visible
        }
        Item { visible: root.status.length === 0; Layout.fillWidth: true }
        Item {
            id: statusViewLayout
            objectName: "statusViewLayout"
            visible: !root.narrow && root.showPageViewModes
            Layout.preferredWidth: 74
            Layout.minimumWidth: 74
            Layout.maximumWidth: 74
            Layout.fillHeight: true
            Accessible.name: qsTr("Page view layout")
            Row {
                anchors.centerIn: parent
                spacing: 0
                Repeater {
                    model: [
                        { mode: "single", stem: "emptypage", width: 18,
                          imageWidth: 12, label: qsTr("Single-page view") },
                        { mode: "automatic", stem: "twopages", width: 31,
                          imageWidth: 25, label: qsTr("Multiple-page view") },
                        { mode: "book", stem: "doublepage", width: 25,
                          imageWidth: 24, label: qsTr("Book view") }
                    ]
                    delegate: Control {
                        id: layoutChoice
                        required property var modelData
                        readonly property bool selected:
                            root.viewLayoutKnown &&
                            root.viewLayoutMode === modelData.mode
                        objectName: "statusViewLayout-" + modelData.mode
                        width: modelData.width
                        height: root.statusControlHeight
                        enabled: root.viewLayoutEnabled &&
                                 !root.viewLayoutPending
                        focusPolicy: Qt.StrongFocus
                        activeFocusOnTab: enabled
                        Accessible.role: Accessible.RadioButton
                        Accessible.name: modelData.label
                        Accessible.checked: selected
                        ToolTip.visible: layoutHover.hovered
                        ToolTip.delay: 500
                        ToolTip.text: modelData.label
                        background: Rectangle {
                            color: "transparent"
                            border.color: layoutChoice.activeFocus
                                ? LmTheme.accent : "transparent"
                            border.width: layoutChoice.activeFocus
                                ? LmTheme.focusWidth : 0
                        }
                        contentItem: Item {
                            Image {
                                objectName: layoutChoice.objectName + "Icon"
                                anchors.left: parent.left
                                anchors.verticalCenter: parent.verticalCenter
                                width: layoutChoice.modelData.imageWidth
                                height: 16
                                source: Qt.resolvedUrl(
                                    "../assets/classic/colibre/" +
                                    (LmTheme.effectiveDark ? "dark/" : "light/") +
                                    "view-layout-" + layoutChoice.modelData.stem +
                                    (layoutChoice.selected ? "_a.png" : ".png"))
                                sourceSize.width: Math.ceil(
                                    width * Screen.devicePixelRatio)
                                sourceSize.height: Math.ceil(
                                    height * Screen.devicePixelRatio)
                                fillMode: Image.PreserveAspectFit
                            }
                        }
                        Keys.onPressed: function(event) {
                            if (event.key === Qt.Key_Space ||
                                event.key === Qt.Key_Return ||
                                event.key === Qt.Key_Enter) {
                                root.viewLayoutRequested(modelData.mode)
                                event.accepted = true
                            }
                        }
                        HoverHandler { id: layoutHover; enabled: layoutChoice.enabled }
                        TapHandler {
                            enabled: layoutChoice.enabled
                            acceptedButtons: Qt.LeftButton
                            onTapped: root.viewLayoutRequested(
                                layoutChoice.modelData.mode)
                        }
                    }
                }
            }
        }
        StatusDivider {
            objectName: "statusDividerViewLayout"
            visible: statusViewLayout.visible
        }
        LmButton { objectName: "statusZoomPageWidth"; text: qsTr("Fit"); flatWhenIdle: true; visible: root.narrow; Layout.preferredHeight: root.statusControlHeight; Accessible.name: qsTr("Fit page width"); onClicked: root.fitRequested() }
        LmButton { objectName: "statusZoomOut"; text: "−"; flatWhenIdle: true; Layout.preferredHeight: root.statusControlHeight; Accessible.name: qsTr("Zoom out"); onClicked: root.zoomRequested(root.zoom - 0.1) }
        Slider {
            objectName: "statusZoomSlider"
            visible: !root.narrow
            Layout.preferredWidth: 130
            from: 0.25; to: 3.0; stepSize: 0.05
            value: root.zoom
            Layout.preferredHeight: root.statusControlHeight
            Accessible.name: qsTr("Zoom")
            Accessible.description: qsTr("Adjust document zoom")
            onMoved: root.zoomRequested(value)
        }
        LmButton { objectName: "statusZoomIn"; text: "+"; flatWhenIdle: true; Layout.preferredHeight: root.statusControlHeight; Accessible.name: qsTr("Zoom in"); onClicked: root.zoomRequested(root.zoom + 0.1) }
        LmButton {
            objectName: "statusZoomValue"
            text: Math.round(root.zoom * 100) + "%"
            enabled: root.documentAvailable
            flatWhenIdle: true
            font.pixelSize: LmTheme.smallSize
            horizontalPadding: 2
            verticalPadding: 0
            Layout.preferredWidth: LmTheme.density === 2 ? 48 : 35
            Layout.minimumWidth: Layout.preferredWidth
            Layout.maximumWidth: Layout.preferredWidth
            Layout.preferredHeight: root.statusControlHeight
            Accessible.name: qsTr("Zoom: %1%").arg(Math.round(root.zoom * 100))
            Accessible.description: qsTr("Open Zoom & View Layout")
            onClicked: root.openZoomDialog()
        }
    }
    LmZoomDialog {
        id: zoomDialog
        session: root.writerSession
        wholePageAvailable: root.wholePageFitAvailable
        optimalAvailable: root.optimalFitAvailable
        onZoomRequested: function(value) { root.zoomRequested(value) }
        onWholePageRequested: root.wholePageFitRequested()
        onOptimalRequested: root.optimalFitRequested()
        onPageWidthRequested: root.fitRequested()
        onRestoreFocusRequested: root.focusRestoreRequested()
    }
    Popup {
        id: languagePopup
        objectName: "statusLanguagePopup"
        parent: languageStatusControl
        width: 240; padding: 8
        y: -height
        margins: 12
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        background: Rectangle { color: LmTheme.surface; radius: LmTheme.radius; border.color: LmTheme.border }
        onOpened: english.forceActiveFocus()
        contentItem: Column {
            spacing: 2
            Text {
                text: qsTr("For Selection")
                color: LmTheme.text; font.bold: true; padding: 6
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }
            LmButton {
                id: english
                objectName: "statusLanguage-English-USA"
                width: parent.width
                text: "English (USA)"
                checked: root.languageStatus === "English (USA);en-US"
                KeyNavigation.up: noSpelling
                KeyNavigation.down: french
                onClicked: { languagePopup.close(); root.languageRequested("Current", text) }
            }
            LmButton {
                id: french
                objectName: "statusLanguage-French-France"
                width: parent.width
                text: "French (France)"
                checked: root.languageStatus === "French (France);fr-FR"
                KeyNavigation.up: english
                KeyNavigation.down: chinese
                onClicked: { languagePopup.close(); root.languageRequested("Current", text) }
            }
            LmButton {
                id: chinese
                objectName: "statusLanguage-Chinese-simplified"
                width: parent.width
                text: "Chinese (simplified)"
                checked: root.languageStatus === "Chinese (simplified);zh-CN"
                KeyNavigation.up: french
                KeyNavigation.down: noSpelling
                onClicked: { languagePopup.close(); root.languageRequested("Current", text) }
            }
            LmButton {
                id: noSpelling
                objectName: "statusLanguageNoSpelling"
                width: parent.width
                text: qsTranslate("LibreOfficeClassicMenus", "None (Do not check spelling)")
                enabled: root.languageEnabled && (root.writerSession?.selectedText.length ?? 0) > 0
                checked: root.languageStatus.endsWith(";-")
                Accessible.role: Accessible.RadioButton
                Accessible.checked: checked
                KeyNavigation.up: chinese
                KeyNavigation.down: english
                Keys.onReturnPressed: event => { if (!event.isAutoRepeat) click() }
                Keys.onEnterPressed: event => { if (!event.isAutoRepeat) click() }
                onClicked: {
                    languagePopup.close()
                    if (!checked)
                        root.languageRequested("Current", "LANGUAGE_NONE")
                }
            }
        }
    }
    Popup {
        id: selectionModePopup
        objectName: "statusSelectionModePopup"
        parent: selectionModeControl
        width: 232
        height: selectionModeChoices.implicitHeight + 16
        padding: 8
        y: -height
        margins: 12
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        background: Rectangle {
            color: LmTheme.surface
            radius: LmTheme.radius
            border.color: LmTheme.border
        }
        onOpened: standardSelection.forceActiveFocus()
        onClosed: if (!selectionModeControl.visible)
            root.focusRestoreRequested()
        contentItem: Column {
            id: selectionModeChoices
            spacing: 0
            LmButton {
                id: standardSelection
                objectName: "statusSelectionModeStandard"
                width: parent.width
                flatWhenIdle: true
                text: root.selectionModeLabel(0)
                checked: root.selectionMode === 0
                Accessible.role: Accessible.RadioButton
                Accessible.checked: checked
                KeyNavigation.up: blockSelection
                KeyNavigation.down: extendingSelection
                Keys.onReturnPressed: event => { if (!event.isAutoRepeat) click() }
                Keys.onEnterPressed: event => { if (!event.isAutoRepeat) click() }
                onClicked: root.chooseSelectionMode(0)
            }
            LmButton {
                id: extendingSelection
                objectName: "statusSelectionModeExtending"
                width: parent.width
                flatWhenIdle: true
                text: root.selectionModeLabel(1)
                checked: root.selectionMode === 1
                Accessible.role: Accessible.RadioButton
                Accessible.checked: checked
                KeyNavigation.up: standardSelection
                KeyNavigation.down: addingSelection
                Keys.onReturnPressed: event => { if (!event.isAutoRepeat) click() }
                Keys.onEnterPressed: event => { if (!event.isAutoRepeat) click() }
                onClicked: root.chooseSelectionMode(1)
            }
            LmButton {
                id: addingSelection
                objectName: "statusSelectionModeAdding"
                width: parent.width
                flatWhenIdle: true
                text: root.selectionModeLabel(2)
                checked: root.selectionMode === 2
                Accessible.role: Accessible.RadioButton
                Accessible.checked: checked
                KeyNavigation.up: extendingSelection
                KeyNavigation.down: blockSelection
                Keys.onReturnPressed: event => { if (!event.isAutoRepeat) click() }
                Keys.onEnterPressed: event => { if (!event.isAutoRepeat) click() }
                onClicked: root.chooseSelectionMode(2)
            }
            LmButton {
                id: blockSelection
                objectName: "statusSelectionModeBlock"
                width: parent.width
                flatWhenIdle: true
                text: root.selectionModeLabel(3)
                checked: root.selectionMode === 3
                Accessible.role: Accessible.RadioButton
                Accessible.checked: checked
                KeyNavigation.up: addingSelection
                KeyNavigation.down: standardSelection
                Keys.onReturnPressed: event => { if (!event.isAutoRepeat) click() }
                Keys.onEnterPressed: event => { if (!event.isAutoRepeat) click() }
                onClicked: root.chooseSelectionMode(3)
            }
        }
    }
}
