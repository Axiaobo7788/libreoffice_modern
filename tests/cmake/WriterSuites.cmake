# Writer backend domain test suites (M0T-2).
# Included from tests/CMakeLists.txt; paths are relative to tests/.

lm_add_test_executable(writer-character-styles-tests
  SOURCES writer/WriterCharacterStylesTests.cpp
  LINKS lm_test_support
  NEEDS_WORKER NEEDS_ORACLES)

lm_register_ctest(
  NAME writer-character-styles-contract
  TARGET writer-character-styles-tests
  CASES
    fontCatalogueBounds
    nativeFontCatalogue
    nativeParagraphStyleContract
    nativeCharacterStyleContract
    paragraphStyleUpdateWorkflow
    paragraphStyleCreationWorkflow
    paragraphStyleDeletionWorkflow
    paragraphStyleRegistryWorkflow
    nativeSelectionAndTypedArguments
    authoritativeCharacterSelectionStateGuards
    mixedScriptFontWorkflow
    readOnlyRejectsFormatting
    registryFontWorkflow
    fontSizeStepWorkflow
    fontColorWorkflow
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_FORMATTING
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 360
  CTEST_TIMEOUT 390
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME writer-character-effects-contract
  TARGET writer-character-styles-tests
  CASES
    escapementWorkflow
    strikeoutWorkflow
    shadowAndOutlineFontWorkflow
    clearDirectFormattingWorkflow
    clearDirectFormattingNativeNoOp
    formatPaintbrushWorkflow
    saveThenFormatAgain
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_FORMATTING
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME writer-character-textcase-dialog-contract
  TARGET writer-character-styles-tests
  CASES
    characterTransactionPayloadGuards
    textCaseWorkflow
    textCaseExtendedModesWorkflow
    specialCharacterWorkflow
    characterFormatDialogWorkflow
    characterFormatPreservesUnlistedSize
    shadowAndOutlineStateAndArgumentGuards
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_FORMATTING
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME writer-character-styles-fault
  TARGET writer-character-styles-tests
  CASES
    formattingCrashAndRestart
    textCaseCrashRecovery
    specialCharacterCrashRecovery
    paragraphStyleUpdateCrashRecovery
    paragraphStyleCreationCrashRecovery
    paragraphStyleDeletionCrashRecovery
    formatPaintbrushCrashRecovery
    characterFormatDialogCrashRecovery
    textCaseGuardsAndRecovery
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS FAULT
  DOMAIN WRITER_FORMATTING
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 360
  CTEST_TIMEOUT 390
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_add_test_executable(writer-paragraph-lists-tests
  SOURCES writer/WriterParagraphListsTests.cpp
  LINKS lm_test_support
  NEEDS_WORKER NEEDS_ORACLES)

lm_register_ctest(
  NAME writer-paragraph-lists-contract
  TARGET writer-paragraph-lists-tests
  CASES
    nativeLineSpacingContract
    lineSpacingRegistryWorkflow
    paragraphAlignmentWorkflow
    paragraphDirectionWorkflow
    paragraphSpacingRegistryWorkflow
    paragraphIndentDialogWorkflow
    paragraphProportionalSpacingWorkflow
    paragraphAbsoluteSpacingWorkflow
    paragraphTabStopWorkflow
    paragraphDirectionJsonStateIsBounded
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_FORMATTING
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME writer-lists-contract
  TARGET writer-paragraph-lists-tests
  CASES
    nativeListContract
    listIndentRegistryWorkflow
    listRegistryWorkflow
    formattingMarksWorkflow
    listActionWorkflow
    listActionNativeGuard
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_FORMATTING
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME writer-list-structure-columns-contract
  TARGET writer-paragraph-lists-tests
  CASES
    pageColumnsWorkflow
    listStructureWorkflow
    listStructureNativeGuard
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_FORMATTING
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME writer-paragraph-lists-fault
  TARGET writer-paragraph-lists-tests
  CASES
    listActionCrashRecovery
    listStructureCrashRecovery
    formattingMarksCrashRecovery
    paragraphIndentDialogCrashRecovery
    pageColumnsCrashRecovery
    listStructureStateAndGuards
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS FAULT
  DOMAIN WRITER_FORMATTING
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_add_test_executable(writer-search-navigation-contract-tests
  SOURCES writer/WriterSearchNavigationContractTests.cpp
  LINKS lm_test_support
  NEEDS_WORKER NEEDS_ORACLES)

lm_register_ctest(
  NAME writer-search-nav-contract
  TARGET writer-search-navigation-contract-tests
  CASES
    physicalPageNavigationWorkflow
    physicalPageNavigationNativeGuards
    visiblePageGeometryWorkflow
    literalFindWorkflow
    regularExpressionFindNavigation
    literalFindAllWorkflow
    literalFindAllInCurrentSelection
    literalFindNativeGuards
    physicalPageNavigationSelectedGuards
    physicalPageGeometryBounds
    visiblePageGeometryParserAndGenerationGuards
    literalDiacriticCompatibilityGuard
    regularExpressionCompatibilityGuard
    writerViewLayoutWorkflow
    writerSelectionModeWorkflow
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_SEARCH
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME writer-search-replace-contract
  TARGET writer-search-navigation-contract-tests
  CASES
    literalReplaceWorkflow
    literalReplaceAllWorkflow
    literalReplaceLastMatchAndSelectionInvalidation
    regularExpressionReplaceWorkflow
    identicalParagraphsSingleReplace
    regularExpressionReplaceEdgeCases
    regularExpressionReplaceAllWorkflow
    regularExpressionScopedFindAllWorkflow
    regularExpressionScopedReplaceAllWorkflow
    literalDiacriticWorkflow
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_SEARCH
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 360
  CTEST_TIMEOUT 390
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_add_test_executable(writer-search-navigation-fault-tests
  SOURCES writer/WriterSearchNavigationFaultTests.cpp
  LINKS lm_test_support
  NEEDS_WORKER NEEDS_QML NEEDS_ORACLES)

lm_register_ctest(
  NAME writer-navigation-fault
  TARGET writer-search-navigation-fault-tests
  CASES
    physicalPageNavigationLifecycle
    visiblePageGeometryHelperRestart
    literalFindLifecycle
    writerViewLayoutFaultRecovery
    writerSelectionModeFaultRecovery
    physicalPageMalformedReceipt
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS FAULT
  DOMAIN WRITER_SEARCH
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME writer-search-fault
  TARGET writer-search-navigation-fault-tests
  CASES
    literalReplaceAllCrashRecovery
    literalReplaceCrashRecovery
    regularExpressionReplaceCrashRecovery
    literalSearchMalformedReceipt
    literalFindAllMalformedReceipt
    literalReplaceMalformedReceipt
    literalReplaceAllMalformedReceipt
    regularExpressionReplaceMalformedReceipt
    workerMalformedSearchReplaceDoesNotStallIpc
    literalSearchAvailabilityBinding
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS FAULT
  DOMAIN WRITER_SEARCH
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_add_test_executable(writer-review-tests
  SOURCES writer/WriterReviewTests.cpp
  LINKS lm_test_support
  NEEDS_WORKER NEEDS_ORACLES)

lm_register_ctest(
  NAME writer-review-redlines-contract
  TARGET writer-review-tests
  CASES
    redlineContractValidation
    redlineWorkflow
    redlineToNextSingleWorkflow
    redlineToNextWorkflow
    redlineBulkWorkflow
    redlineReinstateWorkflow
    trackedChangesVisibilityWorkflow
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_REVIEW
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME writer-review-comments-contract
  TARGET writer-review-tests
  CASES
    commentActionsValidation
    commentCatalogueValidation
    commentWorkflow
    commentNavigationMultiPageWorkflow
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_REVIEW
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 240
  CTEST_TIMEOUT 270
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME writer-review-fault
  TARGET writer-review-tests
  CASES
    redlineCrashRecovery
    redlineBulkCrashRecovery
    redlineToNextCrashRecovery
    redlineReinstateGuardsAndCrashRecovery
    commentCrashRecovery
    trackedChangesVisibilityCrashRecovery
    commentNavigationStaleAndAmbiguousGuards
    reinstateTrackedChangeStateAndGuards
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS FAULT
  DOMAIN WRITER_REVIEW
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_add_test_executable(writer-insert-fields-breaks-tests
  SOURCES writer/WriterInsertFieldsBreaksTests.cpp
  LINKS lm_test_support
  NEEDS_WORKER NEEDS_ORACLES)

lm_register_ctest(
  NAME writer-insert-fields-contract
  TARGET writer-insert-fields-breaks-tests
  CASES
    unsafeFieldUpdateRawDispatchRejected
    untypedContentControlRawDispatchRejected
    footnoteWorkflow
    endnoteWorkflow
    plainTextContentControlWorkflow
    pageNumberFieldWorkflow
    pageCountFieldWorkflow
    fixedDateFieldWorkflow
    titleFieldWorkflow
    noteNativeGuards
    fieldUpdateWorkflow
    currentFieldUpdateWorkflow
    formulaObjectWorkflow
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_FIELDS
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME writer-insert-breaks-contract
  TARGET writer-insert-fields-breaks-tests
  CASES
    lineBreakWorkflow
    nonBreakingSpaceNativeGuards
    nonBreakingHyphenNativeGuards
    softHyphenNativeGuards
    nonBreakingSpaceWorkflow
    nonBreakingHyphenWorkflow
    softHyphenWorkflow
    columnBreakNativeGuards
    columnBreakWorkflow
    pageBreakWorkflow
    pageBreakNativeGuard
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_FIELDS
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME writer-insert-fields-fault
  TARGET writer-insert-fields-breaks-tests
  CASES
    plainTextContentControlCrashRecovery
    footnoteCrashRecovery
    endnoteCrashRecovery
    pageNumberFieldCrashRecovery
    pageCountFieldCrashRecovery
    fixedDateFieldCrashRecovery
    titleFieldCrashRecovery
    fieldUpdateCrashRecovery
    fieldUpdateLateResult
    currentFieldUpdateFaultRecovery
    formulaObjectCrashRecovery
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS FAULT
  DOMAIN WRITER_FIELDS
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME writer-insert-breaks-fault
  TARGET writer-insert-fields-breaks-tests
  CASES
    lineBreakCrashRecovery
    nonBreakingSpaceCrashRecovery
    nonBreakingHyphenCrashRecovery
    softHyphenCrashRecovery
    columnBreakCrashRecovery
    pageBreakCrashGuard
    pageBreakLateReceipt
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS FAULT
  DOMAIN WRITER_FIELDS
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_add_test_executable(writer-structure-links-toc-contract-tests
  SOURCES writer/WriterStructureLinksTocContractTests.cpp
  LINKS lm_test_support
  NEEDS_WORKER NEEDS_ORACLES)

lm_register_ctest(
  NAME writer-structure-links-contract
  TARGET writer-structure-links-toc-contract-tests
  CASES
    indexEntryWorkflow
    hyperlinkWorkflow
    hyperlinkOpenNativePreflight
    bookmarkWorkflow
    bookmarkNavigationWorkflow
    bookmarkDeletionWorkflow
    bookmarkNativeGuards
    referenceWorkflow
    sectionNativeGuards
    documentPropertiesWorkflow
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_STRUCTURE
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME writer-structure-sections-toc-contract
  TARGET writer-structure-links-toc-contract-tests
  CASES
    sectionWorkflow
    sectionRenameWorkflow
    sectionRemovalWorkflow
    tableCaptionWorkflow
    imageCaptionWorkflow
    tableOfContentsWorkflow
    tableOfContentsUpdateWorkflow
    tableOfContentsEditWorkflow
    tableOfContentsRemovalWorkflow
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_STRUCTURE
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_add_test_executable(writer-structure-links-toc-fault-tests
  SOURCES writer/WriterStructureLinksTocFaultTests.cpp
  LINKS lm_test_support
  NEEDS_WORKER)

lm_register_ctest(
  NAME writer-bookmarks-navigation-fault
  TARGET writer-structure-links-toc-fault-tests
  CASES
    bookmarkCrashRecovery
    bookmarkNavigationLifecycle
    bookmarkNavigationAmbiguousReceiptQuarantinesSession
    bookmarkCatalogueRefreshBeforeSafeRejectionIsRetryable
    bookmarkCatalogueReplacementQuarantinesAmbiguousNavigation
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS FAULT
  DOMAIN WRITER_STRUCTURE
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME writer-bookmarks-deletion-fault
  TARGET writer-structure-links-toc-fault-tests
  CASES
    bookmarkDeletionSafeNoOpRestoresPriorDirtyBoundary
    bookmarkDeletionDeadlineKeepsLateSafeNoOpQuarantined
    bookmarkDeletionAmbiguousResultQuarantinesSession
    bookmarkDeletionHelperFailureIsTerminal
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS FAULT
  DOMAIN WRITER_STRUCTURE
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME writer-sections-rename-fault
  TARGET writer-structure-links-toc-fault-tests
  CASES
    sectionCrashRecovery
    sectionRenameCrashRecovery
    sectionRenameAmbiguousResultQuarantinesSession
    sectionRenameTimeoutQuarantinesLateWorker
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS FAULT
  DOMAIN WRITER_STRUCTURE
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME writer-sections-removal-fault
  TARGET writer-structure-links-toc-fault-tests
  CASES
    sectionRemovalCrashRecovery
    sectionRemovalAmbiguousResultQuarantinesSession
    sectionRemovalTimeoutQuarantinesLateWorker
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS FAULT
  DOMAIN WRITER_STRUCTURE
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME writer-links-captions-fault
  TARGET writer-structure-links-toc-fault-tests
  CASES
    indexEntryCrashRecovery
    hyperlinkCrashRecovery
    hyperlinkOpenCrashRecovery
    referenceCrashRecovery
    tableCaptionCrashRecovery
    tableCaptionLateResult
    imageCaptionCrashRecovery
    imageCaptionLateResult
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS FAULT
  DOMAIN WRITER_STRUCTURE
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME writer-toc-properties-fault
  TARGET writer-structure-links-toc-fault-tests
  CASES
    tableOfContentsUpdateCrashRecovery
    tableOfContentsUpdateLateResult
    tableOfContentsEditCrashRecovery
    tableOfContentsEditLateResult
    tableOfContentsRemovalCrashRecovery
    tableOfContentsRemovalLateResult
    tableOfContentsCrashRecovery
    documentPropertiesCrashRecovery
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS FAULT
  DOMAIN WRITER_STRUCTURE
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_add_test_executable(writer-proofreading-tests
  SOURCES writer/WriterProofreadingTests.cpp
  LINKS lm_test_support
  NEEDS_WORKER NEEDS_ORACLES)

lm_register_ctest(
  NAME writer-proofreading-contract
  TARGET writer-proofreading-tests
  CASES
    languageSelectionWorkflow
    languageSelectionScopes
    onlineAutoFormatWorkflow
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_PROOFREADING
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 180
  CTEST_TIMEOUT 210
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME writer-proofreading-fault
  TARGET writer-proofreading-tests
  CASES
    languageSelectionCrashRecovery
    onlineAutoFormatCrashRecovery
    onlineAutoFormatStateAndGuards
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS FAULT
  DOMAIN WRITER_PROOFREADING
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 240
  CTEST_TIMEOUT 270
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_add_test_executable(writer-table-guards-tests
  SOURCES writer/WriterTableGuardsTests.cpp
  LINKS lm_test_support
  NEEDS_WORKER NEEDS_ORACLES)

lm_register_ctest(
  NAME writer-table-guards-contract
  TARGET writer-table-guards-tests
  CASES
    tableSelectionCannotMasqueradeAsCollapsedCursor
    sortPreparationIsSingleUseAndContextBound
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_TABLE
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 120
  CTEST_TIMEOUT 150
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME writer-table-guards-fault
  TARGET writer-table-guards-tests
  CASES
    sortSafeNoOpRestoresBoundaryAndUncertainResultQuarantines
    tableToTextSafeLookingResultWithoutNoMutationProofQuarantines
    tableToTextSafeNoOpRestoresPriorDirtyBoundary
    textToTableNativeSelectionPreparationIsBoundAndInvalidated
    textToTableSafeNoOpRestoresBoundaryAndTypedOnlyFailureQuarantines
    textToTableTimeoutAndSaveSerializationFailClosed
    textToTableHelperFailureQuarantinesAndReopenClears
    tableToTextResultIdentitySafeNoOpAndQuarantine
    splitTableGuardsAndRecovery
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS FAULT
  DOMAIN WRITER_TABLE
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_add_test_executable(writer-image-guards-tests
  SOURCES writer/WriterImageGuardsTests.cpp
  LINKS lm_test_support
  NEEDS_WORKER)

lm_register_ctest(
  NAME writer-image-guards-contract
  TARGET writer-image-guards-tests
  CASES
    graphicSelectionIdentityContract
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_IMAGES
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 90
  CTEST_TIMEOUT 120
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME writer-image-guards-fault
  TARGET writer-image-guards-tests
  CASES
    imageArrangeStateAndGuards
    imageAlignStateAndGuards
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS FAULT
  DOMAIN WRITER_IMAGES
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 240
  CTEST_TIMEOUT 270
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

# --- M0T-4 Image domain suites (split from ImageTests.cpp + FoundationTests.cpp) ---
lm_add_test_executable(image-tests
  SOURCES ImageTests.cpp
  NEEDS_WORKER NEEDS_ORACLES)

lm_register_ctest(
  NAME image-insert-replace-resize-contract
  TARGET image-tests
  CASES
    embeddedImageApiWorkflow
    imageReplacementWorkflow
    imageResizeWorkflow
  MODE GUI_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_IMAGES
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 180
  CTEST_TIMEOUT 210
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME image-wrap-contract
  TARGET image-tests
  CASES
    imageWrapNativeGuard
    imageWrapImmediateSave
    imageWrapWorkflow
  MODE GUI_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_IMAGES
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 240
  CTEST_TIMEOUT 270
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME image-anchor-contract
  TARGET image-tests
  CASES
    imageAnchorWorkflow
  MODE GUI_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_IMAGES
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 180
  CTEST_TIMEOUT 210
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME image-arrange-contract
  TARGET image-tests
  CASES
    imageArrangeNativeGuard
    imageArrangeWorkflow
    imageArrangeThreeStepAndBoundaryNoOps
  MODE GUI_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_IMAGES
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 180
  CTEST_TIMEOUT 210
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME image-align-contract
  TARGET image-tests
  CASES
    imageAlignNativeGuard
    imageAlignWorkflow
    imageAlignAsCharAndNoOps
  MODE GUI_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_IMAGES
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 210
  CTEST_TIMEOUT 240
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME image-fault
  TARGET image-tests
  CASES
    embeddedImageCrashRecovery
    imageReplacementCrashRecovery
    imageWrapCrashRecovery
    imageResizeCrashRecovery
    imageAnchorCrashRecovery
  MODE GUI_PRIVATE
  EVIDENCE_CLASS FAULT
  DOMAIN WRITER_IMAGES
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 180
  CTEST_TIMEOUT 210
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

# --- M0T-4 Document Export / Import suites (split from FoundationTests.cpp) ---
lm_add_test_executable(writer-export-import-tests
  SOURCES writer/WriterExportImportTests.cpp
  NEEDS_WORKER NEEDS_ORACLES)

lm_register_ctest(
  NAME writer-export-import-contract
  TARGET writer-export-import-tests
  CASES
    saveCopyIdentityAndFailure
    saveCopyNativeBypassProtection
    epubExportIdentityHistoryAndFailure
    htmlExportIdentityHistoryAndFailure
    epubExportNativeBypassProtection
    documentInsertionApiWorkflow
    documentImportPreservesUndoOnUnsupportedPageStyle
  MODE GUI_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN DOCUMENT_EXPORT
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 240
  CTEST_TIMEOUT 270
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME writer-export-pdf-contract
  TARGET writer-export-import-tests
  CASES
    pdfExportIdentityAndFailure
    pdfExportImageCompression
    pdfExportPhysicalPages
  MODE GUI_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN DOCUMENT_EXPORT
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 180
  CTEST_TIMEOUT 210
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME writer-export-import-fault
  TARGET writer-export-import-tests
  CASES
    saveCopyTimeoutCrashAndRestart
    pdfExportTimeoutAndCrash
    epubExportTimeoutAndCrash
    epubExportCrashRecovery
    documentInsertionCrashRecovery
  MODE GUI_PRIVATE
  EVIDENCE_CLASS FAULT
  DOMAIN DOCUMENT_EXPORT
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

# --- M0T-4 Table Structure / Select / Split / Distribute suites ---
lm_add_test_executable(writer-table-structure-tests
  SOURCES writer/WriterTableStructureTests.cpp
  NEEDS_WORKER NEEDS_ORACLES)

lm_register_ctest(
  NAME table-insertion
  TARGET writer-table-structure-tests
  CASES
    tableNativePreDispatchRejection
    tableNativeCellContextRejection
    tableInsertionApiWorkflow
    tableInsertionOptionsWorkflow
  MODE GUI_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_TABLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 180
  CTEST_TIMEOUT 210
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME table-structure
  TARGET writer-table-structure-tests
  CASES tableStructureWorkflow
  MODE GUI_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_TABLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 120
  CTEST_TIMEOUT 150
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME table-delete
  TARGET writer-table-structure-tests
  CASES tableDeleteWorkflow
  MODE GUI_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_TABLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 120
  CTEST_TIMEOUT 150
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME table-select
  TARGET writer-table-structure-tests
  CASES selectTableWorkflow selectCellRowColumnWorkflow
  MODE GUI_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_TABLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 180
  CTEST_TIMEOUT 210
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME table-split
  TARGET writer-table-structure-tests
  CASES splitTableCellWorkflow
  MODE GUI_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_TABLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 120
  CTEST_TIMEOUT 150
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME table-split-table
  TARGET writer-table-structure-tests
  CASES splitTableWorkflow
  MODE GUI_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_TABLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 240
  CTEST_TIMEOUT 270
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME table-distribute-rows
  TARGET writer-table-structure-tests
  CASES tableDistributeRowsContract tableDistributeRowsWorkflow
  MODE GUI_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_TABLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 240
  CTEST_TIMEOUT 270
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME table-structure-fault
  TARGET writer-table-structure-tests
  CASES
    tableInsertionFaultRecovery
    tableStructureFaultRecovery
    tableDeleteFaultRecovery
    selectTableFaultRecovery
  MODE GUI_PRIVATE
  EVIDENCE_CLASS FAULT
  DOMAIN WRITER_TABLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 240
  CTEST_TIMEOUT 270
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME table-split-distribute-fault
  TARGET writer-table-structure-tests
  CASES
    splitTableCellFaultRecovery
    splitTableFaultRecovery
    tableDistributeRowsFaultRecovery
  MODE GUI_PRIVATE
  EVIDENCE_CLASS FAULT
  DOMAIN WRITER_TABLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 240
  CTEST_TIMEOUT 270
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

# --- M0T-4 Table Format / Layout / Convert / Sort suites ---
lm_add_test_executable(writer-table-format-convert-tests
  SOURCES writer/WriterTableFormatConvertTests.cpp
  NEEDS_WORKER NEEDS_ORACLES)

lm_register_ctest(
  NAME table-borders
  TARGET writer-table-format-convert-tests
  CASES tableBorderArguments tableBorderWorkflow
  MODE GUI_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_TABLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 180
  CTEST_TIMEOUT 210
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME table-cell-background
  TARGET writer-table-format-convert-tests
  CASES tableCellBackgroundArguments tableCellBackgroundWorkflow
  MODE GUI_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_TABLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 180
  CTEST_TIMEOUT 210
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME table-cell-vertical-alignment
  TARGET writer-table-format-convert-tests
  CASES tableCellVerticalAlignmentContract tableCellVerticalAlignmentWorkflow
  MODE GUI_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_TABLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 180
  CTEST_TIMEOUT 210
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME table-layout
  TARGET writer-table-format-convert-tests
  CASES tableLayoutWorkflow
  MODE GUI_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_TABLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 180
  CTEST_TIMEOUT 210
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME table-convert
  TARGET writer-table-format-convert-tests
  CASES tableToTextWorkflow
  MODE GUI_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_TABLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 180
  CTEST_TIMEOUT 210
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME table-text-to-table-preflight
  TARGET writer-table-format-convert-tests
  CASES textToTableContractPreflight
  MODE GUI_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_TABLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 180
  CTEST_TIMEOUT 210
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME table-text-to-table
  TARGET writer-table-format-convert-tests
  CASES textToTableWorkflow
  MODE GUI_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_TABLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

# Resolves pre-split inventory anomaly #1: sortSelectionWorkflow was previously
# compiled into table-tests without a CTest registration.
lm_register_ctest(
  NAME table-sort
  TARGET writer-table-format-convert-tests
  CASES sortSelectionWorkflow
  MODE GUI_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_TABLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 180
  CTEST_TIMEOUT 210
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME table-format-fault
  TARGET writer-table-format-convert-tests
  CASES
    tableBorderFaultRecovery
    tableCellBackgroundFaultRecovery
    tableCellVerticalAlignmentFaultRecovery
    tableLayoutFaultRecovery
  MODE GUI_PRIVATE
  EVIDENCE_CLASS FAULT
  DOMAIN WRITER_TABLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 240
  CTEST_TIMEOUT 270
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME table-convert-sort-fault
  TARGET writer-table-format-convert-tests
  CASES
    tableToTextFaultRecovery
    textToTableFaultRecovery
    sortSelectionFaultRecovery
  MODE GUI_PRIVATE
  EVIDENCE_CLASS FAULT
  DOMAIN WRITER_TABLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 180
  CTEST_TIMEOUT 210
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")
