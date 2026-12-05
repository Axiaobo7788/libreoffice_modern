# Reusable, statically auditable CMake test registration helpers for M0-T.
# These helpers centralize mechanics only (launcher wiring, 4-axis labels,
# resource locks, processor accounting, translation target collection) and
# fail closed at CMake configure time on missing or unsafe declarations.

set(LM_VALID_EVIDENCE_CLASSES
  UNIT CONTRACT ENGINE FAULT UI CONFORMANCE PERF SOURCE_BLIND)
set(LM_VALID_ENVIRONMENTS
  PURE WORKER_PRIVATE OFFSCREEN_PRIVATE GUI_PRIVATE NATIVE_IME_PRIVATE)
set(LM_VALID_SCHEDULING
  CAN_PARALLEL MUST_SERIAL)
set(LM_VALID_DOMAINS
  WRITER_FORMATTING WRITER_SEARCH WRITER_TABLE WRITER_REVIEW
  WRITER_STRUCTURE WRITER_FIELDS WRITER_IMAGES WRITER_PROOFREADING
  WRITER_VIEW WRITER_HISTORY WRITER_LINKS WRITER_DOMAIN_STATE
  DOCUMENT_LIFECYCLE DOCUMENT_EXPORT
  CORE_PROTOCOL CORE_HISTORY CORE_RENDERING CORE_ARCHITECTURE
  CLASSIC_CHROME CLASSIC_WAYLAND_UI
  INPUT_IME ACCESSIBILITY ISOLATION_SAFETY BUILD_GOVERNANCE)

function(lm_add_test_executable target)
  cmake_parse_arguments(PARSE_ARGV 1 ARG
    "NEEDS_WORKER;NEEDS_QML;NEEDS_TRANSLATIONS;NEEDS_ORACLES;NEEDS_SOURCE_COMMIT;NO_BACKEND"
    ""
    "SOURCES;LINKS;EXTRA_DEFS")
  if(ARG_KEYWORDS_MISSING_VALUES)
    message(FATAL_ERROR
      "lm_add_test_executable(${target}): keywords missing values: ${ARG_KEYWORDS_MISSING_VALUES}")
  endif()
  if(NOT ARG_SOURCES)
    message(FATAL_ERROR "lm_add_test_executable(${target}): SOURCES is required")
  endif()
  if(ARG_UNPARSED_ARGUMENTS)
    message(FATAL_ERROR
      "lm_add_test_executable(${target}): unexpected arguments: ${ARG_UNPARSED_ARGUMENTS}")
  endif()

  set(_sources ${ARG_SOURCES})
  if(ARG_NEEDS_SOURCE_COMMIT)
    list(APPEND _sources "${LM_DESIGN_SOURCE_CPP}")
  endif()

  qt_add_executable(${target} ${_sources})
  set_target_properties(${target} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")

  if(NOT ARG_NO_BACKEND)
    target_link_libraries(${target} PRIVATE lm_backend)
  endif()
  target_link_libraries(${target} PRIVATE Qt6::Test ${ARG_LINKS})

  set(_requires_gui_isolation FALSE)
  if(ARG_NEEDS_QML)
    set(_requires_gui_isolation TRUE)
    target_link_libraries(${target} PRIVATE Qt6::QuickControls2)
    target_compile_definitions(${target} PRIVATE
      LM_QML_DIR="${PROJECT_SOURCE_DIR}/qml")
  endif()
  foreach(_link IN LISTS ARG_LINKS)
    if(_link STREQUAL "lm_test_qml_support"
       OR _link STREQUAL "Qt6::QuickControls2"
       OR _link STREQUAL "Qt6::Quick"
       OR _link STREQUAL "Qt6::Gui"
       OR _link STREQUAL "Qt6::Widgets")
      set(_requires_gui_isolation TRUE)
    endif()
  endforeach()
  if(_requires_gui_isolation)
    set_target_properties(${target} PROPERTIES LM_REQUIRES_GUI_ISOLATION TRUE)
    set_property(GLOBAL APPEND PROPERTY LM_GUI_ISOLATION_TARGETS "${target}")
  endif()
  if(ARG_NEEDS_ORACLES)
    target_compile_definitions(${target} PRIVATE
      LM_TEST_SCRIPTS="${PROJECT_SOURCE_DIR}/tests"
      LM_PYTHON_EXECUTABLE="${Python3_EXECUTABLE}")
  endif()
  if(ARG_EXTRA_DEFS)
    target_compile_definitions(${target} PRIVATE ${ARG_EXTRA_DEFS})
  endif()
  if(ARG_NEEDS_WORKER)
    add_dependencies(${target} lm-lok-worker)
  endif()
  if(ARG_NEEDS_SOURCE_COMMIT)
    add_dependencies(${target} design-lab-source)
  endif()
  if(ARG_NEEDS_TRANSLATIONS)
    set_property(GLOBAL APPEND PROPERTY LM_TEST_TRANSLATION_TARGETS ${target})
  endif()
endfunction()

function(lm_register_ctest)
  cmake_parse_arguments(PARSE_ARGV 0 ARG
    "REQUIRE_FCITX_METRICS;NO_QTEST_LOG"
    "NAME;TARGET;PYTHON_SCRIPT;MODE;EVIDENCE_CLASS;DOMAIN;SCHEDULING;LAUNCHER_TIMEOUT;CTEST_TIMEOUT;FIXTURES_SETUP;QTEST_LOG"
    "CASES;ARGS;FIXTURES_REQUIRED;EXTRA_ENV;EXTRA_LABELS")

  if(ARG_KEYWORDS_MISSING_VALUES)
    message(FATAL_ERROR
      "lm_register_ctest(${ARG_NAME}): keywords missing values: ${ARG_KEYWORDS_MISSING_VALUES}")
  endif()
  set(_has_launcher_timeout FALSE)
  set(_has_ctest_timeout FALSE)
  if(ARGC GREATER 0)
    math(EXPR _last_arg "${ARGC} - 1")
    foreach(_arg_idx RANGE 0 ${_last_arg})
      set(_arg_val "${ARGV${_arg_idx}}")
      if(_arg_val STREQUAL "LAUNCHER_TIMEOUT")
        set(_has_launcher_timeout TRUE)
      elseif(_arg_val STREQUAL "CTEST_TIMEOUT")
        set(_has_ctest_timeout TRUE)
      endif()
    endforeach()
  endif()
  if(NOT ARG_NAME)
    message(FATAL_ERROR "lm_register_ctest: NAME is required")
  endif()
  string(LENGTH "${ARG_NAME}" _name_len)
  if(NOT ARG_NAME MATCHES "^[A-Za-z0-9._-]+$"
     OR ARG_NAME MATCHES "^\\."
     OR ARG_NAME MATCHES "\\.\\."
     OR _name_len GREATER 128)
    message(FATAL_ERROR
      "lm_register_ctest(${ARG_NAME}): NAME must match ^[A-Za-z0-9._-]+$, have length <= 128, no leading '.', and no '..'")
  endif()
  if(ARG_UNPARSED_ARGUMENTS)
    message(FATAL_ERROR
      "lm_register_ctest(${ARG_NAME}): unexpected arguments: ${ARG_UNPARSED_ARGUMENTS}")
  endif()
  if((ARG_TARGET AND ARG_PYTHON_SCRIPT) OR (NOT ARG_TARGET AND NOT ARG_PYTHON_SCRIPT))
    message(FATAL_ERROR
      "lm_register_ctest(${ARG_NAME}): specify exactly one of TARGET or PYTHON_SCRIPT")
  endif()

  list(FIND LM_VALID_EVIDENCE_CLASSES "${ARG_EVIDENCE_CLASS}" _ev_idx)
  if(_ev_idx EQUAL -1)
    message(FATAL_ERROR
      "lm_register_ctest(${ARG_NAME}): invalid EVIDENCE_CLASS '${ARG_EVIDENCE_CLASS}'")
  endif()
  list(FIND LM_VALID_ENVIRONMENTS "${ARG_MODE}" _mode_idx)
  if(_mode_idx EQUAL -1)
    message(FATAL_ERROR
      "lm_register_ctest(${ARG_NAME}): invalid MODE '${ARG_MODE}'")
  endif()
  list(FIND LM_VALID_DOMAINS "${ARG_DOMAIN}" _dom_idx)
  if(_dom_idx EQUAL -1)
    message(FATAL_ERROR
      "lm_register_ctest(${ARG_NAME}): invalid DOMAIN '${ARG_DOMAIN}'")
  endif()
  list(FIND LM_VALID_SCHEDULING "${ARG_SCHEDULING}" _sched_idx)
  if(_sched_idx EQUAL -1)
    message(FATAL_ERROR
      "lm_register_ctest(${ARG_NAME}): invalid SCHEDULING '${ARG_SCHEDULING}'")
  endif()

  if(ARG_MODE STREQUAL "PURE" AND ARG_TARGET)
    if(ARG_TARGET STREQUAL "libreoffice-modern")
      message(FATAL_ERROR
        "lm_register_ctest(${ARG_NAME}): GUI target '${ARG_TARGET}' must not run in MODE PURE")
    endif()
    set(_target_requires_gui FALSE)
    if(TARGET "${ARG_TARGET}")
      get_target_property(_target_requires_gui "${ARG_TARGET}" LM_REQUIRES_GUI_ISOLATION)
    else()
      get_property(_gui_targets GLOBAL PROPERTY LM_GUI_ISOLATION_TARGETS)
      if(_gui_targets)
        list(FIND _gui_targets "${ARG_TARGET}" _gui_idx)
        if(NOT _gui_idx EQUAL -1)
          set(_target_requires_gui TRUE)
        endif()
      endif()
    endif()
    if(_target_requires_gui)
      message(FATAL_ERROR
        "lm_register_ctest(${ARG_NAME}): target '${ARG_TARGET}' requires GUI isolation (LM_REQUIRES_GUI_ISOLATION) and must not run in MODE PURE")
    endif()
  endif()

  if(ARG_MODE STREQUAL "GUI_PRIVATE" OR ARG_MODE STREQUAL "NATIVE_IME_PRIVATE")
    if(NOT ARG_SCHEDULING STREQUAL "MUST_SERIAL")
      message(FATAL_ERROR
        "lm_register_ctest(${ARG_NAME}): ${ARG_MODE} must declare SCHEDULING MUST_SERIAL")
    endif()
  endif()

  if(ARG_MODE STREQUAL "NATIVE_IME_PRIVATE")
    if(NOT ARG_NAME STREQUAL "architecture-native-fcitx-isolated")
      message(FATAL_ERROR
        "lm_register_ctest(${ARG_NAME}): NATIVE_IME_PRIVATE is exclusive to architecture-native-fcitx-isolated")
    endif()
  elseif(ARG_REQUIRE_FCITX_METRICS)
    message(FATAL_ERROR
      "lm_register_ctest(${ARG_NAME}): REQUIRE_FCITX_METRICS requires MODE NATIVE_IME_PRIVATE")
  endif()

  if(ARG_MODE STREQUAL "PURE")
    if(_has_launcher_timeout OR DEFINED ARG_LAUNCHER_TIMEOUT)
      message(FATAL_ERROR
        "lm_register_ctest(${ARG_NAME}): MODE PURE must not specify LAUNCHER_TIMEOUT")
    endif()
    if(_has_ctest_timeout OR DEFINED ARG_CTEST_TIMEOUT)
      if(NOT ARG_CTEST_TIMEOUT MATCHES "^[1-9][0-9]*$")
        message(FATAL_ERROR
          "lm_register_ctest(${ARG_NAME}): CTEST_TIMEOUT must be a positive integer, got '${ARG_CTEST_TIMEOUT}'")
      endif()
    endif()
  else()
    if(NOT ARG_LAUNCHER_TIMEOUT OR NOT ARG_LAUNCHER_TIMEOUT MATCHES "^[1-9][0-9]*$")
      message(FATAL_ERROR
        "lm_register_ctest(${ARG_NAME}): ${ARG_MODE} requires a positive integer LAUNCHER_TIMEOUT")
    endif()
    if(NOT ARG_CTEST_TIMEOUT OR NOT ARG_CTEST_TIMEOUT MATCHES "^[1-9][0-9]*$")
      message(FATAL_ERROR
        "lm_register_ctest(${ARG_NAME}): ${ARG_MODE} requires a positive integer CTEST_TIMEOUT")
    endif()
    if(NOT ARG_CTEST_TIMEOUT GREATER ARG_LAUNCHER_TIMEOUT)
      message(FATAL_ERROR
        "lm_register_ctest(${ARG_NAME}): CTEST_TIMEOUT (${ARG_CTEST_TIMEOUT}) must be strictly greater than LAUNCHER_TIMEOUT (${ARG_LAUNCHER_TIMEOUT})")
    endif()
  endif()

  set(_cmd)
  if(ARG_MODE STREQUAL "OFFSCREEN_PRIVATE" OR ARG_MODE STREQUAL "WORKER_PRIVATE")
    list(APPEND _cmd ${LM_OFFSCREEN_LAUNCHER}
      --suite-name "${ARG_NAME}" --timeout "${ARG_LAUNCHER_TIMEOUT}" --)
  elseif(ARG_MODE STREQUAL "GUI_PRIVATE")
    list(APPEND _cmd ${LM_GUI_ONLY_LAUNCHER}
      --suite-name "${ARG_NAME}" --timeout "${ARG_LAUNCHER_TIMEOUT}" --)
  elseif(ARG_MODE STREQUAL "NATIVE_IME_PRIVATE")
    list(APPEND _cmd ${LM_FCITX_LAUNCHER}
      --suite-name "${ARG_NAME}" --timeout "${ARG_LAUNCHER_TIMEOUT}")
    if(ARG_REQUIRE_FCITX_METRICS)
      list(APPEND _cmd --require-fcitx-metrics)
    endif()
    list(APPEND _cmd --)
  endif()

  if(ARG_TARGET)
    list(APPEND _cmd $<TARGET_FILE:${ARG_TARGET}>)
  else()
    list(APPEND _cmd ${Python3_EXECUTABLE} "${PROJECT_SOURCE_DIR}/${ARG_PYTHON_SCRIPT}")
  endif()

  if(ARG_CASES)
    list(APPEND _cmd ${ARG_CASES})
  endif()
  if(ARG_ARGS)
    list(APPEND _cmd ${ARG_ARGS})
  endif()

  if(ARG_TARGET AND NOT ARG_NO_QTEST_LOG)
    if(LM_TEST_ROOT)
      file(MAKE_DIRECTORY "${LM_TEST_ROOT}")
    endif()
    if(ARG_QTEST_LOG)
      set(_qtest_log "${ARG_QTEST_LOG}")
    else()
      set(_qtest_log "${ARG_NAME}.txt")
    endif()
    list(APPEND _cmd -o "-,txt" -o "${LM_TEST_ROOT}/${_qtest_log},txt")
  endif()

  add_test(NAME "${ARG_NAME}" COMMAND ${_cmd})

  set(_labels
    "${ARG_EVIDENCE_CLASS}"
    "${ARG_MODE}"
    "${ARG_DOMAIN}"
    "${ARG_SCHEDULING}")
  if(ARG_MODE STREQUAL "GUI_PRIVATE")
    list(APPEND _labels "gui-private-no-ime")
  elseif(ARG_MODE STREQUAL "NATIVE_IME_PRIVATE")
    list(APPEND _labels "ime-native-isolated")
  elseif(ARG_MODE STREQUAL "OFFSCREEN_PRIVATE" OR ARG_MODE STREQUAL "WORKER_PRIVATE")
    list(APPEND _labels "offscreen-private")
  endif()
  if(ARG_EXTRA_LABELS)
    list(APPEND _labels ${ARG_EXTRA_LABELS})
  endif()
  list(REMOVE_DUPLICATES _labels)

  set_tests_properties("${ARG_NAME}" PROPERTIES LABELS "${_labels}")

  if(ARG_CTEST_TIMEOUT)
    set_tests_properties("${ARG_NAME}" PROPERTIES TIMEOUT "${ARG_CTEST_TIMEOUT}")
  endif()
  if(ARG_MODE STREQUAL "GUI_PRIVATE" OR ARG_MODE STREQUAL "NATIVE_IME_PRIVATE")
    set_tests_properties("${ARG_NAME}" PROPERTIES
      PROCESSORS 4
      RESOURCE_LOCK lm_wayland_session)
  endif()
  if(ARG_FIXTURES_SETUP)
    set_tests_properties("${ARG_NAME}" PROPERTIES
      FIXTURES_SETUP "${ARG_FIXTURES_SETUP}")
  endif()
  if(ARG_FIXTURES_REQUIRED)
    set_tests_properties("${ARG_NAME}" PROPERTIES
      FIXTURES_REQUIRED "${ARG_FIXTURES_REQUIRED}")
  endif()
  if(ARG_EXTRA_ENV)
    set_tests_properties("${ARG_NAME}" PROPERTIES
      ENVIRONMENT "${ARG_EXTRA_ENV}")
  endif()
endfunction()
