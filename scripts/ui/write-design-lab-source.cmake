execute_process(
  COMMAND git -C "${LM_PROJECT_ROOT}" rev-parse --show-toplevel HEAD
  RESULT_VARIABLE git_result
  OUTPUT_VARIABLE checkout
  OUTPUT_STRIP_TRAILING_WHITESPACE
  ERROR_QUIET)

set(source_commit "unknown")
if(git_result STREQUAL "0" AND checkout MATCHES "^([^\n]+)\n([0-9a-f]+)$")
  set(commit "${CMAKE_MATCH_2}")
  file(REAL_PATH "${CMAKE_MATCH_1}" checkout_root)
  file(REAL_PATH "${LM_PROJECT_ROOT}" project_root)
  string(LENGTH "${commit}" hash_length)
  if(checkout_root STREQUAL project_root AND hash_length EQUAL 40)
    set(source_commit "${commit}")
  endif()
endif()

# Only this small unit changes when an incremental build moves to another HEAD.
file(CONFIGURE OUTPUT "${LM_SOURCE_OUTPUT}" CONTENT [=[
#include <QString>

QString designLabSourceCommit() {
  return QStringLiteral("@source_commit@");
}
]=] @ONLY)
