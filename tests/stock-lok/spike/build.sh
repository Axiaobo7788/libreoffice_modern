#!/usr/bin/env bash
# Build into a new directory. Only the SDK experiment needs UNO development tools.
set -euo pipefail
src=$(cd "$(dirname "$0")/.." && pwd)
core=$(realpath -e "$1")
program=$(realpath -e "$2")
sdk=$(realpath -e "$3")
mkdir -m700 -- "$4"
out=$(realpath -e "$4")
types='com.sun.star.document.XDocumentEventBroadcaster;com.sun.star.document.XDocumentEventListener;com.sun.star.util.XModifiable;com.sun.star.frame.DispatchHelper;com.sun.star.frame.DispatchResultEvent;com.sun.star.frame.DispatchResultState;com.sun.star.frame.Desktop;com.sun.star.frame.XModel;com.sun.star.text.XTextViewCursorSupplier;com.sun.star.text.XTextTable;com.sun.star.beans.XPropertySet;com.sun.star.awt.AsyncCallback;com.sun.star.util.XModifyBroadcaster;com.sun.star.awt.XCallback;com.sun.star.lang.XComponent;com.sun.star.lang.XTypeProvider;com.sun.star.uno.XWeak;com.sun.star.uno.XAggregation;com.sun.star.uno.XComponentContext;com.sun.star.uno.DeploymentException;com.sun.star.uno.XCurrentContext'
LD_LIBRARY_PATH="$program" "$sdk/bin/cppumaker" -Gc -O"$out/uno" "-T$types" "$program/types.rdb" "$program/types/offapi.rdb"
common=(-std=c++17 -pthread -Wall -Wextra -O1 -I"$core/include")
uno=(-DLINUX -DUNX -DGCC -DCPPU_ENV=gcc3 -I"$out/uno" -I"$sdk/include")
libs=(-L"$program" -Wl,-rpath-link,"$program" -l:libuno_cppuhelpergcc3.so.3 -l:libuno_cppu.so.3 -l:libuno_sal.so.3 -l:libuno_salhelpergcc3.so.3)
g++ "${common[@]}" "$src/tab-paste.cpp" -ldl -o "$out/plain"
g++ "${common[@]}" "${uno[@]}" -DM1_SDK_GUARD "$src/tab-paste.cpp" "${libs[@]}" -ldl -o "$out/guard"
g++ "${common[@]}" "${uno[@]}" "$src/spike/receipt-test.cpp" "${libs[@]}" -o "$out/receipt-test"
env -i LD_LIBRARY_PATH="$program" "$out/receipt-test"
g++ -std=c++17 -Wall -Wextra -Werror -pthread -DNDEBUG "$src/spike/permit-test.cpp" -o "$out/permit-test"
"$out/permit-test"
g++ -std=c++17 -Wall -Wextra -Werror -DNDEBUG "$src/spike/pair-save-test.cpp" -o "$out/pair-save-test"
"$out/pair-save-test"
