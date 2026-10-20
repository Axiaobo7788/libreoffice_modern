.pragma library

// LibreOffice Writer 25.8.3.2 dynamic Field popup. The menu order comes from
// sw/uiconfig/swriter/popupmenu/insertfield.xml
// (SHA256 6ceb5156c38ed95d8d982e3778d9425f4448c14fcf7f74c4a350d85ec78e6a34),
// while the English labels come from WriterCommands.xcu
// (SHA256 d8fac2a8e3c5dcc8c650a1c2d5f0560b250f869e5fb62547ad1dc2bb6103379a). Keep
// unavailable commands visible as reference fixtures until their contracts are
// independently verified.
var items = [
    {uno: ".uno:InsertPageNumberField", label: "Page Number Field", separator: false, visible: true, registryId: "writer.insertPageNumberField", order: 0},
    {uno: ".uno:InsertPageCountField", label: "Page Count", separator: false, visible: true, registryId: "writer.insertPageCountField", order: 1},
    {uno: ".uno:InsertPageCountInRangeField", label: "Page Count In Range", separator: false, visible: true, registryId: "", order: 2},
    {uno: ".uno:InsertDateField", label: "Date (fixed)", separator: false, visible: true, registryId: "writer.insertFixedDateField", order: 3},
    {uno: ".uno:InsertDateFieldVar", label: "Date (variable)", separator: false, visible: true, registryId: "", order: 4},
    {uno: ".uno:InsertTimeField", label: "Time (fixed)", separator: false, visible: true, registryId: "", order: 5},
    {uno: ".uno:InsertTimeFieldVar", label: "Time (variable)", separator: false, visible: true, registryId: "", order: 6},
    {uno: ".uno:InsertTitleField", label: "Title", separator: false, visible: true, registryId: "writer.insertTitleField", order: 7},
    {uno: ".uno:InsertAuthorField", label: "First Author", separator: false, visible: true, registryId: "", order: 8},
    {uno: ".uno:InsertTopicField", label: "Subject", separator: false, visible: true, registryId: "", order: 9},
    {uno: "", label: "", separator: true, visible: true, registryId: "", order: 10},
    {uno: ".uno:InsertField", label: "More Fields...", separator: false, visible: true, registryId: "", order: 11}
]
