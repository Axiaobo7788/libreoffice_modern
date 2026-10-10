# LibreOffice Modern Productivity Language v1

Status: **historical v1 experiment, implemented with limitations**. LO Modern/MD3 and their existing Design Lab remain available, but the current product priority is faithful official Writer 25.8.3.2 Classic replication. This document's shallow-command-row and adaptive regrouping rules apply to the Modern experiment; they do not override [Classic structure/order](classic-reference.md) or justify removing official entries. See [current state](../agent/STATE.md). The architecture remains ACCEPT WITH CONDITIONS.

The earlier experiment targets an open document workspace, with content occupying the center and tools appearing in response to deliberate user intent. It keeps LibreOffice's document formats and office capabilities as the feature reference. LO Modern and the optional MD3 skin change the same semantic controls rather than introducing another command system; neither defines the current Classic acceptance criterion.

| Principle | Concrete rule | Observable acceptance |
|---|---|---|
| Content-first | Inspector and Navigator start collapsed. Selecting an image or table changes contextual tools, never opens a sidebar. | Initial `inspectorOpen=false`; switching image/table fixtures leaves its value unchanged. |
| Compact | Group frequent actions in one shallow command row; move lower frequency actions to menu/search. | Compact 30 px, Standard 36 px, Touch 48 px controls; density independent of skin. |
| Contextual | Enable/checked/value for real commands come only from CommandRegistry and Core callbacks. | A unavailable document disables real commands; fixture controls never invoke fictional UNO mappings. |
| Adaptive | Reduce toolbar groups before reducing document width. Optional panels become explicit drawers below 1050 px. | 1440/1280 desktop, 800 tablet, 390 phone test layouts. No persistent side panel on tablet/phone. |
| Command-driven | Menu, palette, keyboard and toolbar share command IDs and dispatch. | Existing real command surface regression remains; coverage CSV states gaps and fallback requirements. |
| Native-feeling | Use platform window management, file dialogs, clipboard and input method integration. Match platform conventions through adapters. | Linux behavior tested; native control styles on other OSes remain research, not a hand drawn imitation. |
| Accessible | Use named semantic controls, visible focus, sufficient contrast and keyboard exits. Real document text comes from the backend. | Shell contrast/interface/focus tests plus separate real document accessibility report. |
| Cross-platform | QML contains no Linux file paths or LOK input constants. Platform deployment and backend capability determine supported behavior. | Explicit per-platform status; no claim of Android/iOS acceptance from desktop screenshots. |

User attention takes precedence over decoration. Color identifies states and groups, but a checked control also has a checked state; errors and warnings include text. Disabled commands stay discoverable in menus and the coverage table. Unsupported image/table commands are shown only as clearly disabled **NOT IMPLEMENTED** specimens inside the Design Lab.

The shell preserves document mode, model scale lab and design mode in one application. Design fixtures carry a persistent warning and their own editor accessibility name. Edits to fixtures never change the live Writer document. The live palette/menu still target the live document, as explained in the fixture banner.

This language does not import Office/WPS ribbon structure or entire Fluent/Material navigation. MD3 is an optional color, shape and state vocabulary on the same structure. System Native is a future platform presentation mode that must use actual supported controls and integrations; it is not a third set of guessed pixels.
