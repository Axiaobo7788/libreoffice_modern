find_package(Qt6 REQUIRED COMPONENTS Test DBus)
find_package(Python3 REQUIRED COMPONENTS Interpreter)

# --- Shared test support libraries (strictly generic mechanics) ---
add_library(lm_test_isolation STATIC GuiTestIsolation.cpp)
target_include_directories(lm_test_isolation PUBLIC "${PROJECT_SOURCE_DIR}")
target_link_libraries(lm_test_isolation PUBLIC Qt6::Core Qt6::DBus)

add_library(lm_test_support STATIC
  support/FixturePaths.cpp
  support/WorkerSessionHarness.cpp
  support/FaultInjection.cpp)
target_include_directories(lm_test_support PUBLIC "${PROJECT_SOURCE_DIR}")
target_link_libraries(lm_test_support PUBLIC lm_backend Qt6::Test)
target_compile_definitions(lm_test_support PRIVATE
  LOK_USE_UNSTABLE_API
  LM_TEST_SCRIPTS="${PROJECT_SOURCE_DIR}/tests"
  LM_PYTHON_EXECUTABLE="${Python3_EXECUTABLE}")
target_compile_options(lm_test_support PRIVATE -Wall -Wextra -Wpedantic)

add_library(lm_test_qml_support STATIC
  support/ClassicUiHarness.cpp)
target_include_directories(lm_test_qml_support PUBLIC "${PROJECT_SOURCE_DIR}")
target_link_libraries(lm_test_qml_support PUBLIC lm_test_support Qt6::QuickControls2)
target_compile_definitions(lm_test_qml_support PRIVATE
  LM_QML_DIR="${PROJECT_SOURCE_DIR}/qml")
target_compile_options(lm_test_qml_support PRIVATE -Wall -Wextra -Wpedantic)

# --- Generated source-commit provenance unit for Design Lab captures ---
set(LM_DESIGN_SOURCE_CPP "${CMAKE_BINARY_DIR}/DesignLabSource.cpp")
add_custom_target(design-lab-source
  COMMAND ${CMAKE_COMMAND}
    "-DLM_PROJECT_ROOT=${PROJECT_SOURCE_DIR}"
    "-DLM_SOURCE_OUTPUT=${LM_DESIGN_SOURCE_CPP}"
    -P "${PROJECT_SOURCE_DIR}/scripts/ui/write-design-lab-source.cmake"
  BYPRODUCTS "${LM_DESIGN_SOURCE_CPP}"
  VERBATIM)

# --- Private GUI/session launcher & fixture configuration ---
set(LM_TEST_ROOT "${PROJECT_SOURCE_DIR}/.local/ctest")
file(MAKE_DIRECTORY "${LM_TEST_ROOT}")
set(LM_CONTROLLED_DOCUMENT "${LM_TEST_ROOT}/fixtures/多页 validation.odt")

option(LM_ENABLE_HUMAN_AUTHORIZED_GUI_TESTS
  "Permit Human-authorized GUI test launchers on an active desktop (requires LM_GUI_TEST_HUMAN_AUTHORIZED=1 plus LM_GUI_TEST_HUMAN_AUTH_SCOPE=private-gui-autonomy or single-run)"
  OFF)
set(LM_ISOLATED_GUI_LAUNCHER_BASE ${Python3_EXECUTABLE}
  "${PROJECT_SOURCE_DIR}/scripts/test/run-isolated-gui-tests.py"
  --owned-base "${PROJECT_SOURCE_DIR}/.local/isolated-gui")
if(LM_ENABLE_HUMAN_AUTHORIZED_GUI_TESTS)
  list(APPEND LM_ISOLATED_GUI_LAUNCHER_BASE
    --human-authorized-active-host)
endif()
set(LM_OFFSCREEN_LAUNCHER ${LM_ISOLATED_GUI_LAUNCHER_BASE} --offscreen)
set(LM_GUI_ONLY_LAUNCHER ${LM_ISOLATED_GUI_LAUNCHER_BASE} --gui-only)
set(LM_FCITX_LAUNCHER ${LM_ISOLATED_GUI_LAUNCHER_BASE} --with-fcitx)

set(LM_TEST_DICTIONARY_EXTENSION "" CACHE FILEPATH
  "Pinned LibreOffice English dictionary OXT for the native spelling gate")

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/LmTestHelpers.cmake")

# --- Test executables ---
lm_add_test_executable(validation-tests
  SOURCES ValidationTests.cpp
  LINKS lm_test_isolation Qt6::DBus
  NEEDS_WORKER NEEDS_QML NEEDS_TRANSLATIONS NEEDS_ORACLES)

find_package(Fcitx5Qt6DBusAddons QUIET)
if(TARGET Fcitx5Qt6::DBusAddons)
  target_link_libraries(validation-tests PRIVATE Fcitx5Qt6::DBusAddons)
  target_compile_definitions(validation-tests PRIVATE LM_HAS_FCITX_CANDIDATES)
endif()
find_package(Qt6GuiPrivate QUIET)
if(TARGET Qt6::GuiPrivate)
  target_link_libraries(validation-tests PRIVATE Qt6::GuiPrivate)
  target_compile_definitions(validation-tests PRIVATE LM_HAS_QPA_TESTS)
endif()

lm_add_test_executable(gui-isolation-tests
  SOURCES GuiTestIsolationTests.cpp
  LINKS lm_test_isolation Qt6::DBus
  NO_BACKEND)

lm_add_test_executable(foundation-tests
  SOURCES FoundationTests.cpp
  NEEDS_WORKER NEEDS_ORACLES)

lm_add_test_executable(image-tests
  SOURCES ImageTests.cpp
  NEEDS_WORKER NEEDS_ORACLES)

lm_add_test_executable(table-tests
  SOURCES TableTests.cpp
  NEEDS_WORKER NEEDS_ORACLES)

lm_add_test_executable(render-hardening-tests
  SOURCES RenderHardeningTests.cpp
  NEEDS_WORKER)

lm_add_test_executable(logic-hardening-tests
  SOURCES LogicHardeningTests.cpp
  NEEDS_WORKER NEEDS_ORACLES)

lm_add_test_executable(formatting-tests
  SOURCES FormattingTests.cpp
  NEEDS_WORKER NEEDS_ORACLES)

lm_add_test_executable(spelling-tests
  SOURCES SpellingTests.cpp
  NEEDS_WORKER NEEDS_ORACLES)

lm_add_test_executable(input-tests
  SOURCES InputTests.cpp
  NEEDS_WORKER)

lm_add_test_executable(accessibility-tests
  SOURCES AccessibilityTests.cpp
  NEEDS_WORKER)

lm_add_test_executable(recent-documents-tests
  SOURCES RecentDocumentsTests.cpp)

lm_add_test_executable(writer-domain-state-tests
  SOURCES writer/WriterDomainStateTests.cpp)

lm_add_test_executable(writer-link-domain-tests
  SOURCES writer/WriterLinkDomainTests.cpp)

lm_add_test_executable(design-lab-tests
  SOURCES DesignLabTests.cpp
  NEEDS_WORKER NEEDS_QML NEEDS_TRANSLATIONS NEEDS_ORACLES NEEDS_SOURCE_COMMIT)

lm_add_test_executable(design-safety-tests
  SOURCES DesignSafetyTests.cpp
  NEEDS_WORKER NEEDS_QML NEEDS_TRANSLATIONS NEEDS_ORACLES)

lm_add_test_executable(table-toolbar-tests
  SOURCES TableToolbarTests.cpp
  NEEDS_WORKER NEEDS_QML NEEDS_TRANSLATIONS NEEDS_ORACLES)

# --- Pure / governance / static safety CTests ---
lm_register_ctest(
  NAME validation-fixtures
  PYTHON_SCRIPT scripts/generate-fixtures.py
  ARGS "${LM_TEST_ROOT}/fixtures"
  MODE PURE
  EVIDENCE_CLASS UNIT
  DOMAIN BUILD_GOVERNANCE
  SCHEDULING CAN_PARALLEL
  FIXTURES_SETUP documents)

lm_register_ctest(
  NAME test-inventory-equivalence
  PYTHON_SCRIPT scripts/test/verify-test-inventory.py
  ARGS --strict-normal-fault
  MODE PURE
  EVIDENCE_CLASS UNIT
  DOMAIN BUILD_GOVERNANCE
  SCHEDULING CAN_PARALLEL
  CTEST_TIMEOUT 30)

lm_register_ctest(
  NAME ui-evidence-publisher
  PYTHON_SCRIPT scripts/ui/test-evidence-publisher.py
  MODE PURE
  EVIDENCE_CLASS UNIT
  DOMAIN BUILD_GOVERNANCE
  SCHEDULING CAN_PARALLEL)

lm_register_ctest(
  NAME source-privacy
  PYTHON_SCRIPT scripts/agent/check-source-privacy.py
  MODE PURE
  EVIDENCE_CLASS UNIT
  DOMAIN BUILD_GOVERNANCE
  SCHEDULING CAN_PARALLEL)

lm_register_ctest(
  NAME runtime-manifest-safety
  PYTHON_SCRIPT scripts/runtime/test-runtime-tool.py
  MODE PURE
  EVIDENCE_CLASS UNIT
  DOMAIN CORE_ARCHITECTURE
  SCHEDULING CAN_PARALLEL)

lm_register_ctest(
  NAME gui-isolation-safety
  TARGET gui-isolation-tests
  MODE PURE
  EVIDENCE_CLASS UNIT
  DOMAIN ISOLATION_SAFETY
  SCHEDULING CAN_PARALLEL
  CTEST_TIMEOUT 20
  EXTRA_LABELS ime-safety offscreen-private)

lm_register_ctest(
  NAME gui-isolation-launcher-safety
  PYTHON_SCRIPT scripts/test/test-isolated-gui-launcher.py
  MODE PURE
  EVIDENCE_CLASS UNIT
  DOMAIN ISOLATION_SAFETY
  SCHEDULING CAN_PARALLEL
  CTEST_TIMEOUT 20
  EXTRA_LABELS ime-safety offscreen-private)

lm_register_ctest(
  NAME offscreen-isolation-safety
  PYTHON_SCRIPT scripts/test/check-private-offscreen-environment.py
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN ISOLATION_SAFETY
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 15
  CTEST_TIMEOUT 30
  EXTRA_LABELS ime-safety)

lm_register_ctest(
  NAME recent-documents
  TARGET recent-documents-tests
  MODE PURE
  EVIDENCE_CLASS UNIT
  DOMAIN DOCUMENT_LIFECYCLE
  SCHEDULING CAN_PARALLEL
  CTEST_TIMEOUT 30
  EXTRA_LABELS offscreen-private)

lm_register_ctest(
  NAME writer-domain-state
  TARGET writer-domain-state-tests
  MODE PURE
  EVIDENCE_CLASS UNIT
  DOMAIN WRITER_DOMAIN_STATE
  SCHEDULING CAN_PARALLEL
  CTEST_TIMEOUT 30
  EXTRA_LABELS offscreen-private)

lm_register_ctest(
  NAME writer-link-domain
  TARGET writer-link-domain-tests
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS UNIT
  DOMAIN WRITER_LINKS
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 20
  CTEST_TIMEOUT 30)

# --- Classic UI & Design Lab CTests (immutable suite-owned evidence) ---
# The exact 2026-11-17 suite completed 205 results before the former 720s
# launcher watchdog while it was still advancing through later registered
# functions. Product request deadlines stay intact; this watchdog covers only
# the aggregate process and retains bounded scheduling headroom.
lm_register_ctest(
  NAME design-lab
  TARGET design-lab-tests
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS UI
  DOMAIN CLASSIC_CHROME
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 1200
  CTEST_TIMEOUT 1230
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME design-lab-fullscreen
  TARGET design-lab-tests
  CASES classicFullScreenShellWorkflow
  MODE GUI_PRIVATE
  EVIDENCE_CLASS UI
  DOMAIN CLASSIC_CHROME
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 45
  CTEST_TIMEOUT 75
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME design-safety
  TARGET design-safety-tests
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS UI
  DOMAIN DOCUMENT_LIFECYCLE
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 90
  CTEST_TIMEOUT 120
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME table-toolbar-ui
  TARGET table-toolbar-tests
  CASES
    classicTableToolbarLayoutIconsAndLabels
    classicTableToolbarCellVerticalAlignmentWorkflow
    classicTableToolbarCaptionAndSortWorkflow
    classicTableToolbarOverflowAndEpochFence
    classicTableDistributeRowsWorkflow
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS UI
  DOMAIN WRITER_TABLE
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 240
  CTEST_TIMEOUT 270
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME table-toolbar-gui-only
  TARGET table-toolbar-tests
  CASES
    classicTableToolbarPrivateWaylandWorkflow
    classicTableDistributeRowsPrivateWaylandWorkflow
  MODE GUI_PRIVATE
  EVIDENCE_CLASS UI
  DOMAIN WRITER_TABLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 180
  CTEST_TIMEOUT 210
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

# --- Proofreading / Spelling CTests ---
lm_register_ctest(
  NAME spelling-safety
  TARGET spelling-tests
  CASES spellingSafety dictionaryUnavailableIsFailClosed
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN WRITER_PROOFREADING
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 60
  CTEST_TIMEOUT 90
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

if(LM_TEST_DICTIONARY_EXTENSION)
  if(NOT EXISTS "${LM_TEST_DICTIONARY_EXTENSION}")
    message(FATAL_ERROR "LM_TEST_DICTIONARY_EXTENSION does not exist")
  endif()
  set_property(TEST design-lab APPEND PROPERTY ENVIRONMENT
    "LM_TEST_DICTIONARY_EXTENSION=${LM_TEST_DICTIONARY_EXTENSION}"
    "LM_LO_DICTIONARY_EXTENSION=${LM_TEST_DICTIONARY_EXTENSION}")
  lm_register_ctest(
    NAME spelling-native
    TARGET spelling-tests
    CASES spellOnlineWorkflow spellingDialogWorkflow thesaurusWorkflow
    MODE WORKER_PRIVATE
    EVIDENCE_CLASS ENGINE
    DOMAIN WRITER_PROOFREADING
    SCHEDULING CAN_PARALLEL
    LAUNCHER_TIMEOUT 230
    CTEST_TIMEOUT 260
    FIXTURES_REQUIRED documents
    EXTRA_ENV
      "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}"
      "LM_TEST_DICTIONARY_EXTENSION=${LM_TEST_DICTIONARY_EXTENSION}")
  lm_register_ctest(
    NAME spelling-ui-native
    TARGET design-lab-tests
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

# --- Offscreen worker / hardening / input CTests ---
lm_register_ctest(
  NAME render-hardening
  TARGET render-hardening-tests
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS FAULT
  DOMAIN CORE_RENDERING
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 150
  CTEST_TIMEOUT 180
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

# The exact-source suite completed 75/75 cases in 201.747s. This aggregate
# watchdog retains scheduling headroom without changing request-level timeouts.
lm_register_ctest(
  NAME logic-hardening
  TARGET logic-hardening-tests
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS FAULT
  DOMAIN CORE_ARCHITECTURE
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 270
  CTEST_TIMEOUT 300
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

# Full native formatting workflows include persisted formatting, navigation,
# revision decisions and separate crash-recovery lifecycles. The 152-case suite
# reached the former 1200s watchdog after 113 passing cases while still making
# progress, then passed standalone in 1696.435s. Individual request deadlines
# remain unchanged; 2400s covers only the registered aggregate process and
# retains scheduling headroom when the strong gate runs other private suites.
lm_register_ctest(
  NAME writer-formatting
  TARGET formatting-tests
  MODE WORKER_PRIVATE
  EVIDENCE_CLASS ENGINE
  DOMAIN WRITER_FORMATTING
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 2370
  CTEST_TIMEOUT 2400
  QTEST_LOG formatting.txt
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME foundation-input
  TARGET input-tests
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS CONTRACT
  DOMAIN INPUT_IME
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 90
  CTEST_TIMEOUT 120
  QTEST_LOG input.txt
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}"
  EXTRA_LABELS ime-synthetic)

# --- Private Wayland / Native IME CTests ---
# Ordinary Wayland GUI suites own a private desktop but do not start Fcitx.
# Only the explicit native suite below may use the Fcitx launcher mode.
lm_register_ctest(
  NAME architecture-runtime
  TARGET validation-tests
  MODE GUI_PRIVATE
  EVIDENCE_CLASS CONFORMANCE
  DOMAIN CORE_ARCHITECTURE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 240
  CTEST_TIMEOUT 270
  QTEST_LOG results.txt
  FIXTURES_REQUIRED documents
  EXTRA_ENV
    "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}"
    "LM_NATIVE_FCITX_CASE=0")

lm_register_ctest(
  NAME architecture-native-fcitx-isolated
  TARGET validation-tests
  CASES fcitxPlatformIme
  MODE NATIVE_IME_PRIVATE
  EVIDENCE_CLASS CONFORMANCE
  DOMAIN INPUT_IME
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 180
  CTEST_TIMEOUT 210
  REQUIRE_FCITX_METRICS
  QTEST_LOG fcitx-native-isolated.txt
  FIXTURES_REQUIRED documents
  EXTRA_ENV
    "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}"
    "LM_NATIVE_FCITX_CASE=1")

# The exact-source suite completed in 309.504s after its accumulated real
# export, crash and intentional stalled-helper workflows. Keep every product
# deadline intact and give only the aggregate process measured scheduling
# headroom inside the isolated launcher and CTest.
lm_register_ctest(
  NAME foundation-safety
  TARGET foundation-tests
  MODE GUI_PRIVATE
  EVIDENCE_CLASS FAULT
  DOMAIN DOCUMENT_LIFECYCLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 420
  CTEST_TIMEOUT 450
  QTEST_LOG foundation.txt
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

# The 30-case suite (with Selected-Image Arrange and Align Objects) completed
# in 185.087s after exceeding the former 180s aggregate launcher watchdog.
# Request-level deadlines remain unchanged; this budget covers the complete
# isolated process and cleanup only.
lm_register_ctest(
  NAME image-wrap
  TARGET image-tests
  MODE GUI_PRIVATE
  EVIDENCE_CLASS ENGINE
  DOMAIN WRITER_IMAGES
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 270
  CTEST_TIMEOUT 300
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME foundation-accessibility
  TARGET accessibility-tests
  MODE GUI_PRIVATE
  EVIDENCE_CLASS ENGINE
  DOMAIN ACCESSIBILITY
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 120
  CTEST_TIMEOUT 150
  QTEST_LOG accessibility.txt
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

# --- Table CTest shards (preserving pre-split watchdogs & conservative GUI_PRIVATE lane) ---
lm_register_ctest(
  NAME table-structure
  TARGET table-tests
  CASES tableStructureWorkflow
  MODE GUI_PRIVATE
  EVIDENCE_CLASS ENGINE
  DOMAIN WRITER_TABLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 120
  CTEST_TIMEOUT 150
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME table-delete
  TARGET table-tests
  CASES tableDeleteWorkflow
  MODE GUI_PRIVATE
  EVIDENCE_CLASS ENGINE
  DOMAIN WRITER_TABLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 120
  CTEST_TIMEOUT 150
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

# The 2-workflow suite performs 16 cold helper/LOK boots plus 16s of
# intentional SIGSTOP/wait coverage and measured 119.547s-123.480s against
# the former 120s aggregate watchdog (runs 20261201-213827, 214650, 221223).
# Request-level deadlines remain unchanged; this budget covers only the
# complete isolated process and cleanup.
lm_register_ctest(
  NAME table-select
  TARGET table-tests
  CASES selectTableWorkflow selectCellRowColumnWorkflow
  MODE GUI_PRIVATE
  EVIDENCE_CLASS ENGINE
  DOMAIN WRITER_TABLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 180
  CTEST_TIMEOUT 210
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME table-split
  TARGET table-tests
  CASES splitTableCellWorkflow
  MODE GUI_PRIVATE
  EVIDENCE_CLASS ENGINE
  DOMAIN WRITER_TABLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 120
  CTEST_TIMEOUT 150
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME table-split-table
  TARGET table-tests
  CASES splitTableWorkflow
  MODE GUI_PRIVATE
  EVIDENCE_CLASS ENGINE
  DOMAIN WRITER_TABLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 240
  CTEST_TIMEOUT 270
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME table-borders
  TARGET table-tests
  CASES tableBorderArguments tableBorderWorkflow
  MODE GUI_PRIVATE
  EVIDENCE_CLASS ENGINE
  DOMAIN WRITER_TABLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 180
  CTEST_TIMEOUT 210
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME table-cell-background
  TARGET table-tests
  CASES tableCellBackgroundArguments tableCellBackgroundWorkflow
  MODE GUI_PRIVATE
  EVIDENCE_CLASS ENGINE
  DOMAIN WRITER_TABLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 180
  CTEST_TIMEOUT 210
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME table-cell-vertical-alignment
  TARGET table-tests
  CASES tableCellVerticalAlignmentContract tableCellVerticalAlignmentWorkflow
  MODE GUI_PRIVATE
  EVIDENCE_CLASS ENGINE
  DOMAIN WRITER_TABLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 180
  CTEST_TIMEOUT 210
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME table-distribute-rows
  TARGET table-tests
  CASES tableDistributeRowsContract tableDistributeRowsWorkflow
  MODE GUI_PRIVATE
  EVIDENCE_CLASS ENGINE
  DOMAIN WRITER_TABLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 240
  CTEST_TIMEOUT 270
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME table-layout
  TARGET table-tests
  CASES tableLayoutWorkflow
  MODE GUI_PRIVATE
  EVIDENCE_CLASS ENGINE
  DOMAIN WRITER_TABLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 180
  CTEST_TIMEOUT 210
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME table-convert
  TARGET table-tests
  CASES tableToTextWorkflow
  MODE GUI_PRIVATE
  EVIDENCE_CLASS ENGINE
  DOMAIN WRITER_TABLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 180
  CTEST_TIMEOUT 210
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME table-text-to-table-preflight
  TARGET table-tests
  CASES textToTableContractPreflight
  MODE GUI_PRIVATE
  EVIDENCE_CLASS ENGINE
  DOMAIN WRITER_TABLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 180
  CTEST_TIMEOUT 210
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

lm_register_ctest(
  NAME table-text-to-table
  TARGET table-tests
  CASES textToTableWorkflow
  MODE GUI_PRIVATE
  EVIDENCE_CLASS ENGINE
  DOMAIN WRITER_TABLE
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 300
  CTEST_TIMEOUT 330
  FIXTURES_REQUIRED documents
  EXTRA_ENV "LM_TEST_DOCUMENT=${LM_CONTROLLED_DOCUMENT}")

# --- Compiled application smoke CTests ---
lm_register_ctest(
  NAME compiled-app-smoke
  TARGET libreoffice-modern
  ARGS
    --allow-system-runtime
    --smoke-output "${LM_TEST_ROOT}/compiled-app.png"
    "${LM_CONTROLLED_DOCUMENT}"
  MODE GUI_PRIVATE
  EVIDENCE_CLASS CONFORMANCE
  DOMAIN CLASSIC_CHROME
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 40
  CTEST_TIMEOUT 70
  NO_QTEST_LOG
  FIXTURES_REQUIRED documents)

lm_register_ctest(
  NAME compiled-default-writer-smoke
  TARGET libreoffice-modern
  ARGS
    --allow-system-runtime
    --smoke-output "${LM_TEST_ROOT}/compiled-default-writer.png"
  MODE GUI_PRIVATE
  EVIDENCE_CLASS CONFORMANCE
  DOMAIN CLASSIC_CHROME
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 40
  CTEST_TIMEOUT 70
  NO_QTEST_LOG
  FIXTURES_REQUIRED documents)

lm_register_ctest(
  NAME compiled-design-lab-smoke
  TARGET libreoffice-modern
  ARGS
    --design-lab
    --smoke-output "${LM_TEST_ROOT}/compiled-design-lab.png"
  MODE OFFSCREEN_PRIVATE
  EVIDENCE_CLASS CONFORMANCE
  DOMAIN CLASSIC_CHROME
  SCHEDULING CAN_PARALLEL
  LAUNCHER_TIMEOUT 25
  CTEST_TIMEOUT 40
  NO_QTEST_LOG)
