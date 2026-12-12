cmake_minimum_required(VERSION 3.24)
project(LibreOfficeModern VERSION 0.1 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Qt6 6.10 REQUIRED COMPONENTS Core Gui Quick QuickControls2 Network LinguistTools)
find_package(LibArchive REQUIRED)
# Never mix unstable Kit vtables. Keep the differential build opt-in
# until the stock 26.8 migration meets its conformance gate.
option(LM_STOCK_LOK26 "Build against the pinned TDF 26.8.3.1 runtime only" OFF)
if(LM_STOCK_LOK26)
 set(LOK_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/engine/lok26")
 add_compile_definitions(LM_STOCK_LOK26=1)
else()
 set(LOK_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/engine/lok25")
endif()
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

include(CTest)
if(BUILD_TESTING)
 add_subdirectory(tests)
endif()

set(LM_TRANSLATION_TARGETS libreoffice-modern)
if(BUILD_TESTING)
 get_property(LM_TEST_TRANSLATION_TARGETS GLOBAL PROPERTY LM_TEST_TRANSLATION_TARGETS)
 list(APPEND LM_TRANSLATION_TARGETS ${LM_TEST_TRANSLATION_TARGETS})
endif()
qt_add_translations(
 TARGETS ${LM_TRANSLATION_TARGETS}
 SOURCE_TARGETS libreoffice-modern lm_backend
 TS_FILES translations/libreoffice_modern_zh_CN.ts
 LUPDATE_OPTIONS -no-obsolete
 LRELEASE_OPTIONS -nounfinished
 RESOURCE_PREFIX "/i18n")
