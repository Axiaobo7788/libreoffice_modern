pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

LmDialog {
    id: dialog
    objectName: "thesaurusDialog"
    anchors.centerIn: parent
    required property var session
    signal restoreFocusRequested()
    property double requestEpoch: -1
    property double requestContextGeneration: -1
    property double preparationTicket: 0
    property bool waiting: false
    property var data: ({})
    property string problem: ""
    readonly property var candidates: data.candidates || []
    readonly property int candidateIndex: alternativeList.currentIndex
    title: data.title || qsTr("Thesaurus")
    width: Math.min(640, (parent ? parent.width : 680) - 32)
    standardButtons: Dialog.NoButton
    closePolicy: waiting ? Popup.NoAutoClose : Popup.CloseOnEscape

    function prepare(epoch, generation) {
        requestEpoch = epoch
        requestContextGeneration = generation
        preparationTicket = 0
        data = ({})
        problem = ""
        waiting = session.requestThesaurusDialog(epoch, generation)
        if (!waiting) {
            problem = session.thesaurusError
            open()
        }
    }
    function submit() {
        if (!replaceButton.enabled) return
        problem = ""
        waiting = session.applyThesaurusAlternative(
                    candidateIndex, requestEpoch,
                    requestContextGeneration, preparationTicket)
        if (!waiting) problem = session.thesaurusError
    }
    function moveSelection(delta) {
        if (candidates.length < 1) return
        alternativeList.currentIndex = Math.max(
                    0, Math.min(candidates.length - 1,
                                alternativeList.currentIndex + delta))
        alternativeList.positionViewAtIndex(alternativeList.currentIndex,
                                             ListView.Contain)
    }
    onDataChanged: alternativeList.currentIndex = candidates.length ? 0 : -1
    onOpened: {
        alternativeList.currentIndex = candidates.length ? 0 : -1
        alternativeList.forceActiveFocus()
    }
    onClosed: {
        waiting = false
        preparationTicket = 0
        data = ({})
        problem = ""
        restoreFocusRequested()
    }

    Connections {
        target: dialog.session
        ignoreUnknownSignals: true
        function onThesaurusPrepared(epoch, contextGeneration, ticket,
                                     values, success, error) {
            if (!dialog.waiting || epoch !== dialog.requestEpoch)
                return
            dialog.waiting = false
            if (success)
                dialog.requestContextGeneration = contextGeneration
            dialog.preparationTicket = success ? ticket : 0
            dialog.data = success ? values : ({})
            dialog.problem = error
            dialog.open()
        }
        function onThesaurusAlternativeApplied(
                epoch, contextGeneration, ticket, changed, error) {
            if (!dialog.visible || !dialog.waiting ||
                    epoch !== dialog.requestEpoch ||
                    contextGeneration !== dialog.requestContextGeneration ||
                    ticket !== dialog.preparationTicket)
                return
            dialog.waiting = false
            dialog.problem = error
            if (changed) dialog.close()
        }
        function onChanged() {
            if (dialog.visible && !dialog.waiting &&
                    (!dialog.session.ready ||
                     dialog.requestEpoch !== dialog.session.documentEpoch ||
                     dialog.requestContextGeneration !==
                         dialog.session.textContextGeneration))
                dialog.close()
        }
    }

    Shortcut {
        sequences: ["Ctrl+Return", "Ctrl+Enter"]
        enabled: dialog.visible && replaceButton.enabled
        onActivated: dialog.submit()
    }

    ColumnLayout {
        width: parent.width
        spacing: LmTheme.spacing
        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: LmTheme.pageMargin
            rowSpacing: LmTheme.spacing
            Text { text: qsTr("Current word"); color: LmTheme.muted }
            Text {
                objectName: "thesaurusCurrentWord"
                Layout.fillWidth: true
                text: dialog.data.currentWord || ""
                color: LmTheme.text
                font.bold: true
                elide: Text.ElideRight
                Accessible.name: qsTr("Current word: %1").arg(text)
            }
            Text { text: qsTr("Language"); color: LmTheme.muted }
            Text {
                objectName: "thesaurusLanguage"
                Layout.fillWidth: true
                text: dialog.data.language || ""
                color: LmTheme.text
                elide: Text.ElideRight
                Accessible.name: qsTr("Thesaurus language: %1").arg(text)
            }
        }
        Text {
            text: qsTr("Alternatives")
            color: LmTheme.text
            font.bold: true
        }
        ListView {
            id: alternativeList
            objectName: "thesaurusAlternatives"
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(300, Math.max(120,
                                        contentHeight))
            clip: true
            model: dialog.candidates
            enabled: !dialog.waiting && dialog.preparationTicket > 0
            focus: true
            activeFocusOnTab: true
            currentIndex: -1
            Accessible.role: Accessible.List
            Accessible.name: qsTr("Thesaurus alternatives")
            Accessible.description: qsTr("Choose a replacement for the current word")
            Keys.onPressed: function(event) {
                if (event.key === Qt.Key_Up) {
                    dialog.moveSelection(-1); event.accepted = true
                } else if (event.key === Qt.Key_Down) {
                    dialog.moveSelection(1); event.accepted = true
                } else if (event.key === Qt.Key_Home) {
                    currentIndex = 0; positionViewAtBeginning(); event.accepted = true
                } else if (event.key === Qt.Key_End) {
                    currentIndex = count - 1; positionViewAtEnd(); event.accepted = true
                } else if (event.key === Qt.Key_Return ||
                           event.key === Qt.Key_Enter) {
                    dialog.submit(); event.accepted = true
                }
            }
            KeyNavigation.tab: replaceButton
            KeyNavigation.backtab: cancelButton
            ScrollBar.vertical: ScrollBar { }
            delegate: Rectangle {
                required property int index
                required property var modelData
                objectName: "thesaurusAlternative-" + index
                width: ListView.view.width
                height: Math.max(32, alternativeText.implicitHeight + 10)
                color: ListView.isCurrentItem ? LmTheme.selected : "transparent"
                border.color: ListView.isCurrentItem ? LmTheme.accent : "transparent"
                radius: LmTheme.radius
                Accessible.role: Accessible.ListItem
                Accessible.name: modelData.text
                Accessible.selected: ListView.isCurrentItem
                Text {
                    id: alternativeText
                    anchors.fill: parent
                    anchors.margins: 6
                    verticalAlignment: Text.AlignVCenter
                    text: parent.modelData.text
                    color: LmTheme.text
                    elide: Text.ElideRight
                }
                TapHandler {
                    onTapped: alternativeList.currentIndex = parent.index
                    onDoubleTapped: {
                        alternativeList.currentIndex = parent.index
                        dialog.submit()
                    }
                }
            }
        }
        Text {
            Layout.fillWidth: true
            visible: dialog.problem !== ""
            text: dialog.problem
            wrapMode: Text.WordWrap
            color: LmTheme.error
            Accessible.name: text
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: LmTheme.spacing
            Item { Layout.fillWidth: true }
            LmButton {
                id: replaceButton
                objectName: "thesaurusReplace"
                text: dialog.data.replaceLabel || qsTr("Replace")
                enabled: !dialog.waiting && dialog.preparationTicket > 0 &&
                         dialog.candidateIndex >= 0 &&
                         dialog.requestEpoch === dialog.session.documentEpoch &&
                         dialog.requestContextGeneration ===
                             dialog.session.textContextGeneration &&
                         dialog.session.thesaurusAvailable
                KeyNavigation.tab: cancelButton
                KeyNavigation.backtab: alternativeList
                Accessible.name: qsTr("Replace with selected alternative")
                Accessible.description: qsTr("Replace the current word using Writer's thesaurus")
                onClicked: dialog.submit()
            }
            LmButton {
                id: cancelButton
                objectName: "thesaurusCancel"
                text: dialog.data.cancelLabel || qsTr("Cancel")
                enabled: !dialog.waiting
                KeyNavigation.tab: alternativeList
                KeyNavigation.backtab: replaceButton
                Accessible.name: text
                onClicked: dialog.close()
            }
        }
    }
}
