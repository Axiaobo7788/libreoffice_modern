# Semantic skin and token architecture

The executable starts Qt Quick Controls **Basic** before loading any QML. Every business component uses the `Lm*` semantic components and `LmTheme` roles. LO Modern and MD3 are runtime semantic skins over that single Basic foundation. Density and color mode are independent. There are no imports of mutually exclusive Material/Universal/native control styles in business QML.

Qt's official [QQuickStyle documentation](https://doc.qt.io/qt-6/qquickstyle.html) requires style selection before QML types register and rules out changing the global style afterwards. The official [style selection documentation](https://doc.qt.io/qt-6/qtquickcontrols-styles.html) also explains that compile-time style selection cannot support runtime changes and lists platform-specific style availability. Thus this lab's switch changes semantic tokens, never calls `setStyle()` after load. Documentation versions may advance; implementation was built against the installed Qt 6.11.2.

`LmTheme.qml` is a small semantic configuration/token facade, not an application state container. It owns `skin`, `density`, `colorMode`, `dark` compatibility input, `highContrast`, `language`, and resolved semantic metrics/colors. It does not own sessions, commands, document text, model selection or platform paths. The JSON specification defines units, values and supported/reserved token states; no motion or shadow implementation is claimed solely because a token exists.

- LO Modern uses restrained green accent, small corners and compact office hierarchy.
- MD3 uses violet accent, larger corners and the same semantic states. It is an MD3-inspired optional skin, not a claim of complete Google Material component compliance.
- Light/Dark/Follow System resolve the same roles. Follow System reads the actual Qt SystemPalette window brightness; automatic changes depend on the platform plugin exposing palette updates. [SystemPalette](https://doc.qt.io/qt-6/qml-qtquick-systempalette.html) provides native palette roles. Physical OS theme switching is not proven by a screenshot.
- High Contrast replaces semantic roles with black/white and high visibility accent, square corners and 3 px focus. This is a selectable application mode; OS high contrast preference propagation is future work.
- Compact/Standard/Touch control sizes are 30/36/48 logical pixels, independent of skin. Touch targets remain at least 48 px, including status controls.
- English/Chinese shell and command presentation switch at runtime. Canonical registry IDs/labels remain stable. Current C++ palette search uses canonical English labels/IDs; this is explicitly a localization limitation rather than a duplicated QML command list.

| System Native boundary | Current conclusion |
|---|---|
| Linux | Native window decoration, file dialog, clipboard and input context can be retained. Qt Basic shell does not claim to reproduce KDE widgets. Linux Fusion is platform-oriented rather than a native KDE widget implementation. |
| Windows | Qt's Windows style is platform-specific. Prototype at startup behind the semantic contract; no Windows kit/runtime run this phase. |
| macOS | Qt macOS style and native menus require an actual macOS deployment/runtime. No self-drawn substitute is accepted as native completion. |
| Android/iOS | Native dialog/input/file access and supported style availability differ. Qt mobile kits/device validation remain required; no inference from a narrow desktop window. |

Next research: startup-selected true platform style behind the same semantics, with a restart-required mode if necessary. First isolate components whose custom backgrounds would override native painting. Do not advertise runtime System Native switching until those variants and their actual platform behavior are tested.

States are Normal, Hover, Pressed, Checked, Disabled and Keyboard Focus. Color is not the sole state cue: native checked/enabled/accessibility state and focus borders remain. Normal text and muted text target contrast >=4.5:1, focus/accent against surface >=3:1; DesignLabTests checks the resolved roles across LO/MD3/Light/Dark, all densities and High Contrast. These role-level checks do not replace full accessibility/device review.

Popover keyboard behavior follows Qt's [Popup documentation](https://doc.qt.io/qt-6/qml-qtquick-controls-popup.html): Escape closure requires active popup focus. LmPopover requests focus, and ColorPicker explicitly focuses its current swatch and restores the invoking picker on dismissal.
