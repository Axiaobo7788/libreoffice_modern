# Core cross-cutting test suites (M0T-2).
# Included from tests/CMakeLists.txt; paths are relative to tests/.

lm_add_test_executable(protocol-schema-tests
  SOURCES core/ProtocolSchemaTests.cpp)

lm_register_ctest(
  NAME core-protocol-schema
  TARGET protocol-schema-tests
  MODE PURE
  EVIDENCE_CLASS UNIT
  DOMAIN CORE_PROTOCOL
  SCHEDULING CAN_PARALLEL
  CTEST_TIMEOUT 30
  EXTRA_LABELS offscreen-private)

lm_add_test_executable(history-invariant-tests
  SOURCES core/HistoryInvariantTests.cpp
  LINKS lm_test_support
  NEEDS_WORKER)

lm_register_ctest(
  NAME core-history-invariants
  TARGET history-invariant-tests
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN CORE_HISTORY
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 120
  CTEST_TIMEOUT 150
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_add_test_executable(rendering-invalidation-tests
  SOURCES core/RenderingInvalidationTests.cpp
  LINKS lm_test_support
  NEEDS_WORKER)

lm_register_ctest(
  NAME core-rendering-contract
  TARGET rendering-invalidation-tests
  CASES
    oversizedFrameRejected
    newestProtocolMessageRoundTrips
    messageAfterProtocolRangeIsRejected
    viewportMatrix
    nativeWriterTilesPreserveWorkspaceAlpha
    visibleCacheConverges
    largeViewportAndCancellation
    malformedSingleTile
    stopCancelsFlight
    invalidationPayloads
    regionalCacheEviction
    realInvalidationMatchesFreshPaint
    rapidEditsAndZoomMatchFreshPaint
    sameViewportEditDuringPaint
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN CORE_RENDERING
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 180
  CTEST_TIMEOUT 210
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME core-rendering-fault
  TARGET rendering-invalidation-tests
  CASES
    stalledSendBackpressure
    helperDiesDuringTransfer
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS FAULT
  DOMAIN CORE_RENDERING
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 120
  CTEST_TIMEOUT 150
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_add_test_executable(session-lifecycle-tests
  SOURCES core/SessionLifecycleTests.cpp
  LINKS lm_test_support
  NEEDS_WORKER NEEDS_ORACLES)

lm_register_ctest(
  NAME core-session-lifecycle-contract
  TARGET session-lifecycle-tests
  CASES
    saveCannotOvertakePublishingEdit
    replacingDocumentDuringEditPublicationCannotRedirectInput
    saveCopyReceiptFencesIdentityAndReentrantTargets
    documentStatusStateIsBoundedAndDocumentLocal
    documentPropertiesRequestIsContextBoundAndSingleFlight
    liveWordCountSchemaAndSessionRejectStaleUpdates
    kitCountIncludesResolvedAnnotations
    wordCountRequestIsReadOnlyContextBoundAndSingleFlight
    personalProfileAfterConfigRelocation
    nativeReadOnlyFileIsVisible
    reloadRawDispatchRejected
    repeatRawDispatchRejected
    pasteUnformattedWorkflow
    saveAsFormatRoundTrip
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN DOCUMENT_LIFECYCLE
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 210
  CTEST_TIMEOUT 240
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME core-session-lifecycle-fault
  TARGET session-lifecycle-tests
  CASES
    wordCountMutationReceiptQuarantinesAndLateSuccessIsIgnored
    wordCountHelperExitClearsPendingAndReopenRestoresFeature
    pasteUnformattedCrashRecovery
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS FAULT
  DOMAIN DOCUMENT_LIFECYCLE
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 150
  CTEST_TIMEOUT 180
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")
