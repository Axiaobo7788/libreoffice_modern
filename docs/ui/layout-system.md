# Independent layout, skin and density

Layout is a shell property: `Main.layoutMode`. Classic Reference (0) uses the generated official hierarchy and two toolbars. Modern experiment (1) retains the earlier compact command bar for comparison. Tabbed and Compact layouts are reserved future research and cannot be selected yet.

Skin is `LmTheme.skin`: LO Modern (0) or Material 3 (1). It selects colors, shape and visual state treatment. System Native remains future research. Skin must not reorder or invent commands.

Density is `LmTheme.density`: Compact (0, 30px controls), Standard (1, 36px), Touch (2, 48px). It selects control/row height, padding and spacing. Narrow-screen overflow retains the official order and usable targets rather than squeezing controls below their density size.

Language, color mode and high contrast are independent theme dimensions. The supported application locales and the boundary between Modern-owned catalogues and official LibreOffice labels are defined in [localization](localization.md). Complete translation of unimplemented upstream English reference labels remains pending. QML components use the shared semantic tokens. Layout data carries no theme values and dispatches only existing registry IDs.

The official menu is keyboard dismissible, restores trigger focus, and has bounded geometry. Enter activates an enabled current entry; nested hierarchy retains a back path. Desktop toolbars use a More commands popup for clipped items. Overflowing desktop menus keep a separate scrollbar gutter. Optional sidebar consumes a layout column on desktop and a drawer on narrower screens. UI assertions verify region order, minimum canvas area, popup bounds, themes, labels and contrast; screenshots require separate visual inspection.

Production Classic desktop can use Qt's active Window and Base palette roles for the frame and
formatting selectors. The shell enables this pairing only when it matches the selected appearance
and preserves legibility for the retained text and arrow roles. The editable field and arrow keep
distinct allocations. The [Classic reference family](classic-reference.md#classic-source-and-platform-reference-family--2026-11-18)
records the evidence for the structure, VCL sizing, backend and theme.

Compact Classic production uses the application startup font to allocate its two default toolbar
bands. The tallest selector sets the content height and the band adds separate vertical insets.
The selector and its editable value use the same font. Larger fonts can move later commands into
More commands while keeping their order and target size. Design Lab and the other layout, skin
and density combinations retain their own sizing. The horizontal ruler sizes the numeral face
separately from toolbar controls, and shares the workspace palette with the page surroundings.
[The KDE machine checkpoint](classic-parity.md#classic-shell-pass-1-machine-checkpoint) records the
default and 15 pt scenes with the same physical capture, logical client geometry and paper size.
