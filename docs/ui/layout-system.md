# Independent layout, skin and density

Layout is a shell property: `Main.layoutMode`. Classic Reference (0) uses the generated official hierarchy and two toolbars. Modern experiment (1) retains the earlier compact command bar for comparison. Tabbed and Compact layouts are reserved future research and cannot be selected yet.

Skin is `LmTheme.skin`: LO Modern (0) or Material 3 (1). It selects colors, shape and visual state treatment. System Native remains future research. Skin must not reorder or invent commands.

Density is `LmTheme.density`: Compact (0, 30px controls), Standard (1, 36px), Touch (2, 48px). It selects control/row height, padding and spacing. Narrow-screen overflow retains the official order and usable targets rather than squeezing controls below their density size.

Language, color mode and high contrast are independent theme dimensions. The supported application locales and the boundary between Modern-owned catalogues and official LibreOffice labels are defined in [localization](localization.md). Complete translation of unimplemented upstream English reference labels remains pending. QML components use the shared semantic tokens. Layout data carries no theme values and dispatches only existing registry IDs.

The official menu is keyboard dismissible, restores trigger focus, and has bounded geometry. Enter activates an enabled current entry; nested hierarchy retains a back path. Desktop toolbars use a More commands popup for clipped items. Overflowing desktop menus keep a separate scrollbar gutter. Optional sidebar consumes a layout column on desktop and a drawer on narrower screens. UI assertions verify region order, minimum canvas area, popup bounds, themes, labels and contrast; screenshots require separate visual inspection.

Classic desktop also has a presentation selection. Auto resolves a supported reference or Qt
Generic. Breeze and Adwaita provide their own Compact field and band minimums while Standard and
Touch retain the existing shared target contracts. Explicit pack selection never changes
`layoutMode`, `skin`, locale, command structure, document zoom or window decoration. The same
Classic components consume the selected palette, font and control state metrics. Appearance is
session-scoped in the existing development UI. See the
[Classic desktop style contract](theme-architecture.md#classic-desktop-presentation).

The toolbars allocate the tallest selector and separate band insets. The selector and its
editable value use one font. Larger fonts can move later commands into More commands while
preserving order and target size. The ruler sizes its numeral face independently and uses the
workspace role for the area surrounding the page. The [Classic reference family](classic-reference.md#classic-source-and-platform-reference-family--2026-11-18)
records the source, display, scale and runtime qualifiers.
