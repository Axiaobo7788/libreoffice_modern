# Writer Classic Reference v0.1

The layout baseline is the official Writer Standard Toolbar (Classic) configuration at `libreoffice-25.8.3.2`, matching the validated Core. Layout structure is authoritative; Qt semantic rendering does not promise VCL pixel identity.

| Region | Official source | Implementation |
| --- | --- | --- |
| Eleven menus | [menubar.xml](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/menubar/menubar.xml) | Exact hierarchy/order/separators; nested virtual list; unavailable commands disabled |
| Standard toolbar | [standardbar.xml](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/toolbar/standardbar.xml) | 32 default visible command slots, official order and separators; horizontal overflow |
| Formatting toolbar | [textobjectbar.xml](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/toolbar/textobjectbar.xml) | 28 default visible command slots; paragraph/font/size selectors are disabled reference fixtures |
| Canvas | Native LOK tile API | Existing real Writer document view; Design Lab scenario 8 is explicitly a UI fixture |
| Sidebar | [Sidebar.xcu](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/officecfg/registry/data/org/openoffice/Office/UI/Sidebar.xcu) | Properties/Styles/Gallery/Navigator reference decks; optional, collapsed by default; mobile drawer |
| Status | [statusbar.xml](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/statusbar/statusbar.xml) | Bottom status/zoom position; modified/saving/read-only/unknown state live; remaining thirteen official slots inventoried, not all implemented |
| Future Tabbed | [notebookbar.ui](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/ui/notebookbar.ui) | Source reference only; no Ribbon implementation |
| Labels and command properties | GenericCommands.xcu, WriterCommands.xcu | Official English labels; connected commands use the existing localized registry |
| Shortcuts | [Accelerators.xcu](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/officecfg/registry/data/org/openoffice/Office/Accelerators.xcu) | Pinned source retained by digest; implemented shortcuts remain the fourteen existing verified registry bindings |

`official-reference-sources.json` records every upstream URL and SHA256. Reproduce with `python3 scripts/ui/extract-classic-reference.py --cache .local/classic-upstream --fetch`; omit `--fetch` for an offline repeat. Generated layout data is `qml/ClassicReference.js`; `official-command-inventory.csv` records 800 structural occurrences, including hidden commands and separators. This is layout metadata, not a second command registry or 800 working buttons. Only the current menu is instantiated through a virtual list; the two toolbars expose sixty visible command positions.

Thirteen argument-free identities map to the existing Command Registry. `writer.heading1` remains the fourteenth verified command, available from the palette/sidebar. The official StyleApply toolbar selector does not carry Heading-1 arguments, so it is not routed to that command. Open/OpenFromWriter route to the existing Qt file dialog; unavailable entries never dispatch guessed UNO parameters. Export, print, dialogs and complex controls await verified APIs or Legacy Compatibility, explicitly not implemented here.

The top menu order is File, Edit, View, Insert, Format, Styles, Table, Form, Tools, Window, Help. Narrow screens provide that same hierarchy from a single Menus entry. Toolbars scroll horizontally without changing command order. Skin and density can change without changing the layout data. Application branding, document tabs and lab navigation remain prototype chrome surrounding the reference regions and are not claimed as official Writer elements.

The sidebar's Navigator entries and gallery/style collections are fixtures. Only the marked Bold/Italic/Heading-1 actions use LOK; a complete document navigator is outside this foundation. Read-only/no-document context disables edit commands through the shared registry. Image/table UI scenarios remain isolated fixtures, not a claim of complete contextual Writer editing.

Derived layout metadata incorporates LibreOffice source licensed under MPL-2.0 and notices of incorporated Apache-2.0 work. Original notices: [MPL](https://www.mozilla.org/MPL/2.0/), [Apache license](https://www.apache.org/licenses/LICENSE-2.0), [LibreOffice NOTICE](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/NOTICE). Upstream XML remains an ignored source cache; metadata preserves provenance. Full product legal packaging remains a release condition.
