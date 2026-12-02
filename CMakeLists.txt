cmake_minimum_required(VERSION 3.24)
project(LibreOfficeModern VERSION 0.1 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Qt6 6.10 REQUIRED COMPONENTS Core Gui Quick QuickControls2 Network LinguistTools)
find_package(LibArchive REQUIRED)
# Unstable Kit struct offsets must match the validated runtime. The host's
# 26.8 headers place a timezone function at 25.8's accessibility slot.
set(LOK_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/engine/lok25")
qt_standard_project_setup(REQUIRES 6.10)
add_library(lm_backend STATIC
 engine/LibreOfficeEngine.cpp engine/EngineProtocol.cpp engine/RuntimeConfig.cpp engine/RuntimeManifest.cpp engine/BookmarkActions.cpp engine/SectionActions.cpp engine/ImageActions.h engine/writer/images/ImageAlignState.cpp engine/writer/images/ImageArrangeState.cpp engine/writer/bookmarks/BookmarkWorkerState.cpp engine/writer/sections/SectionWorkerState.cpp engine/writer/formatting/CharacterFormatState.cpp engine/writer/formatting/PageColumnsState.cpp engine/writer/formatting/TableLayoutState.cpp engine/writer/formatting/TableLayoutTransaction.cpp engine/writer/formatting/TableSplitWorkerState.cpp engine/writer/formatting/TableDistributeRowsWorkerState.cpp engine/writer/formatting/ListStructureWorkerState.cpp engine/writer/formatting/ParagraphIndentState.cpp engine/writer/history/UndoRedoHistory.cpp engine/writer/indexes/IndexEntryWorkerState.cpp engine/writer/links/HyperlinkWorkerState.cpp engine/writer/references/ReferenceWorkerState.cpp engine/writer/spelling/DictionaryProfileProvisioner.cpp engine/writer/proofreading/SpellingWorkerState.cpp engine/writer/proofreading/ThesaurusWorkerState.cpp engine/writer/statistics/WordCountState.cpp engine/writer/view/ViewLayoutState.cpp engine/writer/view/SelectionModeState.cpp engine/writer/view/OnlineAutoFormatState.cpp engine/HyperlinkActions.cpp engine/ReferenceActions.cpp engine/CommentActions.cpp engine/CommentCatalogue.cpp engine/RedlineActions.cpp engine/RedlineCatalogue.cpp engine/writer/review/RedlineDecisionWorkerState.cpp
 document/DocumentSession.cpp document/writer/bookmarks/BookmarkSessionState.cpp document/writer/sections/SectionSessionState.cpp document/writer/formatting/CharacterFormatSessionState.cpp document/writer/formatting/PageColumnsSessionState.cpp document/writer/formatting/ParagraphIndentSessionState.cpp document/writer/formatting/TableSplitSessionState.cpp document/writer/formatting/TableDistributeRowsSessionState.cpp document/writer/formatting/ListStructureSessionState.cpp document/writer/images/ImageAlignSessionState.cpp document/writer/images/ImageArrangeSessionState.cpp document/writer/indexes/IndexEntrySessionState.cpp document/writer/links/HyperlinkSessionState.cpp document/writer/references/ReferenceSessionState.cpp document/writer/proofreading/SpellingSessionState.cpp document/writer/proofreading/ThesaurusSessionState.cpp document/writer/view/ViewLayoutSessionState.cpp document/writer/view/SelectionModeSessionState.cpp document/writer/view/OnlineAutoFormatSessionState.cpp document/writer/review/RedlineDecisionSessionState.cpp document/ModernDocumentView.cpp
 document/writer/ruler/HorizontalRulerState.cpp
 document/DocumentInputAdapter.cpp document/DocumentAccessible.cpp
 commands/CommandRegistry.cpp commands/CommandSearchModel.cpp models/StressModels.cpp
 models/RecentDocuments.cpp
 ui/UiLanguageController.cpp)
target_include_directories(lm_backend PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${LOK_INCLUDE_DIR})
target_compile_definitions(lm_backend PRIVATE LOK_USE_UNSTABLE_API)
target_link_libraries(lm_backend PUBLIC Qt6::Quick PRIVATE Qt6::Network)
target_compile_options(lm_backend PRIVATE -Wall -Wextra -Wpedantic)
qt_add_executable(libreoffice-modern main.cpp)
target_link_libraries(libreoffice-modern PRIVATE lm_backend Qt6::QuickControls2)
target_compile_definitions(libreoffice-modern PRIVATE
  LM_APPLICATION_VERSION="${PROJECT_VERSION}")
file(GLOB LM_QML CONFIGURE_DEPENDS RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} qml/*.qml qml/*.js qml/components/*.qml)
foreach(qml IN LISTS LM_QML)
 string(REPLACE "qml/" "" name ${qml})
 set_source_files_properties(${qml} PROPERTIES QT_RESOURCE_ALIAS ${name})
endforeach()
set_source_files_properties(qml/components/LmTheme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
qt_add_qml_module(libreoffice-modern URI LibreOfficeModern VERSION 1.0 QML_FILES ${LM_QML})
file(GLOB LM_CLASSIC_ICONS CONFIGURE_DEPENDS
 qml/assets/classic/colibre/light/*.svg qml/assets/classic/colibre/dark/*.svg
 qml/assets/classic/colibre/light/*.png qml/assets/classic/colibre/dark/*.png)
qt_add_resources(libreoffice-modern classic_icons PREFIX "/qt/qml/LibreOfficeModern" BASE qml FILES ${LM_CLASSIC_ICONS})
include(CTest)
if(BUILD_TESTING)
 find_package(Qt6 REQUIRED COMPONENTS Test DBus)
 find_package(Python3 REQUIRED COMPONENTS Interpreter)
 qt_add_executable(validation-tests tests/ValidationTests.cpp tests/GuiTestIsolation.cpp)
 qt_add_executable(gui-isolation-tests tests/GuiTestIsolationTests.cpp tests/GuiTestIsolation.cpp)
 target_link_libraries(gui-isolation-tests PRIVATE Qt6::Test Qt6::DBus)
 qt_add_executable(foundation-tests tests/FoundationTests.cpp)
 target_link_libraries(foundation-tests PRIVATE lm_backend Qt6::Test)
 target_compile_definitions(foundation-tests PRIVATE LM_TEST_SCRIPTS="${CMAKE_CURRENT_SOURCE_DIR}/tests" LM_PYTHON_EXECUTABLE="${Python3_EXECUTABLE}")
 qt_add_executable(image-tests tests/ImageTests.cpp)
 target_link_libraries(image-tests PRIVATE lm_backend Qt6::Test)
 target_compile_definitions(image-tests PRIVATE LM_TEST_SCRIPTS="${CMAKE_CURRENT_SOURCE_DIR}/tests" LM_PYTHON_EXECUTABLE="${Python3_EXECUTABLE}")
 add_dependencies(image-tests lm-lok-worker)
 qt_add_executable(table-tests tests/TableTests.cpp)
 target_link_libraries(table-tests PRIVATE lm_backend Qt6::Test)
 target_compile_definitions(table-tests PRIVATE LM_TEST_SCRIPTS="${CMAKE_CURRENT_SOURCE_DIR}/tests" LM_PYTHON_EXECUTABLE="${Python3_EXECUTABLE}")
 add_dependencies(table-tests lm-lok-worker)
 qt_add_executable(render-hardening-tests tests/RenderHardeningTests.cpp)
 target_link_libraries(render-hardening-tests PRIVATE lm_backend Qt6::Test)
 add_dependencies(render-hardening-tests lm-lok-worker)
 qt_add_executable(logic-hardening-tests tests/LogicHardeningTests.cpp)
 target_link_libraries(logic-hardening-tests PRIVATE lm_backend Qt6::Test)
 target_compile_definitions(logic-hardening-tests PRIVATE LM_TEST_SCRIPTS="${CMAKE_CURRENT_SOURCE_DIR}/tests" LM_PYTHON_EXECUTABLE="${Python3_EXECUTABLE}")
 add_dependencies(logic-hardening-tests lm-lok-worker)
 qt_add_executable(formatting-tests tests/FormattingTests.cpp)
 target_link_libraries(formatting-tests PRIVATE lm_backend Qt6::Test)
 target_compile_definitions(formatting-tests PRIVATE LM_TEST_SCRIPTS="${CMAKE_CURRENT_SOURCE_DIR}/tests" LM_PYTHON_EXECUTABLE="${Python3_EXECUTABLE}")
 add_dependencies(formatting-tests lm-lok-worker)
 qt_add_executable(spelling-tests tests/SpellingTests.cpp)
 target_link_libraries(spelling-tests PRIVATE lm_backend Qt6::Test)
 target_compile_definitions(spelling-tests PRIVATE
   LM_TEST_SCRIPTS="${CMAKE_CURRENT_SOURCE_DIR}/tests"
   LM_PYTHON_EXECUTABLE="${Python3_EXECUTABLE}")
 add_dependencies(spelling-tests lm-lok-worker)
 qt_add_executable(input-tests tests/InputTests.cpp)
 target_link_libraries(input-tests PRIVATE lm_backend Qt6::Test)
 qt_add_executable(accessibility-tests tests/AccessibilityTests.cpp)
 target_link_libraries(accessibility-tests PRIVATE lm_backend Qt6::Test)
 qt_add_executable(recent-documents-tests tests/RecentDocumentsTests.cpp)
 target_link_libraries(recent-documents-tests PRIVATE lm_backend Qt6::Test)
 qt_add_executable(writer-domain-state-tests tests/writer/WriterDomainStateTests.cpp)
 target_link_libraries(writer-domain-state-tests PRIVATE lm_backend Qt6::Test)
 qt_add_executable(writer-link-domain-tests tests/writer/WriterLinkDomainTests.cpp)
 target_link_libraries(writer-link-domain-tests PRIVATE lm_backend Qt6::Test)
 set(LM_DESIGN_SOURCE_CPP "${CMAKE_CURRENT_BINARY_DIR}/DesignLabSource.cpp")
 add_custom_target(design-lab-source
   COMMAND ${CMAKE_COMMAND}
     "-DLM_PROJECT_ROOT=${CMAKE_CURRENT_SOURCE_DIR}"
     "-DLM_SOURCE_OUTPUT=${LM_DESIGN_SOURCE_CPP}"
     -P "${CMAKE_CURRENT_SOURCE_DIR}/scripts/ui/write-design-lab-source.cmake"
   BYPRODUCTS "${LM_DESIGN_SOURCE_CPP}"
   VERBATIM)
 qt_add_executable(design-lab-tests tests/DesignLabTests.cpp "${LM_DESIGN_SOURCE_CPP}")
 add_dependencies(design-lab-tests design-lab-source)
 target_link_libraries(design-lab-tests PRIVATE lm_backend Qt6::Test Qt6::QuickControls2)
 target_compile_definitions(design-lab-tests PRIVATE LM_TEST_SCRIPTS="${CMAKE_CURRENT_SOURCE_DIR}/tests" LM_PYTHON_EXECUTABLE="${Python3_EXECUTABLE}" LM_QML_DIR="${CMAKE_CURRENT_SOURCE_DIR}/qml")
 qt_add_executable(design-safety-tests tests/DesignSafetyTests.cpp)
 target_link_libraries(design-safety-tests PRIVATE lm_backend Qt6::Test Qt6::QuickControls2)
 target_compile_definitions(design-safety-tests PRIVATE
   LM_QML_DIR="${CMAKE_CURRENT_SOURCE_DIR}/qml"
   LM_TEST_SCRIPTS="${CMAKE_CURRENT_SOURCE_DIR}/tests"
   LM_PYTHON_EXECUTABLE="${Python3_EXECUTABLE}")
 qt_add_executable(table-toolbar-tests tests/TableToolbarTests.cpp)
 target_link_libraries(table-toolbar-tests PRIVATE lm_backend Qt6::Test Qt6::QuickControls2)
 target_compile_definitions(table-toolbar-tests PRIVATE
   LM_QML_DIR="${CMAKE_CURRENT_SOURCE_DIR}/qml"
   LM_TEST_SCRIPTS="${CMAKE_CURRENT_SOURCE_DIR}/tests"
   LM_PYTHON_EXECUTABLE="${Python3_EXECUTABLE}")
 set(LM_TEST_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.local/ctest")
 option(LM_ENABLE_HUMAN_AUTHORIZED_GUI_TESTS
   "Permit Human-authorized GUI test launchers on an active desktop (requires LM_GUI_TEST_HUMAN_AUTHORIZED=1 plus LM_GUI_TEST_HUMAN_AUTH_SCOPE=private-gui-autonomy or single-run)"
   OFF)
 set(LM_ISOLATED_GUI_LAUNCHER_BASE ${Python3_EXECUTABLE}
   "${CMAKE_CURRENT_SOURCE_DIR}/scripts/test/run-isolated-gui-tests.py"
   --owned-base "${CMAKE_CURRENT_SOURCE_DIR}/.local/isolated-gui")
 if(LM_ENABLE_HUMAN_AUTHORIZED_GUI_TESTS)
   list(APPEND LM_ISOLATED_GUI_LAUNCHER_BASE
     --human-authorized-active-host)
 endif()
 set(LM_OFFSCREEN_LAUNCHER ${LM_ISOLATED_GUI_LAUNCHER_BASE} --offscreen)
 set(LM_GUI_ONLY_LAUNCHER ${LM_ISOLATED_GUI_LAUNCHER_BASE} --gui-only)
 set(LM_FCITX_LAUNCHER ${LM_ISOLATED_GUI_LAUNCHER_BASE} --with-fcitx)
 add_test(NAME design-lab COMMAND ${LM_OFFSCREEN_LAUNCHER}
   --timeout 1200 -- $<TARGET_FILE:design-lab-tests>
   -o "${CMAKE_CURRENT_SOURCE_DIR}/.local/ctest/design-lab.txt,txt")
# The exact 2026-11-17 suite completed 205 results before the former 720s
# launcher watchdog while it was still advancing through later registered
# functions. Product request deadlines stay intact; this watchdog covers only
# the aggregate process and retains bounded scheduling headroom.
set_tests_properties(design-lab PROPERTIES TIMEOUT 1230 FIXTURES_REQUIRED documents ENVIRONMENT "LM_DESIGN_EVIDENCE=${CMAKE_CURRENT_SOURCE_DIR}/.local/design-lab;LM_TEST_DOCUMENT=${CMAKE_CURRENT_SOURCE_DIR}/.local/ctest/fixtures/多页 validation.odt")
 add_test(NAME design-lab-fullscreen COMMAND ${LM_GUI_ONLY_LAUNCHER}
   --timeout 45 -- $<TARGET_FILE:design-lab-tests>
   classicFullScreenShellWorkflow
   -o "${CMAKE_CURRENT_SOURCE_DIR}/.local/ctest/design-lab-fullscreen.txt,txt")
 set_tests_properties(design-lab-fullscreen PROPERTIES TIMEOUT 75
   FIXTURES_REQUIRED documents
   ENVIRONMENT "LM_DESIGN_EVIDENCE=${CMAKE_CURRENT_SOURCE_DIR}/.local/design-lab-fullscreen;LM_TEST_DOCUMENT=${CMAKE_CURRENT_SOURCE_DIR}/.local/ctest/fixtures/多页 validation.odt")
 target_link_libraries(validation-tests PRIVATE lm_backend Qt6::Test Qt6::QuickControls2 Qt6::DBus)
 target_compile_definitions(validation-tests PRIVATE LM_QML_DIR="${CMAKE_CURRENT_SOURCE_DIR}/qml" LM_TEST_SCRIPTS="${CMAKE_CURRENT_SOURCE_DIR}/tests" LM_PYTHON_EXECUTABLE="${Python3_EXECUTABLE}")
 add_test(NAME validation-fixtures COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/scripts/generate-fixtures.py" "${LM_TEST_ROOT}/fixtures")
 set_tests_properties(validation-fixtures PROPERTIES FIXTURES_SETUP documents)
 add_test(NAME ui-evidence-publisher COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/scripts/ui/test-evidence-publisher.py")
 add_test(NAME source-privacy COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/scripts/agent/check-source-privacy.py")
 add_test(NAME runtime-manifest-safety COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/scripts/runtime/test-runtime-tool.py")
 add_test(NAME spelling-safety COMMAND ${LM_OFFSCREEN_LAUNCHER}
   --timeout 60 -- $<TARGET_FILE:spelling-tests> spellingSafety dictionaryUnavailableIsFailClosed
   -o "${LM_TEST_ROOT}/spelling-safety.txt,txt")
 set_tests_properties(spelling-safety PROPERTIES TIMEOUT 90 FIXTURES_REQUIRED documents
   ENVIRONMENT "LM_TEST_DOCUMENT=${LM_TEST_ROOT}/fixtures/多页 validation.odt"
   LABELS "CAN_PARALLEL;offscreen-private")
 set(LM_TEST_DICTIONARY_EXTENSION "" CACHE FILEPATH
   "Pinned LibreOffice English dictionary OXT for the native spelling gate")
 if(LM_TEST_DICTIONARY_EXTENSION)
   if(NOT EXISTS "${LM_TEST_DICTIONARY_EXTENSION}")
     message(FATAL_ERROR "LM_TEST_DICTIONARY_EXTENSION does not exist")
   endif()
  set_property(TEST design-lab APPEND PROPERTY ENVIRONMENT
    "LM_TEST_DICTIONARY_EXTENSION=${LM_TEST_DICTIONARY_EXTENSION}"
    "LM_LO_DICTIONARY_EXTENSION=${LM_TEST_DICTIONARY_EXTENSION}")
  add_test(NAME spelling-native COMMAND ${LM_OFFSCREEN_LAUNCHER}
    --timeout 230 -- $<TARGET_FILE:spelling-tests> spellOnlineWorkflow
    spellingDialogWorkflow thesaurusWorkflow
     -o "${LM_TEST_ROOT}/spelling-native.txt,txt")
   set_tests_properties(spelling-native PROPERTIES TIMEOUT 260 FIXTURES_REQUIRED documents
     ENVIRONMENT "LM_TEST_DOCUMENT=${LM_TEST_ROOT}/fixtures/多页 validation.odt;LM_TEST_DICTIONARY_EXTENSION=${LM_TEST_DICTIONARY_EXTENSION}")
  add_test(NAME spelling-ui-native COMMAND ${LM_OFFSCREEN_LAUNCHER}
    --timeout 230 -- $<TARGET_FILE:design-lab-tests>
    classicSpellOnlineWorkflow classicSpellingDialogWorkflow
    classicThesaurusWorkflow
     -o "${LM_TEST_ROOT}/spelling-ui-native.txt,txt")
   set_tests_properties(spelling-ui-native PROPERTIES TIMEOUT 260 FIXTURES_REQUIRED documents
     ENVIRONMENT "LM_TEST_DOCUMENT=${LM_TEST_ROOT}/fixtures/多页 validation.odt;LM_TEST_DICTIONARY_EXTENSION=${LM_TEST_DICTIONARY_EXTENSION};LM_LO_DICTIONARY_EXTENSION=${LM_TEST_DICTIONARY_EXTENSION};LM_DESIGN_EVIDENCE=${CMAKE_CURRENT_SOURCE_DIR}/.local/spelling-ui"
     LABELS "offscreen-private")
 endif()
 add_test(NAME gui-isolation-safety COMMAND gui-isolation-tests -o "${LM_TEST_ROOT}/gui-isolation-safety.txt,txt")
 set_tests_properties(gui-isolation-safety PROPERTIES TIMEOUT 20 LABELS "ime-safety;offscreen-private")
 add_test(NAME gui-isolation-launcher-safety COMMAND ${Python3_EXECUTABLE}
   "${CMAKE_CURRENT_SOURCE_DIR}/scripts/test/test-isolated-gui-launcher.py")
 set_tests_properties(gui-isolation-launcher-safety PROPERTIES TIMEOUT 20
   LABELS "ime-safety;offscreen-private")
 add_test(NAME offscreen-isolation-safety COMMAND ${LM_OFFSCREEN_LAUNCHER}
   --timeout 15 -- ${Python3_EXECUTABLE}
   "${CMAKE_CURRENT_SOURCE_DIR}/scripts/test/check-private-offscreen-environment.py")
 set_tests_properties(offscreen-isolation-safety PROPERTIES TIMEOUT 30
   LABELS "ime-safety;offscreen-private")
 # Ordinary Wayland GUI suites own a private desktop but do not start Fcitx.
 # Only the explicit native suite below may use the Fcitx launcher mode.
 add_test(NAME architecture-runtime COMMAND ${LM_GUI_ONLY_LAUNCHER}
   --timeout 240 -- $<TARGET_FILE:validation-tests>
   -o "${LM_TEST_ROOT}/results.txt,txt")
 set_tests_properties(architecture-runtime PROPERTIES TIMEOUT 270 FIXTURES_REQUIRED documents ENVIRONMENT "LM_TEST_DOCUMENT=${LM_TEST_ROOT}/fixtures/多页 validation.odt;LM_NATIVE_FCITX_CASE=0")
 add_test(NAME architecture-native-fcitx-isolated COMMAND ${LM_FCITX_LAUNCHER}
   --timeout 180 --require-fcitx-metrics -- $<TARGET_FILE:validation-tests>
   fcitxPlatformIme -o "${LM_TEST_ROOT}/fcitx-native-isolated.txt,txt")
 set_tests_properties(architecture-native-fcitx-isolated PROPERTIES TIMEOUT 210 FIXTURES_REQUIRED documents ENVIRONMENT "LM_TEST_DOCUMENT=${LM_TEST_ROOT}/fixtures/多页 validation.odt;LM_NATIVE_FCITX_CASE=1")
 add_test(NAME foundation-safety COMMAND ${LM_GUI_ONLY_LAUNCHER}
   --timeout 420 -- $<TARGET_FILE:foundation-tests>
   -o "${LM_TEST_ROOT}/foundation.txt,txt")
 # The exact-source suite completed in 309.504s after its accumulated real
 # export, crash and intentional stalled-helper workflows. Keep every product
 # deadline intact and give only the aggregate process measured scheduling
 # headroom inside the isolated launcher and CTest.
 set_tests_properties(foundation-safety PROPERTIES TIMEOUT 450 FIXTURES_REQUIRED documents ENVIRONMENT "LM_TEST_DOCUMENT=${LM_TEST_ROOT}/fixtures/多页 validation.odt")
 # Keep fault/shutdown deadlines strong; table save/history workflows run in
 # their own suite instead of exhausting the original Foundation watchdog.
 add_test(NAME image-wrap COMMAND ${LM_GUI_ONLY_LAUNCHER}
   --timeout 270 -- $<TARGET_FILE:image-tests> -o "${LM_TEST_ROOT}/image-wrap.txt,txt")
 # The 30-case suite (with Selected-Image Arrange and Align Objects) completed
 # in 185.087s after exceeding the former 180s aggregate launcher watchdog.
 # Request-level deadlines remain unchanged; this budget covers the complete
 # isolated process and cleanup only.
 set_tests_properties(image-wrap PROPERTIES TIMEOUT 300 FIXTURES_REQUIRED documents ENVIRONMENT "LM_TEST_DOCUMENT=${LM_TEST_ROOT}/fixtures/多页 validation.odt")
 add_test(NAME table-structure COMMAND ${LM_GUI_ONLY_LAUNCHER}
   --timeout 120 -- $<TARGET_FILE:table-tests> tableStructureWorkflow -o "${LM_TEST_ROOT}/table-structure.txt,txt")
 set_tests_properties(table-structure PROPERTIES TIMEOUT 150 FIXTURES_REQUIRED documents ENVIRONMENT "LM_TEST_DOCUMENT=${LM_TEST_ROOT}/fixtures/多页 validation.odt")
 add_test(NAME table-delete COMMAND ${LM_GUI_ONLY_LAUNCHER}
   --timeout 120 -- $<TARGET_FILE:table-tests> tableDeleteWorkflow -o "${LM_TEST_ROOT}/table-delete.txt,txt")
 set_tests_properties(table-delete PROPERTIES TIMEOUT 150 FIXTURES_REQUIRED documents ENVIRONMENT "LM_TEST_DOCUMENT=${LM_TEST_ROOT}/fixtures/多页 validation.odt")
 add_test(NAME table-select COMMAND ${LM_GUI_ONLY_LAUNCHER}
   --timeout 180 -- $<TARGET_FILE:table-tests> selectTableWorkflow selectCellRowColumnWorkflow -o "${LM_TEST_ROOT}/table-select.txt,txt")
 # The 2-workflow suite performs 16 cold helper/LOK boots plus 16s of
 # intentional SIGSTOP/wait coverage and measured 119.547s-123.480s against
 # the former 120s aggregate watchdog (runs 20261201-213827, 214650, 221223).
 # Request-level deadlines remain unchanged; this budget covers only the
 # complete isolated process and cleanup.
 set_tests_properties(table-select PROPERTIES TIMEOUT 210 FIXTURES_REQUIRED documents ENVIRONMENT "LM_TEST_DOCUMENT=${LM_TEST_ROOT}/fixtures/多页 validation.odt")
 add_test(NAME table-split COMMAND ${LM_GUI_ONLY_LAUNCHER}
   --timeout 120 -- $<TARGET_FILE:table-tests> splitTableCellWorkflow -o "${LM_TEST_ROOT}/table-split.txt,txt")
 set_tests_properties(table-split PROPERTIES TIMEOUT 150 FIXTURES_REQUIRED documents ENVIRONMENT "LM_TEST_DOCUMENT=${LM_TEST_ROOT}/fixtures/多页 validation.odt")
 add_test(NAME table-split-table COMMAND ${LM_GUI_ONLY_LAUNCHER}
   --timeout 240 -- $<TARGET_FILE:table-tests> splitTableWorkflow -o "${LM_TEST_ROOT}/table-split-table.txt,txt")
 set_tests_properties(table-split-table PROPERTIES TIMEOUT 270 FIXTURES_REQUIRED documents ENVIRONMENT "LM_TEST_DOCUMENT=${LM_TEST_ROOT}/fixtures/多页 validation.odt")
 add_test(NAME table-borders COMMAND ${LM_GUI_ONLY_LAUNCHER}
   --timeout 180 -- $<TARGET_FILE:table-tests> tableBorderArguments tableBorderWorkflow -o "${LM_TEST_ROOT}/table-borders.txt,txt")
 set_tests_properties(table-borders PROPERTIES TIMEOUT 210 FIXTURES_REQUIRED documents ENVIRONMENT "LM_TEST_DOCUMENT=${LM_TEST_ROOT}/fixtures/多页 validation.odt")
 add_test(NAME table-cell-background COMMAND ${LM_GUI_ONLY_LAUNCHER}
   --timeout 180 -- $<TARGET_FILE:table-tests> tableCellBackgroundArguments tableCellBackgroundWorkflow -o "${LM_TEST_ROOT}/table-cell-background.txt,txt")
 set_tests_properties(table-cell-background PROPERTIES TIMEOUT 210 FIXTURES_REQUIRED documents ENVIRONMENT "LM_TEST_DOCUMENT=${LM_TEST_ROOT}/fixtures/多页 validation.odt")
 add_test(NAME table-cell-vertical-alignment COMMAND ${LM_GUI_ONLY_LAUNCHER}
   --timeout 180 -- $<TARGET_FILE:table-tests> tableCellVerticalAlignmentContract tableCellVerticalAlignmentWorkflow -o "${LM_TEST_ROOT}/table-cell-vertical-alignment.txt,txt")
 set_tests_properties(table-cell-vertical-alignment PROPERTIES TIMEOUT 210 FIXTURES_REQUIRED documents ENVIRONMENT "LM_TEST_DOCUMENT=${LM_TEST_ROOT}/fixtures/多页 validation.odt")
 add_test(NAME table-distribute-rows COMMAND ${LM_GUI_ONLY_LAUNCHER}
   --timeout 240 -- $<TARGET_FILE:table-tests> tableDistributeRowsContract tableDistributeRowsWorkflow -o "${LM_TEST_ROOT}/table-distribute-rows.txt,txt")
 set_tests_properties(table-distribute-rows PROPERTIES TIMEOUT 270 FIXTURES_REQUIRED documents ENVIRONMENT "LM_TEST_DOCUMENT=${LM_TEST_ROOT}/fixtures/多页 validation.odt")
 add_test(NAME table-layout COMMAND ${LM_GUI_ONLY_LAUNCHER}
   --timeout 180 -- $<TARGET_FILE:table-tests> tableLayoutWorkflow
   -o "${LM_TEST_ROOT}/table-layout.txt,txt")
 set_tests_properties(table-layout PROPERTIES TIMEOUT 210 FIXTURES_REQUIRED documents ENVIRONMENT "LM_TEST_DOCUMENT=${LM_TEST_ROOT}/fixtures/多页 validation.odt")
 add_test(NAME table-convert COMMAND ${LM_GUI_ONLY_LAUNCHER}
   --timeout 180 -- $<TARGET_FILE:table-tests> tableToTextWorkflow -o "${LM_TEST_ROOT}/table-convert.txt,txt")
 set_tests_properties(table-convert PROPERTIES TIMEOUT 210 FIXTURES_REQUIRED documents ENVIRONMENT "LM_TEST_DOCUMENT=${LM_TEST_ROOT}/fixtures/多页 validation.odt")
 add_test(NAME table-text-to-table-preflight COMMAND ${LM_GUI_ONLY_LAUNCHER}
   --timeout 180 -- $<TARGET_FILE:table-tests> textToTableContractPreflight -o "${LM_TEST_ROOT}/table-text-to-table-preflight.txt,txt")
 set_tests_properties(table-text-to-table-preflight PROPERTIES TIMEOUT 210 FIXTURES_REQUIRED documents ENVIRONMENT "LM_TEST_DOCUMENT=${LM_TEST_ROOT}/fixtures/多页 validation.odt")
 add_test(NAME table-text-to-table COMMAND ${LM_GUI_ONLY_LAUNCHER}
   --timeout 300 -- $<TARGET_FILE:table-tests> textToTableWorkflow -o "${LM_TEST_ROOT}/table-text-to-table.txt,txt")
 set_tests_properties(table-text-to-table PROPERTIES TIMEOUT 330 FIXTURES_REQUIRED documents ENVIRONMENT "LM_TEST_DOCUMENT=${LM_TEST_ROOT}/fixtures/多页 validation.odt")
 add_test(NAME render-hardening COMMAND ${LM_OFFSCREEN_LAUNCHER}
   --timeout 150 -- $<TARGET_FILE:render-hardening-tests> -o "${LM_TEST_ROOT}/render-hardening.txt,txt")
 set_tests_properties(render-hardening PROPERTIES TIMEOUT 180 FIXTURES_REQUIRED documents ENVIRONMENT "LM_TEST_DOCUMENT=${LM_TEST_ROOT}/fixtures/多页 validation.odt")
 add_test(NAME logic-hardening COMMAND ${LM_OFFSCREEN_LAUNCHER}
   --timeout 270 -- $<TARGET_FILE:logic-hardening-tests> -o "${LM_TEST_ROOT}/logic-hardening.txt,txt")
 # The exact-source suite completed 75/75 cases in 201.747s. This aggregate
 # watchdog retains scheduling headroom without changing request-level timeouts.
 set_tests_properties(logic-hardening PROPERTIES TIMEOUT 300 FIXTURES_REQUIRED documents ENVIRONMENT "LM_TEST_DOCUMENT=${LM_TEST_ROOT}/fixtures/多页 validation.odt")
 add_test(NAME writer-formatting COMMAND ${LM_OFFSCREEN_LAUNCHER}
   --timeout 2370 -- $<TARGET_FILE:formatting-tests> -o "${LM_TEST_ROOT}/formatting.txt,txt")
# Full native formatting workflows include persisted formatting, navigation,
# revision decisions and separate crash-recovery lifecycles. The 152-case suite
# reached the former 1200s watchdog after 113 passing cases while still making
# progress, then passed standalone in 1696.435s. Individual request deadlines
# remain unchanged; 2400s covers only the registered aggregate process and
# retains scheduling headroom when the strong gate runs other private suites.
set_tests_properties(writer-formatting PROPERTIES TIMEOUT 2400 FIXTURES_REQUIRED documents ENVIRONMENT "LM_TEST_DOCUMENT=${LM_TEST_ROOT}/fixtures/多页 validation.odt")
 add_test(NAME design-safety COMMAND ${LM_OFFSCREEN_LAUNCHER}
   --timeout 90 -- $<TARGET_FILE:design-safety-tests> -o "${LM_TEST_ROOT}/design-safety.txt,txt")
 set_tests_properties(design-safety PROPERTIES TIMEOUT 120 FIXTURES_REQUIRED documents ENVIRONMENT "LM_TEST_DOCUMENT=${LM_TEST_ROOT}/fixtures/多页 validation.odt")
 add_test(NAME table-toolbar-ui COMMAND ${LM_OFFSCREEN_LAUNCHER}
   --timeout 240 -- $<TARGET_FILE:table-toolbar-tests>
   classicTableToolbarLayoutIconsAndLabels
   classicTableToolbarCellVerticalAlignmentWorkflow
   classicTableToolbarCaptionAndSortWorkflow
   classicTableToolbarOverflowAndEpochFence
   classicTableDistributeRowsWorkflow
   -o "${LM_TEST_ROOT}/table-toolbar-ui.txt,txt")
 set_tests_properties(table-toolbar-ui PROPERTIES TIMEOUT 270 FIXTURES_REQUIRED documents
   ENVIRONMENT "LM_TEST_DOCUMENT=${LM_TEST_ROOT}/fixtures/多页 validation.odt;LM_DESIGN_EVIDENCE=${CMAKE_CURRENT_SOURCE_DIR}/.local/table-toolbar-ui")
 add_test(NAME table-toolbar-gui-only COMMAND ${LM_GUI_ONLY_LAUNCHER}
   --timeout 180 -- $<TARGET_FILE:table-toolbar-tests>
   classicTableToolbarPrivateWaylandWorkflow
   classicTableDistributeRowsPrivateWaylandWorkflow
   -o "${LM_TEST_ROOT}/table-toolbar-gui-only.txt,txt")
 set_tests_properties(table-toolbar-gui-only PROPERTIES TIMEOUT 210 FIXTURES_REQUIRED documents
   ENVIRONMENT "LM_TEST_DOCUMENT=${LM_TEST_ROOT}/fixtures/多页 validation.odt;LM_DESIGN_EVIDENCE=${CMAKE_CURRENT_SOURCE_DIR}/.local/table-toolbar-gui-only")
 add_test(NAME foundation-input COMMAND ${LM_OFFSCREEN_LAUNCHER}
   --timeout 90 -- $<TARGET_FILE:input-tests> -o "${LM_TEST_ROOT}/input.txt,txt")
 set_tests_properties(foundation-input PROPERTIES TIMEOUT 120 FIXTURES_REQUIRED documents
   ENVIRONMENT "LM_TEST_DOCUMENT=${LM_TEST_ROOT}/fixtures/多页 validation.odt"
   LABELS "ime-synthetic;CAN_PARALLEL;offscreen-private")
 add_test(NAME foundation-accessibility COMMAND ${LM_GUI_ONLY_LAUNCHER}
   --timeout 120 -- $<TARGET_FILE:accessibility-tests> -o "${LM_TEST_ROOT}/accessibility.txt,txt")
 set_tests_properties(foundation-accessibility PROPERTIES TIMEOUT 150 FIXTURES_REQUIRED documents
   ENVIRONMENT "LM_TEST_DOCUMENT=${LM_TEST_ROOT}/fixtures/多页 validation.odt")
 add_test(NAME recent-documents COMMAND recent-documents-tests -o "${LM_TEST_ROOT}/recent-documents.txt,txt")
 set_tests_properties(recent-documents PROPERTIES TIMEOUT 30 LABELS "CAN_PARALLEL;offscreen-private")
 add_test(NAME writer-domain-state COMMAND writer-domain-state-tests -o "${LM_TEST_ROOT}/writer-domain-state.txt,txt")
 set_tests_properties(writer-domain-state PROPERTIES TIMEOUT 30 LABELS "CAN_PARALLEL;offscreen-private")
 add_test(NAME writer-link-domain COMMAND ${LM_OFFSCREEN_LAUNCHER}
   --timeout 20 -- $<TARGET_FILE:writer-link-domain-tests> -o "${LM_TEST_ROOT}/writer-link-domain.txt,txt")
 set_tests_properties(writer-link-domain PROPERTIES TIMEOUT 30 LABELS "CAN_PARALLEL;offscreen-private")
 add_test(NAME compiled-app-smoke COMMAND ${LM_GUI_ONLY_LAUNCHER}
   --timeout 40 -- $<TARGET_FILE:libreoffice-modern> --allow-system-runtime
   --smoke-output "${LM_TEST_ROOT}/compiled-app.png" "${LM_TEST_ROOT}/fixtures/多页 validation.odt")
 set_tests_properties(compiled-app-smoke PROPERTIES TIMEOUT 70 FIXTURES_REQUIRED documents)
 add_test(NAME compiled-default-writer-smoke COMMAND ${LM_GUI_ONLY_LAUNCHER}
   --timeout 40 -- $<TARGET_FILE:libreoffice-modern> --allow-system-runtime
   --smoke-output "${LM_TEST_ROOT}/compiled-default-writer.png")
 set_tests_properties(compiled-default-writer-smoke PROPERTIES TIMEOUT 70 FIXTURES_REQUIRED documents)
 add_test(NAME compiled-design-lab-smoke COMMAND ${LM_OFFSCREEN_LAUNCHER}
   --timeout 25 -- $<TARGET_FILE:libreoffice-modern> --design-lab
   --smoke-output "${LM_TEST_ROOT}/compiled-design-lab.png")
 set_tests_properties(compiled-design-lab-smoke PROPERTIES TIMEOUT 40)

 # Every registered QGui suite owns a private bus, XDG/HOME tree and
 # LibreOffice profile. Wayland suites additionally own a compositor; Fcitx is
 # exclusive to the native IME suite. Offscreen rendering is not isolation.
 # The lock controls test-vs-test scheduling only; it is not host isolation.
 set(LM_GUI_ONLY_TESTS design-lab-fullscreen architecture-runtime foundation-safety image-wrap
     table-structure table-delete table-select table-split table-split-table table-borders table-cell-background
     table-cell-vertical-alignment table-distribute-rows table-layout table-convert table-text-to-table-preflight table-text-to-table
     table-toolbar-gui-only foundation-accessibility compiled-app-smoke compiled-default-writer-smoke)
 set_tests_properties(${LM_GUI_ONLY_TESTS} PROPERTIES
     PROCESSORS 4 RESOURCE_LOCK lm_wayland_session
     LABELS "MUST_SERIAL;gui-private-no-ime")
 set_tests_properties(architecture-native-fcitx-isolated PROPERTIES
     PROCESSORS 4 RESOURCE_LOCK lm_wayland_session
     LABELS "MUST_SERIAL;ime-native-isolated")
 set(LM_OFFSCREEN_GUI_TESTS design-lab spelling-safety render-hardening
     logic-hardening writer-formatting design-safety table-toolbar-ui foundation-input
     writer-link-domain compiled-design-lab-smoke offscreen-isolation-safety)
 if(LM_TEST_DICTIONARY_EXTENSION)
   list(APPEND LM_OFFSCREEN_GUI_TESTS spelling-native spelling-ui-native)
 endif()
 set_property(TEST ${LM_OFFSCREEN_GUI_TESTS} APPEND PROPERTY
     LABELS "CAN_PARALLEL;offscreen-private")
endif()

set(LM_TRANSLATION_TARGETS libreoffice-modern)
if(BUILD_TESTING)
 list(APPEND LM_TRANSLATION_TARGETS design-lab-tests design-safety-tests table-toolbar-tests validation-tests)
endif()
qt_add_translations(
 TARGETS ${LM_TRANSLATION_TARGETS}
 SOURCE_TARGETS libreoffice-modern lm_backend
 TS_FILES translations/libreoffice_modern_zh_CN.ts
 LUPDATE_OPTIONS -no-obsolete
 LRELEASE_OPTIONS -nounfinished
 RESOURCE_PREFIX "/i18n")

qt_add_resources(libreoffice-modern component_directory PREFIX "/qt/qml/LibreOfficeModern" BASE qml FILES qml/components/qmldir)

qt_add_executable(lm-lok-worker engine/worker_main.cpp engine/LibreOfficeWorker.cpp engine/EngineProtocol.cpp engine/RuntimeConfig.cpp engine/RuntimeManifest.cpp engine/BookmarkActions.cpp engine/SectionActions.cpp engine/writer/images/ImageAlignState.cpp engine/writer/images/ImageArrangeState.cpp engine/writer/bookmarks/BookmarkWorkerState.cpp engine/writer/sections/SectionWorkerState.cpp engine/writer/formatting/CharacterFormatState.cpp engine/writer/formatting/PageColumnsState.cpp engine/writer/formatting/TableLayoutState.cpp engine/writer/formatting/TableLayoutTransaction.cpp engine/writer/formatting/TableSplitWorkerState.cpp engine/writer/formatting/TableDistributeRowsWorkerState.cpp engine/writer/formatting/ListStructureWorkerState.cpp engine/writer/formatting/ParagraphIndentState.cpp engine/writer/history/UndoRedoHistory.cpp engine/writer/indexes/IndexEntryWorkerState.cpp engine/writer/links/HyperlinkWorkerState.cpp engine/writer/references/ReferenceWorkerState.cpp engine/writer/spelling/DictionaryProfileProvisioner.cpp engine/writer/proofreading/SpellingWorkerState.cpp engine/writer/proofreading/ThesaurusWorkerState.cpp engine/writer/statistics/WordCountState.cpp engine/writer/view/ViewLayoutState.cpp engine/writer/view/SelectionModeState.cpp engine/writer/view/OnlineAutoFormatState.cpp engine/HyperlinkActions.cpp engine/ReferenceActions.cpp engine/CommentActions.cpp engine/CommentCatalogue.cpp engine/RedlineActions.cpp engine/RedlineCatalogue.cpp engine/writer/review/RedlineDecisionWorkerState.cpp)
target_include_directories(lm-lok-worker PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${LOK_INCLUDE_DIR})
target_compile_definitions(lm-lok-worker PRIVATE LOK_USE_UNSTABLE_API)
target_sources(lm-lok-worker PRIVATE engine/DocumentImportSafety.cpp)
target_link_libraries(lm-lok-worker PRIVATE Qt6::Gui Qt6::Network
  LibArchive::LibArchive ${CMAKE_DL_LIBS})
add_dependencies(libreoffice-modern lm-lok-worker)
if(UNIX AND NOT APPLE)
 set_target_properties(libreoffice-modern lm-lok-worker PROPERTIES BUILD_RPATH "$ORIGIN/lib" INSTALL_RPATH "$ORIGIN/lib" BUILD_WITH_INSTALL_RPATH TRUE)
endif()
if(BUILD_TESTING)
 add_dependencies(validation-tests lm-lok-worker)
 add_dependencies(foundation-tests lm-lok-worker)
 add_dependencies(input-tests lm-lok-worker)
 add_dependencies(accessibility-tests lm-lok-worker)
 add_dependencies(design-safety-tests lm-lok-worker)
 add_dependencies(table-toolbar-tests lm-lok-worker)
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
endif()
