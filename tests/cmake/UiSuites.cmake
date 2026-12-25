# Classic UI domain test suites (M0T-3, decomposed from retired DesignLabTests.cpp).
# Included from tests/CMakeLists.txt; paths are relative to tests/.

# 1. Classic shell chrome, design fixtures, contrast, menus, toolbars & publish-evidence owner
lm_add_test_executable(classic-shell-chrome-ui-tests
  SOURCES ui/ClassicShellChromeUiTests.cpp
  LINKS lm_test_qml_support
  NEEDS_WORKER NEEDS_QML NEEDS_TRANSLATIONS NEEDS_SOURCE_COMMIT)

lm_register_ctest(
  NAME classic-shell-chrome-ui
  TARGET classic-shell-chrome-ui-tests
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS UI
  DOMAIN CLASSIC_CHROME
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 240
  CTEST_TIMEOUT 270
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

# 2. Classic view, sidebar, status bar, zoom, language & full-screen shell
lm_add_test_executable(classic-view-sidebar-ui-tests
  SOURCES ui/ClassicViewSidebarStatusUiTests.cpp
  LINKS lm_test_qml_support
  NEEDS_WORKER NEEDS_QML NEEDS_TRANSLATIONS NEEDS_SOURCE_COMMIT)

lm_register_ctest(
  NAME classic-view-sidebar-ui
  TARGET classic-view-sidebar-ui-tests
  CASES
    classicCollapsedSidebarRail
    classicSidebarSettingsMenuWorkflow
    classicSidebarMenuToggle
    classicSidebarDrawerIsResponsive
    classicNarrowSidebarMenuWorkflow
    classicViewVisibilityWorkflow
    classicToolbarVisibilityWorkflow
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS UI
  DOMAIN WRITER_VIEW
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 240
  CTEST_TIMEOUT 270
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME classic-view-status-ui
  TARGET classic-view-sidebar-ui-tests
  CASES
    classicStatusBarSegmentLayout
    classicVisiblePageStatusFollowsViewport
    classicSameGridScrollShowsEditedPixels
    classicViewportZoomWorkflow
    classicStatusBarUsesNativeDocumentState
    classicSelectionModeWorkflow
    classicLanguageStatusWorkflow
    runtimeQtTranslationWorkflow
    documentSwitchReclampsViewport
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS UI
  DOMAIN WRITER_VIEW
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 240
  CTEST_TIMEOUT 270
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME classic-view-page-zoom-rendering
  TARGET classic-view-sidebar-ui-tests
  CASES classicNonFirstPageZoomFrameMatchesFreshTile
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN CORE_RENDERING
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 120
  CTEST_TIMEOUT 150
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME classic-view-rendering-fault
  TARGET classic-view-sidebar-ui-tests
  CASES classicHelperRecoveryFrameMatchesFreshTile
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS FAULT
  DOMAIN CORE_RENDERING
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 120
  CTEST_TIMEOUT 150
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME classic-fullscreen-ui
  TARGET classic-view-sidebar-ui-tests
  CASES classicFullScreenShellWorkflow
  MODE GUI_PRIVATE
  EVIDENCE_CLASS UI
  DOMAIN CLASSIC_CHROME
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 45
  CTEST_TIMEOUT 75
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

# 3. Document lifecycle, Start Center, recent documents & paste workflows
lm_add_test_executable(classic-lifecycle-ui-tests
  SOURCES ui/ClassicLifecycleStartCenterUiTests.cpp
  LINKS lm_test_qml_support
  NEEDS_WORKER NEEDS_QML NEEDS_TRANSLATIONS NEEDS_SOURCE_COMMIT)

lm_register_ctest(
  NAME classic-lifecycle-files-ui
  TARGET classic-lifecycle-ui-tests
  CASES
    classicFileStartupFocusWorkflow
    classicSaveFromChromeFocus
    classicNewWriterWorkflow
    classicCloseWriterWorkflow
    classicReadOnlyWindowTitleWorkflow
    classicDocumentInsertionWorkflow
    classicRecentDocumentsWorkflow
    classicInterfaceLanguageOptionsWorkflow
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS UI
  DOMAIN DOCUMENT_LIFECYCLE
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 240
  CTEST_TIMEOUT 270
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME classic-start-center-clipboard-ui
  TARGET classic-lifecycle-ui-tests
  CASES
    classicNarrowStartCenterWorkflow
    classicStartCenterDropWorkflow
    classicStartModuleMenuWorkflow
    classicStartCenterRemoveRecentWorkflow
    classicStartCenterRecentActionsWorkflow
    classicPasteUnformattedWorkflow
    classicPasteSpecialWorkflow
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS UI
  DOMAIN DOCUMENT_LIFECYCLE
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 240
  CTEST_TIMEOUT 270
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

# 4. Export, save copy, word count, properties & isolated PDF/Save-As shards
lm_add_test_executable(classic-export-metadata-ui-tests
  SOURCES ui/ClassicExportMetadataUiTests.cpp
  LINKS lm_test_qml_support
  NEEDS_WORKER NEEDS_QML NEEDS_TRANSLATIONS NEEDS_ORACLES NEEDS_SOURCE_COMMIT)

lm_register_ctest(
  NAME classic-export-metadata-ui
  TARGET classic-export-metadata-ui-tests
  CASES
    classicEpubExportWorkflow
    classicGenericExportWorkflow
    classicSaveCopyWorkflow
    classicWordCountWorkflow
    classicLiveWordCountFollowsEditingAndReopen
    classicDocumentPropertiesWorkflow
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS UI
  DOMAIN DOCUMENT_EXPORT
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 240
  CTEST_TIMEOUT 270
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME classic-export-pdf-options-ui
  TARGET classic-export-metadata-ui-tests
  CASES classicPdfPageOptionsWorkflow
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS UI
  DOMAIN DOCUMENT_EXPORT
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 120
  CTEST_TIMEOUT 150
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME classic-export-pdf-fault-ui
  TARGET classic-export-metadata-ui-tests
  CASES classicPdfExportWorkflow
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS FAULT
  DOMAIN DOCUMENT_EXPORT
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 180
  CTEST_TIMEOUT 210
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME classic-save-as-picker-ui
  TARGET classic-export-metadata-ui-tests
  CASES classicSaveAsPickerWorkflow
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS UI
  DOMAIN DOCUMENT_EXPORT
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 120
  CTEST_TIMEOUT 150
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

# 5. Character formatting, fonts, styles & Character dialog UI
lm_add_test_executable(classic-character-styles-ui-tests
  SOURCES ui/ClassicCharacterStylesUiTests.cpp
  LINKS lm_test_qml_support
  NEEDS_WORKER NEEDS_QML NEEDS_TRANSLATIONS NEEDS_ORACLES NEEDS_SOURCE_COMMIT
  EXTRA_DEFS LOK_USE_UNSTABLE_API)

lm_register_ctest(
  NAME classic-styles-font-ui
  TARGET classic-character-styles-ui-tests
  CASES
    classicStylesMenuEntry
    classicQuickStylesMenuWorkflow
    classicTextContextQuickStylesWorkflow
    classicParagraphStyleSelector
    classicParagraphStyleUpdateWorkflow
    classicParagraphStyleCreationWorkflow
    classicSidebarRevealsCurrentParagraphStyle
    classicParagraphStyleSidebarWorkflow
    classicMixedScriptFontSelectors
    classicFontSelectors
    classicFontSizeStepMenuWorkflow
    classicFontColorWorkflow
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS UI
  DOMAIN WRITER_FORMATTING
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME classic-character-effects-ui
  TARGET classic-character-styles-ui-tests
  CASES
    classicEscapementWorkflow
    classicStrikeoutWorkflow
    classicShadowAndOutlineFontWorkflow
    classicTextCaseWorkflow
    classicClearDirectFormattingWorkflow
    classicFormatPaintbrushEntryWorkflow
    classicMouseFormattingKeepsDocumentFocus
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS UI
  DOMAIN WRITER_FORMATTING
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME classic-character-dialog-ui
  TARGET classic-character-styles-ui-tests
  CASES
    classicCharacterFormatDialogWorkflow
    classicCharacterCustomSizeWorkflow
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS UI
  DOMAIN WRITER_FORMATTING
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 240
  CTEST_TIMEOUT 270
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

# 6. Paragraph formatting, spacing, indents, columns, direction & list UI
lm_add_test_executable(classic-paragraph-lists-ui-tests
  SOURCES ui/ClassicParagraphListsUiTests.cpp
  LINKS lm_test_qml_support
  NEEDS_WORKER NEEDS_QML NEEDS_TRANSLATIONS NEEDS_ORACLES NEEDS_SOURCE_COMMIT)

lm_register_ctest(
  NAME classic-paragraph-lists-ui
  TARGET classic-paragraph-lists-ui-tests
  CASES
    classicFormattingMarksWorkflow
    classicListWorkflow
    classicListActionWorkflow
    classicListStructureWorkflow
    classicListIndentWorkflow
    classicLineSpacingWorkflow
    classicSidebarLineSpacingWorkflow
    classicParagraphSpacingWorkflow
    classicParagraphAlignmentWorkflow
    classicPageColumnsWorkflow
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS UI
  DOMAIN WRITER_FORMATTING
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME classic-paragraph-dialog-direction-ui
  TARGET classic-paragraph-lists-ui-tests
  CASES
    classicPropertiesSidebarWorkflow
    classicPropertiesDialogLaunchers
    classicParagraphDirectionWorkflow
    classicParagraphIndentWorkflow
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS UI
  DOMAIN WRITER_FORMATTING
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 240
  CTEST_TIMEOUT 270
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

# 7. Table creation, structure, borders, conversion & sorting UI
lm_add_test_executable(classic-table-ui-tests
  SOURCES ui/ClassicTableUiTests.cpp
  LINKS lm_test_qml_support
  NEEDS_WORKER NEEDS_QML NEEDS_TRANSLATIONS NEEDS_ORACLES NEEDS_SOURCE_COMMIT
  EXTRA_DEFS LOK_USE_UNSTABLE_API)

lm_register_ctest(
  NAME classic-table-structure-ui
  TARGET classic-table-ui-tests
  CASES
    classicTableDimensionCommit
    classicTableQuickGridWorkflow
    classicTableInsertionWorkflow
    classicTableCaptionWorkflow
    classicTableStructureWorkflow
    classicSplitTableCellWorkflow
    classicSplitTableWorkflow
    classicTableDeleteWorkflow
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS UI
  DOMAIN WRITER_TABLE
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME classic-table-format-convert-ui
  TARGET classic-table-ui-tests
  CASES
    classicTableGeometryWorkflow
    classicTableBordersWorkflow
    classicTableSelectionWorkflow
    classicPartialTableSelectionWorkflow
    classicTextToTableWorkflow
    classicTableToTextWorkflow
    classicSortWorkflow
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS UI
  DOMAIN WRITER_TABLE
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

# 8. Search, replace, regex, page navigation & pending-cancellation fault UI
lm_add_test_executable(classic-search-nav-ui-tests
  SOURCES ui/ClassicSearchNavigationUiTests.cpp
  LINKS lm_test_qml_support
  NEEDS_WORKER NEEDS_QML NEEDS_TRANSLATIONS NEEDS_ORACLES NEEDS_SOURCE_COMMIT)

lm_register_ctest(
  NAME classic-search-find-nav-ui
  TARGET classic-search-nav-ui-tests
  CASES
    classicPhysicalPageNavigation
    classicFindWorkflow
    classicFindDiacritics
    classicFindAllInReadonlySelection
    classicRepeatedDocumentNavigation
    classicFindLongDocumentAndFocus
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS UI
  DOMAIN WRITER_SEARCH
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 240
  CTEST_TIMEOUT 270
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME classic-search-replace-ui
  TARGET classic-search-nav-ui-tests
  CASES
    classicLiteralReplaceWorkflow
    classicFindReplaceCoexistsWithDocument
    classicReplaceAllInCurrentSelection
    classicRegularExpressionFindWorkflow
    classicRegularExpressionReplaceWorkflow
    classicRegularExpressionScopedWorkflow
    classicWholeWordReplaceWorkflow
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS UI
  DOMAIN WRITER_SEARCH
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME classic-search-nav-fault-ui
  TARGET classic-search-nav-ui-tests
  CASES
    classicLiteralReplaceChangedQueryWhilePending
    classicReplaceDialogFindAllChangedQueryWhilePending
    classicFindChangedOptionsWhilePending
    classicNavigationRevealCancellation
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS FAULT
  DOMAIN WRITER_SEARCH
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 240
  CTEST_TIMEOUT 270
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

# 9. Insert notes, fields, content controls, special chars, formula & breaks UI
lm_add_test_executable(classic-insert-fields-ui-tests
  SOURCES ui/ClassicInsertFieldsBreaksUiTests.cpp
  LINKS lm_test_qml_support
  NEEDS_WORKER NEEDS_QML NEEDS_TRANSLATIONS NEEDS_ORACLES NEEDS_SOURCE_COMMIT
  EXTRA_DEFS LOK_USE_UNSTABLE_API)

lm_register_ctest(
  NAME classic-insert-fields-ui
  TARGET classic-insert-fields-ui-tests
  CASES
    classicNoteWorkflow
    classicPlainTextContentControlWorkflow
    classicPageNumberFieldWorkflow
    classicPageCountFieldWorkflow
    classicFixedDateFieldWorkflow
    classicTitleFieldWorkflow
    classicFieldUpdateWorkflow
    classicSelectedFieldUpdateWorkflow
    classicSpecialCharacterWorkflow
    classicFormulaObjectWorkflow
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS UI
  DOMAIN WRITER_FIELDS
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME classic-insert-breaks-ui
  TARGET classic-insert-fields-ui-tests
  CASES
    classicLineBreakWorkflow
    classicNonBreakingSpaceWorkflow
    classicNonBreakingHyphenWorkflow
    classicSoftHyphenWorkflow
    classicColumnBreakWorkflow
    classicPageBreakWorkflow
    classicManualBreakDialogWorkflow
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS UI
  DOMAIN WRITER_FIELDS
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

# 10. Navigator bookmarks, sections, links, references, TOC & bookmark fault UI
lm_add_test_executable(classic-links-toc-ui-tests
  SOURCES ui/ClassicLinksSectionsTocUiTests.cpp
  LINKS lm_test_qml_support
  NEEDS_WORKER NEEDS_QML NEEDS_TRANSLATIONS NEEDS_ORACLES NEEDS_SOURCE_COMMIT)

lm_register_ctest(
  NAME classic-links-bookmarks-sections-ui
  TARGET classic-links-toc-ui-tests
  CASES
    classicNavigatorPageAndBookmarkWorkflow
    classicIndexEntryWorkflow
    classicBookmarkWorkflow
    classicSectionWorkflow
    classicHyperlinkWorkflow
    classicReferenceWorkflow
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS UI
  DOMAIN WRITER_STRUCTURE
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 240
  CTEST_TIMEOUT 270
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME classic-toc-ui
  TARGET classic-links-toc-ui-tests
  CASES
    classicTableOfContentsWorkflow
    classicTableOfContentsUpdateWorkflow
    classicTableOfContentsEditWorkflow
    classicTableOfContentsRemovalWorkflow
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS UI
  DOMAIN WRITER_STRUCTURE
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 240
  CTEST_TIMEOUT 270
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME classic-links-toc-fault-ui
  TARGET classic-links-toc-ui-tests
  CASES
    classicBookmarkNavigationWorkflow
    classicBookmarkDeletionWorkflow
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS FAULT
  DOMAIN WRITER_STRUCTURE
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 240
  CTEST_TIMEOUT 270
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

# 11. Review: comments, Track Changes toolbar, visibility & redlines UI
lm_add_test_executable(classic-review-ui-tests
  SOURCES ui/ClassicReviewUiTests.cpp
  LINKS lm_test_qml_support
  NEEDS_WORKER NEEDS_QML NEEDS_TRANSLATIONS NEEDS_ORACLES NEEDS_SOURCE_COMMIT)

lm_register_ctest(
  NAME classic-review-ui
  TARGET classic-review-ui-tests
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS UI
  DOMAIN WRITER_REVIEW
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

# 12. Images: caption, wrap, anchor, arrange, align, insert & replace UI
lm_add_test_executable(classic-image-ui-tests
  SOURCES ui/ClassicImageUiTests.cpp
  LINKS lm_test_qml_support
  NEEDS_WORKER NEEDS_QML NEEDS_TRANSLATIONS NEEDS_ORACLES NEEDS_SOURCE_COMMIT)

lm_register_ctest(
  NAME classic-image-ui
  TARGET classic-image-ui-tests
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS UI
  DOMAIN WRITER_IMAGES
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

# 13. Proofreading: AutoFormat, fail-closed spell UI & conditional native dictionary UI
lm_add_test_executable(classic-proofreading-ui-tests
  SOURCES ui/ClassicProofreadingUiTests.cpp
  LINKS lm_test_qml_support
  NEEDS_WORKER NEEDS_QML NEEDS_TRANSLATIONS NEEDS_ORACLES NEEDS_SOURCE_COMMIT)

lm_register_ctest(
  NAME classic-proofreading-ui
  TARGET classic-proofreading-ui-tests
  CASES
    classicOnlineAutoFormatWorkflow
    classicSpellOnlineWorkflow
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS UI
  DOMAIN WRITER_PROOFREADING
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 180
  CTEST_TIMEOUT 210
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

if(LM_TEST_DICTIONARY_EXTENSION)
  lm_register_ctest(
    NAME spelling-ui-native
    TARGET classic-proofreading-ui-tests
    CASES
      classicSpellOnlineWorkflow
      classicSpellingDialogWorkflow
      classicThesaurusWorkflow
    MODE OFFSCREEN_PRIVATE
    EVIDENCE_CLASS UI
    DOMAIN WRITER_PROOFREADING
    SCHEDULING CAN_PARALLEL
    LAUNCHER_TIMEOUT 230
    CTEST_TIMEOUT 260
    FIXTURES_REQUIRED documents
    EXTRA_ENV
      "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}"
      "LM_TEST_DICTIONARY_EXTENSION=${LM_TEST_DICTIONARY_EXTENSION}"
      "LM_LO_DICTIONARY_EXTENSION=${LM_TEST_DICTIONARY_EXTENSION}")
endif()

# 14. Classic Wayland feature UI workflows (split from ValidationTests.cpp in M0T-4)
lm_add_test_executable(classic-wayland-feature-ui-tests
  SOURCES ui/ClassicWaylandFeatureUiTests.cpp
  LINKS lm_test_isolation Qt6::DBus
  NEEDS_WORKER NEEDS_QML NEEDS_TRANSLATIONS NEEDS_ORACLES)

lm_register_ctest(
  NAME classic-wayland-feature-ui
  TARGET classic-wayland-feature-ui-tests
  MODE GUI_PRIVATE
  EVIDENCE_CLASS UI
  DOMAIN CLASSIC_WAYLAND_UI
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 240
  CTEST_TIMEOUT 270
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")
