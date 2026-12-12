#!/usr/bin/env python3
"""Show the unstable Kit offsets of pinned vs installed headers without loading LO."""
from pathlib import Path
import subprocess
import tempfile
repo = Path(__file__).resolve().parents[2]
source = '''#define LOK_USE_UNSTABLE_API
#include <LibreOfficeKit/LibreOfficeKit.h>
#include <cstdio>
int main() { std::printf("officeClassSize=%zu documentClassSize=%zu accessibility=%zu paragraph=%zu caret=%zu\\n", sizeof(LibreOfficeKitClass), sizeof(LibreOfficeKitDocumentClass), offsetof(LibreOfficeKitDocumentClass,setAccessibilityState), offsetof(LibreOfficeKitDocumentClass,getA11yFocusedParagraph), offsetof(LibreOfficeKitDocumentClass,getA11yCaretPosition)); }
'''
with tempfile.TemporaryDirectory(prefix='lm-abi-report-') as directory:
    work = Path(directory)
    (work/'probe.cpp').write_text(source)
    for label, include in [('pinned25.8', repo/'engine/lok25'), ('pinned26.8', repo/'engine/lok26'), ('installed', Path('/usr/include'))]:
        subprocess.run(['c++', str(work/'probe.cpp'), '-I'+str(include), '-o', str(work/'probe')], check=True)
        print(label, subprocess.check_output([str(work/'probe')], text=True).strip())
