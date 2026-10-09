# Semantic component contract v1

All sizes use theme logical pixels and inherited palette roles. The default focus order follows presentation order; hidden controls are excluded; enabled command state comes from the C++ registry. Test evidence comes from `DesignLabTests`, the unchanged architecture-runtime surface tests and component specimen interactions. APIs shown here are implemented unless stated otherwise.

| Component | Semantic API / state | Sizing/density and focus | Accessibility/keyboard | Tests and limits |
|---|---|---|---|---|
| LmApplicationWindow | Qt ApplicationWindow API; palette uses theme roles | Default 1280×820, min 360×500; platform activation | Standard window and child focus | Main loads same compiled/source shell; native OS styles remain research. |
| LmDocumentTabs | `title`, `modified`, `closeRequested` | One density-height tab; elided title; close retains target | PageTabList name, named close button | Unsaved marker/close protection; multiple-document tab selection NOT IMPLEMENTED. |
| LmCommandBar | `narrow`, `tablet`, `moreRequested` | Layout groups collapse by width; spacing/controlHeight | Real tool buttons use registry name/state | Existing real surface tests plus disabled-without-document. |
| LmToolButton | required typed `command`; registry activation | LmButton states Normal/Hover/Pressed/Checked/Disabled/Focus | Name from translated label; Space, normal tab | Live enabled/checked/value, never independent QML state. |
| LmSplitButton | `text`, `checked`, `triggered`, `menuRequested` | Two adjacent density targets | Named main/options buttons; independent keyboard focus | Touch specimen; currently fixture only, real command binding future. |
| LmFontPicker | model/currentIndex/displayText; `activated`; accessibleLabel | 180 px preferred, density height, elided text | Qt ComboBox arrows/search/Enter/Escape | Actual fixture choices; Writer font command NOT IMPLEMENTED. |
| LmColorPicker | `selectedColor`, `colors`, `colorSelected` | Popover grid, density square targets | Named color buttons; current swatch receives focus; Escape restores picker focus | Actual fixture change; Writer color mapping NOT IMPLEMENTED. |
| LmInspector | real Heading 1 command plus labeled stress styles | 260 px panel or <=300 px drawer; default collapsed | Heading named button, virtual list | 50k list is stress fixture; real comprehensive inspector future. |
| LmNavigator | `entries`, `entryActivated` | 220 px fixture panel, lazy ListView; hidden on phone | Named outline/button entries, tab | Fixture heading activation; actual Core outline NOT IMPLEMENTED; future Writer integration. |
| LmStatusBar | `status`, `detail`, `narrow`, `zoom`, zoom/fit signals | density height plus spacing; details collapse | Named zoom/fit targets; status text | Unsaved/saving from session, Touch 48 px. Page count/word count future. |
| LmCommandPalette | registry/search model; `commandList`, dialog lifecycle | Window-clamped popup, virtual rows | Search initial focus; Up/Down/Enter/Escape | Real command tests; Chinese display supported, Chinese label search future. |
| LmMenu | list of command IDs | width 250 px, density rows | Menu semantics; Escape/navigation; disabled visible | Registry state and real menu/context regression. |
| LmDialog | title/content/standardButtons and inherited Dialog API | Window-clamped at call site; body wraps | Modal focus; Escape ordinary dialogs | Specimen dismissal; protected dialog explicit choices, no auto-close. |
| LmPopover | inherited Popup API | semantic surface/outline/corners/pageMargin | Popup focus scope; Escape/outside dismissal; caller establishes content focus target | Color/split specimens; full screen-reader announcements future. |
| LmNotification | `text`, severity info/error/warning/success | Wraps text, semantic roles, no disappearing timer | StaticText name includes message | Actual fixture status; live-region announcement testing future. |
| LmDocumentView | Native ModernDocumentView session/commands/zoom/scroll API | Fill canvas, public QQuickItem scene graph; geometry uses real caret | Public accessibleLabel/Description and backend TextInterface subset | Real renderer/IME/input/a11y suite; full document accessibility limitations separate. |

Common button states are implemented in `LmButton`; semantic controls inherit those states where appropriate. Dialogs, menus and pickers retain Qt Controls behavior and get semantic surfaces/text/palette. Colors, spacing, type, corners, target sizes and focus come from `LmTheme`. Shadows are intentionally absent; elevation is conveyed by surface and outline. Animation token is reserved; no animation is required for component completion.

Tests must never call a specimen event a successful Writer command. Images and tables have explicit disabled **NOT IMPLEMENTED** commands. The `CommandRegistry::triggered` spy and absence of a helper process prove fixture scenario selection does not call Core. The live regression remains the evidence for actual commands.
