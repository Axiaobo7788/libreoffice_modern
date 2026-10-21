import QtQuick
LmTabStrip {
    property bool modified: false
    Accessible.role: Accessible.PageTabList
    Accessible.name: qsTr("Document tabs")
}
