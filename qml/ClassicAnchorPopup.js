.pragma library

// LibreOffice Writer 25.8.3.2 Anchor popup. Order and labels come from
// sw/uiconfig/swriter/popupmenu/anchor.xml (pinned evidence SHA256
// 824c947d0684a3afde596c3f3d9dd84a23a0719ef0b0fc5b86255601a3ef3bb3).
// Pinned LOK does not expose authoritative checked state, so the three
// validated entries remain ordinary actions rather than a radio group.
var items = [
    {uno: ".uno:SetAnchorToPara", label: "To Paragraph", separator: false, visible: true, registryId: "writer.imageAnchorParagraph", order: 0},
    {uno: ".uno:SetAnchorAtChar", label: "To Character", separator: false, visible: true, registryId: "writer.imageAnchorCharacter", order: 1},
    {uno: ".uno:SetAnchorToChar", label: "As Character", separator: false, visible: true, registryId: "writer.imageAnchorAsCharacter", order: 2},
    {uno: ".uno:SetAnchorToFrame", label: "To Frame", separator: false, visible: true, registryId: "", order: 3}
]
