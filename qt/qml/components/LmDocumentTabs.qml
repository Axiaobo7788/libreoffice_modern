import QtQuick
LmTabStrip {
    property bool modified: false
    Accessible.role: Accessible.PageTabList
    Accessible.name: LmTheme.tr("Document tabs", "文档标签")
}
