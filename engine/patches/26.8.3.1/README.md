# LibreOffice 26.8.3.1 Core patch stack

## Development base and replay

The development build on `main` compiles Modern directly, using its tracked
headers and manifest pin. The Core patches supply the bounded Engine changes
behind that pin. For a separate Core build use the official
`libreoffice-26.8.3.1` core archive, commit
`861effc5289d539f15c4c18d1ba8579ffd78728b`, archive SHA-256
`83006a81376988d04a73eaa4dcf44f6f12774a81fd763726406a831905a9de28`.

Verify the archive and extract a pristine reference. In a separate Core build
tree, apply the numbered patches in order with zero fuzz. Apply the replay
prerequisites between 0019 and 0020. They restore the two blank lines in the
verified VCL inputs and the three Writer includes used by the compiled candidate.
The numbered patches and their manifest-bound digests are unchanged.

```sh
set -eu
patches="$PWD/engine/patches/26.8.3.1"
for change in "$patches"/[0-9][0-9][0-9][0-9]-*.patch; do
    if [ "${change##*/}" = 0020-writer-visible-page-geometry.patch ]; then
        patch -d "$candidate" -p1 --batch --forward --fuzz=0 < "$patches/0020-replay-prerequisites.diff"
    fi
    patch -d "$candidate" -p1 --batch --forward --fuzz=0 < "$change"
done
```

A failed patch is a stop for that tree. Use the component and runtime assembly
steps below to recover the pair. The existing staging tools preserve exact
historical overlay replay. Daily Modern builds start at the repository root.

For historical replay from a shallow or single-branch clone, fetch these
checkpoints explicitly:

```sh
git fetch origin tag checkpoint/lo25-writer-reference \
  tag checkpoint/lo26-stock-ordering tag checkpoint/lo26-m7-overlay
```

`checkpoint/lo26-stock-ordering` preserves `3faa1a8`, which the historical
overlay and its negative control import by SHA. `checkpoint/lo26-m7-overlay`
preserves the final overlay-era source lineage. The tags contain source and
evidence identities. The runtime binaries remain local artifacts.

### Retained Linux build settings

The [official source archive](https://download.documentfoundation.org/libreoffice/src/26.8.3/libreoffice-26.8.3.1.tar.xz)
is identified by the SHA-256 above. A matching archive is also retained locally for
offline recovery. Use a space-free Core work directory. The recorded stage-33
Linux x86-64 Core build used GCC 16.2.1, GNU Make, binutils, pkg-config, Python,
Perl, Bison, Flex and gperf. The configuration used system development libraries
including ICU 78.3, libxml2, libxslt, NSS/NSPR, xmlsec with the NSS backend,
fontconfig, FreeType, HarfBuzz and the document-filter libraries. LibreOffice's
`download.lst` pins sources for enabled bundled dependencies. Let configure
report missing development packages on the receiving host.

The following flags come from the retained Core configure log. The four
stage-33 Writer, VCL, Office, and XML export libraries match that build tree
byte for byte. Database connectivity uses its upstream default with the
three unneeded SDBC drivers disabled. The earlier entry-only configuration
that disabled database connectivity cannot build the complete Writer pair.

```sh
./configure \
  --disable-gui --enable-headless --without-help --without-java --without-fonts \
  --with-galleries=no --with-theme=colibre --disable-skia --disable-dbus \
  --disable-gtk3 --disable-kf6 --disable-qt6 --disable-avmedia \
  --disable-mariadb-sdbc --disable-report-builder --disable-pdfium --disable-poppler \
  --disable-libcmis --disable-coinmp --disable-lpsolve --disable-sdremote --disable-ldap \
  --disable-odk --disable-zxing --disable-scripting --disable-cups --disable-dconf \
  --disable-gio --disable-extensions --disable-firebird-sdbc --disable-postgresql-sdbc \
  --disable-online-update --disable-werror --disable-optimized --without-doxygen \
  --with-parallelism=3 --with-system-libs --disable-eot --disable-xmlhelp --disable-gpgmepp \
  --without-system-cppunit --without-system-libwpg --without-system-libebook \
  --without-system-mythes --without-system-box2d --without-system-libfixmath \
  --without-system-boost --without-system-fast-float --without-system-frozen \
  --without-system-dragonbox --without-system-mdds --without-system-orcus \
  --without-system-zxcvbn --without-system-quickjs --without-system-afdko \
  --without-system-odbc --without-system-sane --without-system-epoxy --disable-pdfimport
```

Use the component and assembly instructions below when rebuilding Core.
The transition to a different toolchain or library set can change the final
binary and manifest. A full clean Core binary rebuild was not part of the
handoff. The exact development Kit is recovered via the
[Linux handoff assets](../../../docs/validation-development.md#fresh-linux-environment-and-handoff-assets).
Changing its pin requires independent ABI, runtime, and document verification.

### Ubuntu 22.04 native development recovery

On Ubuntu 22.04, GCC 11 is below the 26.8 build minimum. Use Clang 18 and
Python 3.12+ on `PATH`. The host's md4c, xmlsec, HarfBuzz and graphite
packages do not satisfy this Core configuration; the native configure script
uses the upstream bundled versions and records its exact choices in
`config_host.mk`. Resolve missing development headers through the system
package manager; let `make fetch` retrieve checksummed upstream external
sources from `download.lst`. Keep pristine and patched trees independent,
following the zero-fuzz replay above.

```sh
candidate="$PWD/.local/core-26.8.3.1/candidate/libreoffice-26.8.3.1"
# First put a Python 3.12+ environment on PATH. The Core checkout is already
# replayed from the verified archive; do not run configure on the pristine tree.
scripts/runtime/configure-native-core.sh "$candidate"
make -C "$candidate" fetch
# Use the component targets below with -j2 -l2 on a two-CPU host.
# Prevent archive builds nested under Modern from inheriting its Git BuildId.
export GIT_CEILING_DIRECTORIES="$PWD"
```

The generated `program/versionrc` must contain exactly one empty `buildid=`
line (source-archive convention), **not** a Modern commit. An empty BuildId
alone is not provenance: the native staging tool rechecks the pristine tree,
complete patch surface, upstream archive SHA-256, built LOK headers, configured
version, required Writer services, all staged file digests and ELF dependencies.
Stage into a new ignored directory only after the component builds complete:

```sh
python3 scripts/runtime/test-stage-native-kit.py
python3 scripts/runtime/stage-native-kit.py \
  .local/core-26.8.3.1/libreoffice-26.8.3.1.tar.xz \
  .local/core-26.8.3.1/pristine/libreoffice-26.8.3.1 \
  "$candidate" .local/native-kit-26.8.3.1
```

The output includes a manifest, source/config/patch and ELF dependency
attestation, but it does **not** change the Modern Engine's immutable
`kitManifestPin`. Verify the new manifest and its admission checks before
pinning the new digest and rebuilding the helper; no native build constitutes
Production Promotion or a distributable package.

## Historical entry differential

[The stock probe](../../../tests/stock-lok/README.md) observed a return
without a poll. Kit calls InitVCL before lo_runLoop registers its callbacks,
updates the main thread and calls soffice_main. ImplSVMain returns early
on that pre-initialized path. The candidate admits the existing Sal entry
only for a live Linux Kit unipoll caller outside application main, execute,
quit and deinitialization. SVP requires a non-null closure. Keep the
ordinary desktop and platform recursion guard. No Writer or public ABI edits.

From the Modern checkout, with an untouched extracted tree in `$upstream`
and **another disposable copy** in `$candidate`:

```sh
python3 -B tests/engine-loop/check-entry.py "$upstream"
p="$PWD/engine/patches/26.8.3.1/0001-linux-kit-unipoll-entry.patch"
cmp "$upstream/vcl/source/app/svmain.cxx" "$candidate/vcl/source/app/svmain.cxx"
patch -d "$candidate" -p1 --batch --forward --fuzz=0 < "$p"
```

The fast check compiles the corresponding branches with doubles for
1,024 input combinations per source and platform, checks nested entry and
byte-exact reversal. It cannot validate VCL lifetime. Build both variants
with matching settings in private build directories. Keep separate binary
digests and profiles. Require first poll on the calling thread and clean
exit, then compare physical Tab in plain and numbered cells, subsequent
input, saved XML and independent reopen. A successful entry is no receipt
for editing. Do not use a custom build with the official binary hash oracle.

To roll back, stop using the experimental build. In the disposable copy
only, reverse the patch and compare against the pristine source.

```sh
patch -d "$candidate" -p1 --batch --reverse --fuzz=0 < "$p"
cmp "$upstream/vcl/source/app/svmain.cxx" "$candidate/vcl/source/app/svmain.cxx"
```

## Linked VCL control

On Linux configure a dedicated, space-free source copy for headless SVP,
with the pinned upstream headers. Build `Library_vcl` before applying the
patch. Preserve the resulting stock library. After applying the patch,
build the candidate and the matching UNO bridge, services and configmgr
in the same toolchain. No application install or host office is needed.

```sh
# Standalone alternative to the apply example above. Start with an
# unpatched, configured $candidate and an absent output directory.
set -eu
p="$PWD/engine/patches/26.8.3.1/0001-linux-kit-unipoll-entry.patch"
python3 -B tests/engine-loop/check-entry.py "$candidate"
d="$PWD/.local/vcl-control"
s="$candidate"
test ! -e "$d"
mkdir -p "$d/api" "$d/pair/stock/program" "$d/pair/candidate/program"
# Before patching, record the pristine library in the next step.
make -C "$s" -f Makefile.gbuild -j3 Library_vcl
cp "$s/instdir/program/libvcllo.so" "$d/pair/stock/program/"
patch -d "$s" -p1 --batch --forward --fuzz=0 < "$p"
make -C "$s" -f Makefile.gbuild -j3 Library_gcc3_uno Rdb_ure/services Library_configmgr Library_vcl
cp "$s/workdir/UnoApiTarget/"{udkapi,offapi}.rdb "$d/api/"
cp "$s/workdir/ComponentTarget/configmgr/source/configmgr.component" "$d/api/"
cp "$s/instdir/program/"* "$d/pair/candidate/program/"
for f in "$d/pair/candidate/program/"*; do
  if [ "${f##*/}" != libvcllo.so ]; then cp "$f" "$d/pair/stock/program/"; fi
done
lib="$d/pair/stock/program"
g++ -std=c++20 -fPIC -DCPPU_ENV=gcc3 -DLINUX -DNDEBUG -DOSL_DEBUG_LEVEL=0 \
  -DUNIX -DUNX -DX86_64 -D_PTHREADS -D_REENTRANT -DLIBO_INTERNAL_ONLY -pthread \
  -I"$s/include" -I"$s/config_host" -I"$s/workdir/UnoApiHeadersTarget/offapi/normal" \
  -I"$s/workdir/UnoApiHeadersTarget/udkapi/normal" tests/engine-loop/vcl-loop.cxx \
  -o "$d/probe-final" -L"$lib" "-Wl,-rpath-link,$lib" -lvcllo -lcomphelper \
  -l:libuno_cppuhelpergcc3.so.3 -l:libuno_cppu.so.3 -l:libuno_sal.so.3
# Only within the existing private-GUI authorization scope.
python3 scripts/test/run-isolated-gui-tests.py --offscreen --human-authorized-active-host \
  --owned-base "$d/isolated" --suite-name m1-vcl-loop --timeout 210 -- \
  /usr/bin/python3 -B "$PWD/tests/engine-loop/check-vcl-loop.py" "$d"
```

Use a fresh minimal library output directory with regular files. The
checker rejects differences outside VCL and records the input hashes.
Each child has a new profile and no desktop bus. This exercises actual
VCL, Application::Execute and SVP with a test Application. Stock zero
polls reproduce the blocker. The candidate must enter on its caller,
reject nested entry and stay stopped after a negative poll. Inactive Kit,
missing poll and null closure must retain the original early return.
Desktop startup, public Kit runLoop and Writer are separate gates.

## Public Kit document control

The [Writer probe](../../../tests/engine-loop/kit-writer.cxx) uses only the
public Kit ABI. Its [runner](../../../tests/engine-loop/check-kit-writer.py)
pins the TDF Linux 25.8.3.2 control, generates its own inputs and checks four
processes. Keep the experiment outside the product installation. An older
libxml2 SONAME, if required, belongs in the test directory only. Use the
verified copy from the control and leave the host loader configuration alone.

From the checkout, with `program` set to the control's program directory
and an existing private offscreen authorization:

```bash
set -eu
d=$(mktemp -d "$PWD/.local/kit-writer.XXXXXXXX")
link=()
loader=()
if [[ -n ${control_xml2:-} ]]; then
  link=(-Wl,--no-as-needed "$control_xml2" '-Wl,-rpath,$ORIGIN/lib')
  loader=(--libxml2 "$control_xml2")
fi
g++ -std=c++17 -Wall -Wextra -Werror -O1 -pthread -Iengine/lok25 \
  tests/engine-loop/kit-writer.cxx -ldl "${link[@]}" -o "$d/probe"
python3 -B scripts/test/run-isolated-gui-tests.py --offscreen \
  --human-authorized-active-host --owned-base "$d/runs" --timeout 190 \
  --suite-name kit-writer-control -- /usr/bin/python3 -B \
  "$PWD/tests/engine-loop/check-kit-writer.py" "$program" "$d/probe" "${loader[@]}"
```

The setup must reach A1. Plain input begins after the first paste. Numbered
input begins at the first editable position following the generated prefix.
In both cases one outer poll issues physical Tab, paste and Save As without
waiting for a cell callback. Inspect the saved ODF and an independent
re-export of each file. Only the plain case may write B1. The list case
must retain text in A1 and increase its list depth. A callback on its own
cannot satisfy these checks. The reference binary identity check must stay
intact when testing a separately attested experimental build.

## Self-built public Kit pair

The headless comparison uses separate, test-owned Linux builds. Start with
the exact extracted core archive as `upstream` and its disposable copy as
`candidate`. Use space-free build paths. Complete the VCL pair above with
the same toolchain and settings as the Kit build, retaining the original
library as `original_vcl`. Include database connectivity, even for Writer.
Keep the signed TDF runtime and its checks separate.

The following gbuild targets cover the entry control. The Writer targets
add the document leg. These are components of a test assembly, not an
installer. Avoid concurrent builds in the same directory.

```bash
set -eu
s="$candidate"
g=(make -C "$s" -f Makefile.gbuild -j3)
"${g[@]}" Library_sofficeapp Package_instsetoo_native_setup \
  Package_instsetoo_native_setup_ure UnoApi_udkapi UnoApi_offapi Rdb_ure/services \
  Library_gcc3_uno Library_configmgr Package_postprocess_registry Library_fwk \
  Library_i18npool Library_localedata_en Library_ucb1 Library_ucpfile1 \
  Library_ucppkg1 Library_package2 Library_xstor Library_uui Library_unoxml \
  Library_filterconfig Library_storagefd Library_embobj Package_extras_cfgusr \
  Package_extras_autotextuser Package_extras_gallmytheme Library_deployment \
  Library_log Library_ucpexpand1 Library_ucpext Library_ucptdoc1
# Omit only for the separate --entry-only control.
"${g[@]}" Library_sw Library_swd Library_swui Library_i18nsearch \
  UIConfig_svt UIConfig_sfx Library_fsstorage Library_unordf Library_xmlsecurity
# Include before staging for the Modern helper (Shared Core Smoke saves
# and reopens DOCX). The direct Kit ODT-only control does not require it.
"${g[@]}" Library_msword Library_sw_writerfilter
d=$(mktemp -d "$PWD/.local/kit-pair.XXXXXXXX")
python3 -B tests/engine-loop/stage-kit-pair.py "$upstream" "$s" "$original_vcl" "$d/pair"
cc=(g++ -std=c++17 -pthread -O1 -Wall -Wextra -Werror -I"$s/include")
"${cc[@]}" tests/stock-lok/unipoll.cpp -ldl -o "$d/poll"
"${cc[@]}" tests/engine-loop/threaded.cxx -ldl -o "$d/threaded"
"${cc[@]}" tests/engine-loop/kit-writer.cxx -ldl -o "$d/writer"
```

Review the printed pair digest and local `pair.json` against the build
receipts before setting `pin`. Staging verifies the archived source tree
and the exact delta to archive files. It cannot attest to the provenance
of an arbitrary prebuilt library. Preserve the pre-patch build record.
Only the VCL library may differ between staged trees. No build ID is
injected when the source archive lacks Git metadata.

```bash
# Requires the same private offscreen authorization as the release control.
python3 -B scripts/test/run-isolated-gui-tests.py --offscreen \
  --human-authorized-active-host --owned-base "$d/runs" --timeout 330 \
  --suite-name kit-pair -- /usr/bin/python3 -B \
  "$PWD/tests/engine-loop/check-kit-pair.py" "$d/pair" "$pin" "$d"
```

For a bootstrap-only assembly append `--entry-only`. This checks threaded
startup and destruction plus the first and last poll on two caller threads.
A stock return without a poll is expected negative evidence, never a Kit
success. If upstream fixes that path, review the patch for removal. The
default also requires actual Writer content and fresh-process reopen.
SVP loads the scrollbar resource when creating the view and can build an
info bar after the first dispatch. A successful bootstrap or load alone
does not exercise both paths. The document gate checks those resources
and the Writer, storage, RDF and signature service registrations before
starting a child. This is a minimum for these two fixtures only.
Keep these directories private and out of packages and published evidence.

Run both document commands again with fresh output roots and `--worker`
on the respective Python checker. Use a new launcher output directory
without replacing the original logs. This adds a dedicated Kit thread,
callback detachment before document close, Office destruction after
runLoop returns, and an observed join on the process main thread. The
default control deliberately exits after runLoop without touching Kit
again. Neither path exercises Qt event dispatch or the helper protocol.

## Isolated Modern helper

After the document gate, use the same reviewed pair and digest. Fetch
the experimental adapter commit `3faa1a8` if absent. The staging tool
extracts a fresh copy of `8aea681` below ignored `.local`, imports only
the pinned Kit ABI adapter and table compile guards, and applies the
[helper overlay](../../../tests/engine-loop/helper-overlay.patch) there.
The archive's old opt-in CMake option selects the header layout. The
overlay keeps the Modern unipoll path and binds the experiment to a
single manifest including the pair SHA. Never install these binaries.

```bash
set -eu
h=$(mktemp -d "$PWD/.local/helper-check.XXXXXXXX")
a="$h/stage"
t="$PWD/tests/engine-loop"
python3 -B "$t/stage-helper.py" "$d/pair" "$pin" "$a"
src="$a/src"
b="$a/build"
cmake -S "$src" -B "$b" -G Ninja -DLM_STOCK_LOK26=ON \
  -DCMAKE_BUILD_TYPE=Release '-DCMAKE_CXX_FLAGS_RELEASE=-O1 -DNDEBUG'
cmake --build "$b" -j2 --target writer-table-structure-tests \
  foundation-tests validation-tests classic-character-styles-ui-tests
cc=(g++ -std=c++20 -Wall -Wextra -Werror -O1 -DNDEBUG -fPIC \
    -DLM_STOCK_LOK26=1 -I"$src" -I"$src/engine/lok26")
"${cc[@]}" "$t/check-helper-pin.cxx" "$b/liblm_backend.a" \
  $(pkg-config --cflags --libs Qt6Core) -o "$a/check-helper-pin"
"$a/check-helper-pin" "$a/runtime"
"${cc[@]}" "$t/session-writer.cxx" "$b/liblm_backend.a" \
  $(pkg-config --cflags --libs Qt6Test Qt6Quick Qt6Network) -o "$b/roundtrip"
```

Compare `identity.json` with the reviewed input pair and set
`manifest_pin` to the printed manifest digest. Keep the tarball's empty
BuildId distinct from the base commit. Use the existing authorization
contract for the private offscreen command.

```bash
python3 -B scripts/test/run-isolated-gui-tests.py --offscreen \
  --human-authorized-active-host --owned-base "$h/runs" --timeout 300 \
  --suite-name engine-session -- /usr/bin/python3 -B \
  "$t/check-session-writer.py" "$a" "$manifest_pin"
```

The session test uses fresh generated inputs, submits Tab, paste and
save without pumping Qt in between and requires a close reply followed
by an acknowledged stop. Each reopen launches another client and helper.
Compare their ODF results with the direct Kit controls. Run the existing
table-insertion and Shared Core Smoke cases in isolation as separate
checks. Record the archive identities and binary hashes beside runner
reports, which otherwise identify only the enclosing checkout.

## Initial model access

Start with the reviewed M1-3 pair including Word filters. Preserve the
pair, helper and unchanged archive. Apply [0002](0002-kit-model-readonly.patch)
only to the disposable gbuild tree already carrying 0001. This exposes
the object shell check used by XStorable without enumerating desktop
components. The existing load flag stays separate. A false model flag
does not promise access to every view, selection or protected range.

```bash
set -eu
entry=desktop/source/lib/init.cxx
cmp "$upstream/$entry" "$candidate/$entry"
patch2="$PWD/engine/patches/26.8.3.1/0002-kit-model-readonly.patch"
patch -d "$candidate" -p1 --batch --forward --fuzz=0 < "$patch2"
make -C "$candidate" -f Makefile.gbuild -j3 Library_sofficeapp
sha256sum "$candidate/instdir/program/libsofficeapp.so"
```

Review the build record and set `office_sha` to that digest. The helper
stager verifies both upstream source deltas and builds on the immutable
pair. The only library replaced on top of 0001 is libsofficeapp.

```bash
a="$h/model"
python3 -B "$t/stage-helper.py" "$d/pair" "$pin" "$a" \
  --model-build "$upstream" "$candidate" "$office_sha"
```

Repeat the helper recipe starting at `src="$a/src"` with the new printed
manifest digest. Recreate the compiler arguments for **each** stage.
Build and run the following probe separately on both helpers with the
same owned offscreen authorization as above.

```bash
"${cc[@]}" "$t/model-open.cxx" "$b/liblm_backend.a" \
  $(pkg-config --cflags --libs Qt6Test Qt6Quick Qt6Network) -o "$b/model-open"
python3 -B scripts/test/run-isolated-gui-tests.py --offscreen \
  --human-authorized-active-host --owned-base "$h/runs" --timeout 300 \
  --suite-name engine-model-open -- /usr/bin/python3 -B \
  "$t/check-model-open.py" "$a" "$manifest_pin"
```

Run as an unprivileged user. Check the first-ready registry results on
locked, writable, locked and new documents, then the four copies and four
fresh exports. Preserve the failure on the earlier package even when its
XML is correct. The copied worker vetoes edits for the open epoch if
either native flag is true. Live unlock is outside this contract.
For rollback, use the saved M1-3 pair and its own matching helper.
Reverse 0002 with `patch -d "$candidate" -p1 -R --batch --fuzz=0 < "$patch2"`
and compare the source to the original before rebuilding. Never reuse a
manifest across variants.

### Crash recovery control (Linux only)

Stage another fresh directory with the **same** model build command plus
`--restart-profile`. Compare the two runtime directories byte for byte.
The extra [client overlay](../../../tests/engine-loop/owned-profile.patch)
only changes the copied LibreOfficeEngine. The runtime pin stays identical,
so also compare `profileOverlay` in identity.json and record client hashes.
Rebuild the previous targets, probes and `session-lifecycle-tests` there,
including the normal model-open probe without a fault.

```bash
"${cc[@]}" "$t/model-restart.cxx" "$b/liblm_backend.a" \
  $(pkg-config --cflags --libs Qt6Test Qt6Quick Qt6Network) -o "$b/model-restart"
python3 -B scripts/test/run-isolated-gui-tests.py --offscreen \
  --human-authorized-active-host --owned-base "$h/runs" --timeout 300 \
  --suite-name engine-model-restart -- /usr/bin/python3 -B \
  "$t/check-model-open.py" "$a" "$manifest_pin" --restart
```

Requires Linux pidfd support. Interrupt only the probe's own live helper.
The original session owns the installation URL, never the contents of
a dead child's configuration. Only on confirmed abnormal exit, retire
the installation inside the unique temporary root before creating an
empty replacement. Never transfer the URL to a second session or remove
a document lock. Writer itself decides whether a lock is stale. Verify
denial in a separate session, EditDoc, fresh configuration, one paste,
history, Save a Copy, clean shutdown, original hash and independent
reopen. Discard this build to roll back the client change independently.

### 0003 — Writer count snapshot

After 0001 and 0002, keep the model stage as the immutable control.
Use a fresh candidate output. No application changes or deployment.
`.uno:WriterWordCount` is a new Kit **query**, never a dispatch.
Only accept a matching active view and all required numeric groups.
The operation walks Writer text nodes on demand. Do not poll it.

```bash
patch3="$PWD/engine/patches/26.8.3.1/0003-writer-count-snapshot.patch"
patch -d "$candidate" -p1 --batch --fuzz=0 < "$patch3"
make -C "$candidate" -f Makefile.gbuild -j2 Library_sw
sha256sum "$candidate/instdir/program/libswlo.so"
```

Set `sw_sha` to the reviewed digest. Use the same model library and
restart-profile setting as the control. Set `count_pin` to the new
printed digest after comparing manifests.

```bash
c="$h/count"
python3 -B "$t/stage-helper.py" "$d/pair" "$pin" "$c" \
  --model-build "$upstream" "$candidate" "$office_sha" --restart-profile \
  --count-library "$sw_sha"
g++ -std=c++20 -O1 -Wall -Wextra -Werror -fPIC -pthread \
  -I"$c/src/engine/lok26" "$t/kit-count.cxx" \
  $(pkg-config --cflags --libs Qt6Core) -ldl -o "$c/probe"
python3 -B "$t/check-kit-count.py" "$a" "$manifest_pin" \
  "$c" "$count_pin" "$c/probe" "$c/results"
```

This is a direct Kit SVP probe with Qt Core JSON only. Each process
gets a separate temporary home, profile and disabled session bus.
Compare the independent reload, the partial selection, two open
documents, locked selection and XML before and after Undo. Keep all
evidence if the final receipt assertion fails. The 0003-only differential
exposes a false Undo result even when the exported text is correct.
Never repeat a mutation on this signal. To roll back, use the old
stage or reverse 0003 with `patch -d "$candidate" -p1 -R --batch --fuzz=0 < "$patch3"`,
verify the original source digest and rebuild Library_sw.

### 0004 — single-step Writer history result

Use the 0003 stage and its probe as the control. The history probe must
observe a negative result for empty Undo and Redo and for read-only Undo.
An actual single step must return success and agree with native depths,
text statistics, exported XML and the independent reload. The control
exits nonzero after preserving those observations. Never retry the step.

```bash
python3 -B "$t/check-kit-history.py" "$c" "$count_pin" "$c/probe" "$c/history"
```

Only in the disposable Core build, after verifying the five original
digests in `stage-kit-pair.py`, apply the patch and record the new library
digest as `history_sha`. Review the resulting manifest and use its digest
as `history_pin`. The existing probe binary is shared across both stages.

```bash
patch4="$PWD/engine/patches/26.8.3.1/0004-writer-history-result.patch"
patch -d "$candidate" -p1 --batch --forward --fuzz=0 < "$patch4"
make -C "$candidate" -f Makefile.gbuild -j2 Library_sw
sha256sum "$candidate/instdir/program/libswlo.so"
result="$h/history"
python3 -B "$t/stage-helper.py" "$d/pair" "$pin" "$result" \
  --model-build "$upstream" "$candidate" "$office_sha" --restart-profile \
  --count-library "$history_sha" --history-result
python3 -B "$t/check-kit-history.py" "$result" "$history_pin" "$c/probe" "$result/history"
python3 -B "$t/check-kit-count.py" "$a" "$manifest_pin" \
  "$result" "$history_pin" "$c/probe" "$result/count"
```

This only forwards the native result for ordinary Kit Writer single
steps. It does not define multi-action, conflict, repair, offset, stale
catalogue or general input completion semantics. To roll back, use the
previous stage, or reverse 0004 with
`patch -d "$candidate" -p1 -R --batch --fuzz=0 < "$patch4"`, compare all
five files to the pristine sources and rebuild Library_sw.

Also build the matching Modern helper and roundtrip binary as above.
Run the private `engine-session` command separately with
`"$t/check-session-writer.py" "$result" "$history_pin" --history` as its
payload. This exercises the typed history list in a generated table,
then physical Tab, immediate paste, save and an independent reopen.
The ordinary command without this option still requires both original
fixtures. **Keep the failure on 0004**. Correct single-step receipts
do not prevent a selection from spanning both cells.

### 0005 — keyboard cell travel with a selected text range

Keep 0004 as the failing control. In the disposable build, verify the
original `edtwin.cxx` digest in `SELECTED_TAB`, then apply 0005. Only
Writer Kit keyboard NextCell / PrevCell handles the ordinary single-cell
text selection here. Existing table, multiple and special selections
keep the old path. A failed move restores the original mark. The marked
last cell must not append a row.

```bash
patch5="$PWD/engine/patches/26.8.3.1/0005-writer-selected-tab.patch"
patch -d "$candidate" -p1 --batch --forward --fuzz=0 < "$patch5"
make -C "$candidate" -f Makefile.gbuild -j2 Library_sw
sha256sum "$candidate/instdir/program/libswlo.so"
```

Use that digest as `selection_sha`. Inspect the staged manifest before
setting `selection_pin` to its printed hash. Run the same binary against
the control and the candidate with distinct fresh output directories.

```bash
nav="$h/navigation"
python3 -B "$t/stage-helper.py" "$d/pair" "$pin" "$nav" \
  --model-build "$upstream" "$candidate" "$office_sha" --restart-profile \
  --count-library "$selection_sha" --history-result --selected-tab
g++ -std=c++20 -O1 -Wall -Wextra -Werror -pthread -fPIC \
  -I"$nav/src/engine/lok26" "$t/kit-writer.cxx" -ldl -o "$nav/kit"
python3 -B "$t/check-kit-selection.py" "$result" "$history_pin" "$nav/kit" "$nav/control"
python3 -B "$t/check-kit-selection.py" "$nav" "$selection_pin" "$nav/kit" "$nav/results"
```

The control assertion fails after preserving the exported documents.
Check both directions, first/last boundaries and two selected paragraphs
in one cell. Rebuild the pinned Modern client and run both private
`check-session-writer.py` variants above. To roll back, use H, or reverse
0005 with `patch -d "$candidate" -p1 -R --batch --fuzz=0 < "$patch5"`,
compare `sw/source/uibase/docvw/edtwin.cxx` with the pristine file and
rebuild Library_sw. No production or desktop deployment.

### 0006 — preserve a saved typing group

Verify all three original digests in `SAVEPOINT` before applying 0006
to a disposable copy of 0005. Writer Kit must not extend the top insert
when that action represents the last owned save. Keep ordinary typing
coalescence, read-only access to the last action and nested list actions
unchanged. This does not cover overwrite, deletion or collaborative edits.

```bash
patch6="$PWD/engine/patches/26.8.3.1/0006-writer-typing-savepoint.patch"
patch -d "$candidate" -p1 --batch --forward --fuzz=0 < "$patch6"
make -C "$candidate" -f Makefile.gbuild -j2 Library_sw
sha256sum "$candidate/instdir/program/libswlo.so"
```

Set `typing_sha` to the reviewed library digest and `typing_pin` to the
reviewed manifest hash printed by the staging command. Use fresh roots.

```bash
typing="$h/typing"
python3 -B "$t/stage-helper.py" "$d/pair" "$pin" "$typing" \
  --model-build "$upstream" "$candidate" "$office_sha" --restart-profile \
  --count-library "$typing_sha" --history-result --selected-tab --typing-savepoint
g++ -std=c++20 -O1 -fPIC -pthread -Wall -Wextra -Werror \
  -I"$typing/src/engine/lok26" "$t/kit-savepoint.cxx" \
  $(pkg-config --cflags --libs Qt6Core) -ldl -o "$typing/probe"
python3 -B "$t/check-kit-savepoint.py" "$nav" "$selection_pin" "$typing/probe" "$typing/control"
python3 -B "$t/check-kit-savepoint.py" "$typing" "$typing_pin" "$typing/probe" "$typing/results"
```

Run the control separately. Expect exit 1 for key and group on 0005.
The same probe on 0006 must preserve the owned savepoint and the
non-owning copy control. Inspect all four cells after save, Undo and
Redo, including each independent reopen. Rebuild both pinned Modern
clients with the current roundtrip source and use the private offscreen
launcher above with `"$t/check-session-writer.py" "$typing" "$typing_pin" --typing`.
The frontend may still protect close after Undo. To roll back, use 0005
or reverse with `patch -d "$candidate" -p1 -R --batch --fuzz=0 < "$patch6"`,
compare the three original files and rebuild Library_sw.

### Modern input boundary for history lists

Use the same Kit binary as 0006. Only the disposable Modern client and
helper change. Preserve the previous helper and rebuild its roundtrip
driver against its matching backend with the current probe source.

```bash
menu="$h/menu"
python3 -B "$t/stage-helper.py" "$d/pair" "$pin" "$menu" \
  --model-build "$upstream" "$candidate" "$office_sha" --restart-profile \
  --count-library "$typing_sha" --history-result --selected-tab \
  --typing-savepoint --history-input
```

Check the new manifest pin, then build the isolated client and worker
together as above, including `history-invariant-tests`. Run the private
offscreen launcher with the following payloads in separate evidence
roots. Do not run the programs on the host desktop.

```bash
# Negative control. Both exports and their reopens must be retained on failure.
"$t/check-session-writer.py" "$typing" "$typing_pin" --menu
"$t/check-session-writer.py" "$menu" "$menu_pin" --menu
"$menu/build/history-invariant-tests" lateHistoryAfterNewerInput undoRedoHistoryCatalogueGuards
```

Paste a, capture the menu, dispatch b by key or paste and choose the old
entry without a client event-loop turn. Require rejection, a usable new
list, Undo to a and Redo to ab, then verify all cells in the saved ODT
and a fresh reopen. The synthetic late delivery case exercises matching
labels and overlapping inputs separately. Only the single-owner path
may use this association. The value describes when the list was read,
not whether a change succeeded. This overlay never clears dirty, never
orders arbitrary commands, and does not apply to threaded Kit. Roll
back by selecting the matching 0006-only client, worker and runtime.

For a real toolbar check, apply only the test slot overlay to the
disposable menu source. The same live Writer QML, menus and input
handlers run at both scale factors.

```bash
patch -d "$menu/src" -p1 --batch --forward --fuzz=0 < "$t/history-menu-ui.patch"
cmake --build "$menu/build" -j2 --target classic-shell-chrome-ui-tests
```

Use the same authorized offscreen launcher with
`"$menu/build/classic-shell-chrome-ui-tests" selectedHistoryAfterInput`
as payload, setting `QT_SCALE_FACTOR` and `LM_EXPECTED_DPR` to 1 then 2
in separate runs. Only the owned window is captured. The test supplies
the intervening paste through the session. It exercises the actual
dropdown, enabled state, accessible name, mouse, keyboard and document
focus. This is an integration test, not a source-blind UX review.

### Word Count on the pinned single-owner client

Use the same six patches and the same two libraries as the history
client. Stage the consumer in a new directory. The adapter takes the
English labels from Writer's pinned `wordcount.ui`. A document containing
annotations also needs Writer's `annotation.ui` at load time. Both inputs
are digest-checked. The prior pair remains the negative control.

```bash
counts="$h/word-count"
python3 -B "$t/stage-helper.py" "$d/pair" "$pin" "$counts" \
  --model-build "$upstream" "$candidate" "$office_sha" --restart-profile \
  --count-library "$typing_sha" --history-result --selected-tab \
  --typing-savepoint --history-input --count-consumer
g++ -std=c++20 -fPIC -Wall -Wextra -Werror \
  -I"$counts/src/engine/lok26" -I"$counts/src/engine" -I"$t" \
  "$t/check-count-consumer.cxx" $(pkg-config --cflags --libs Qt6Core) \
  -o "$counts/check-count"
"$counts/check-count"
```

Configure the isolated client as above. Build `lm-lok-worker`,
`session-lifecycle-tests` and `classic-export-metadata-ui-tests`. Bind
the launcher to this staged manifest and the controlled fixture directory.
Run these payloads under separate owned offscreen sessions, the second
at both DPRs. The annotation case uses both generated navigation fixtures,
each with three comments including one resolved range.

```text
session-lifecycle-tests kitCountIncludesResolvedAnnotations wordCountRequestIsReadOnlyContextBoundAndSingleFlight liveWordCountSchemaAndSessionRejectStaleUpdates wordCountMutationReceiptQuarantinesAndLateSuccessIsIgnored wordCountHelperExitClearsPendingAndReopenRestoresFeature
classic-export-metadata-ui-tests classicWordCountWorkflow classicLiveWordCountFollowsEditingAndReopen
```

This slice assumes the controlled en-US profile with standardized pages
off. A notification can invalidate the displayed snapshot. Only a fresh
Writer query for the same live view can supply its replacement. Do not
use count changes as edit receipts. Roll back by selecting the previous
matched history client, runtime and worker together.

### 0007 — child offsets in tiled annotation painting

Preserve the six-patch count stage as a control. On the separate
experimental gbuild tree, apply the single VCL change and record the
digest of the rebuilt library. Keep the upstream tree untouched.

```bash
p7="$PWD/engine/patches/26.8.3.1/0007-kit-tiled-annotation-units.patch"
patch -d "$candidate" -p1 --batch --forward --fuzz=0 < "$p7"
make -C "$candidate" -f Makefile.gbuild -j2 Library_vcl
vcl_sha=$(sha256sum "$candidate/instdir/program/libvcllo.so" | cut -d' ' -f1)
tiles="$h/annotation-tiles"
python3 -B "$t/stage-helper.py" "$d/pair" "$pin" "$tiles" \
  --model-build "$upstream" "$candidate" "$office_sha" --restart-profile \
  --count-library "$typing_sha" --history-result --selected-tab \
  --typing-savepoint --history-input --count-consumer --annotation-vcl "$vcl_sha"
```

Compare runtime inventory against the count control. Only
`program/libvcllo.so` may differ besides the manifest. Build the
corresponding worker, `writer-review-tests`, `classic-review-ui-tests`
and `rendering-invalidation-tests` with the matching manifest pin.
Keep the existing review contract and fault cases, including the ODT
oracle, and exercise navigation, mouse and keyboard in the private
offscreen launcher. For each pair and DPR run the UI payload
`classic-review-ui-tests classicNavigatorCommentWorkflow classicCommentWorkflow`.
Pass the resulting owned design evidence directory to the geometry
check (Python with Pillow).

```bash
python3 -B "$t/check-annotation-tiles.py" "$design" "$dpr"
```

This fixture checks separation of text within the first author's
coloured annotation, independently of the exact page position. Inspect
the actual PNGs for glyphs, metadata and anchor lines. Retain the
control's failures. Roll back with the previous matched runtime and
helper. To rebuild the previous library, reverse only 0007 with
`patch -d "$candidate" -p1 -R --batch --fuzz=0 < "$p7"`, compare
`vcl/source/app/salvtables.cxx` against pristine, then rebuild VCL.

### 0008 — live Writer description fields

Apply on the independent 0007 work tree (including 0003). File > Properties
needs the open model even with unsaved changes. The file-extraction API
cannot provide it. The Writer test in `sw/qa/uibase/shells/shells.cxx`
calls an internal method. Kit filters that method in
`desktop/source/lib/init.cxx` before it reaches Writer. Forward a dedicated
four-field query only. Do not enable unrestricted structure export.

```bash
p8="$PWD/engine/patches/26.8.3.1/0008-writer-properties-snapshot.patch"
patch -d "$candidate" -p1 --batch --forward --fuzz=0 < "$p8"
make -C "$candidate" -f Makefile.gbuild -j2 Library_sw
properties_sha=$(sha256sum "$candidate/instdir/program/libswlo.so" | cut -d' ' -f1)
props="$h/description"
python3 -B "$t/stage-helper.py" "$d/pair" "$pin" "$props" \
  --model-build "$upstream" "$candidate" "$office_sha" --restart-profile \
  --count-library "$properties_sha" --history-result --selected-tab \
  --typing-savepoint --history-input --count-consumer --annotation-vcl "$vcl_sha" --properties
g++ -std=c++20 -O1 -Wall -Wextra -Werror -fPIC \
  -I"$props/src" -I"$props/src/engine/lok26" "$t/check-properties-consumer.cxx" \
  $(pkg-config --cflags --libs Qt6Core) -o "$props/check-fields"
"$props/check-fields"
```

Compare the runtime inventory with 0007. Only the Writer library and
manifest may change. Build the staged worker with its own generated pin.
In the private offscreen launcher use the existing controlled fixtures
and these payloads (run the UI once per DPR, 1 then 2).

```text
writer-structure-links-toc-contract-tests documentPropertiesWorkflow
writer-structure-links-toc-fault-tests documentPropertiesCrashRecovery
session-lifecycle-tests documentPropertiesRequestIsContextBoundAndSingleFlight
classic-export-metadata-ui-tests classicDocumentPropertiesWorkflow
```

Also run the non-GUI protocol schema case
`documentPropertiesProtocolSchemaValidation`. Require the contract's
independent metadata XML check and readonly reopening. A before/after
history change or mismatched postcondition cannot confirm an edit.
Only use the synchronous transform in this pinned single-owner loop.
Never replay the write from its boolean command result. To roll back,
restore the previous matching pair or reverse only 0008 with
`patch -d "$candidate" -p1 -R --batch --fuzz=0 < "$p8"`, verify
`sw/source/uibase/uno/loktxdoc.cxx` matches 0003 and rebuild Library_sw.

### Writer export components after 0008

No additional Core patch. Starting from the verified properties build,
build the two official filter targets and the Forms service required by
Writer HTML, then pin the eight new files as a set.
Use the same archive, configuration and headless build. The paths below
describe the Linux subset with system libepubgen and a bundled libwpg.
Do not substitute libraries from a desktop installation.

```bash
make -C "$candidate" -f Makefile.gbuild -j2 Library_pdffilter Library_wpftwriter Library_frm
export_sha=$(python3 -B - "$candidate" <<'PY'
from pathlib import Path
from hashlib import sha256
import json, sys
base = Path(sys.argv[1])
paths = [
    'instdir/program/libpdffilterlo.so',
    'instdir/program/libwpftwriterlo.so',
    'instdir/program/libwriterperfectlo.so',
    'instdir/program/libwpg-0.3-lo.so.3',
    'instdir/program/libfrmlo.so',
    'workdir/ComponentTarget/filter/source/pdf/pdffilter.component',
    'workdir/ComponentTarget/writerperfect/source/writer/wpftwriter.component',
    'workdir/ComponentTarget/forms/util/frm.component',
]
files = {name: sha256((base / name).read_bytes()).hexdigest() for name in paths}
print(sha256(json.dumps(files, sort_keys=True).encode()).hexdigest())
PY
)
exports="$h/writer-exports"
python3 -B "$t/stage-helper.py" "$d/pair" "$pin" "$exports" \
  --model-build "$upstream" "$candidate" "$office_sha" --restart-profile \
  --count-library "$properties_sha" --history-result --selected-tab \
  --typing-savepoint --history-input --count-consumer --annotation-vcl "$vcl_sha" \
  --properties --writer-exports "$export_sha"
```

Before running, compare the new inventory with the properties package.
Require exactly five added libraries and a rebuilt office component
registry. Keep the control registry unchanged. The upstream component
packer must retain the original entries and add only pdffilter, frm and
wpftwriter. The latter also registers import services. This does not
qualify those formats or their distribution dependencies. Use the worker
compiled with the new manifest pin. Only this stage picks up the editor
and expanded metadata test from `5e4dbc2`. Check the UI and its test
sources against that commit independently of the older Modern base.

Use the private launcher and generated fixtures for the PDF contract,
EPUB and HTML identity/history, bypass cases, separate timeout/crash cases,
the Classic export/metadata group and PDF page and fault cases. Inspect
the exported contents. File existence alone is insufficient. Roll back
by selecting the complete 0008 pair. Never combine helpers and runtimes.

### 0013 — Writer character selection state

Apply after the complete 0012 Writer stage. The existing Character dialog obtains its
initial values from `SwWrtShell::GetCurAttr`, but the 26.8 Kit build has no usable JSDialog
transport for that native dialog. Patch 0013 exposes only a read-only, current-view checked
snapshot through `.uno:WriterCharacterState`. It does not open a dialog, dispatch a Writer
mutation or add a generic item-set bridge.

```bash
p13="$PWD/engine/patches/26.8.3.1/0013-writer-character-state.patch"
patch -d "$candidate" -p1 --batch --forward --fuzz=0 < "$p13"
make -C "$candidate" -f Makefile.gbuild -j2 Library_sw
character_sha=$(sha256sum "$candidate/instdir/program/libswlo.so" | cut -d' ' -f1)
```

Run `stage-helper.py` with the complete 0012 options plus `--character-state`. If a system
XML-security SONAME update makes the old staged `libxsec_xmlsec.so` unloadable, rebuild only
that same-source gbuild target and pass its exact digest with `--xmlsec-library`. The stage
records the replacement's `DT_NEEDED` list and permits it only with this bounded stage; it
must never copy an arbitrary host binary or alter the earlier immutable runtime.

Compile `tests/engine-loop/kit-character-state.cxx` with `-Wall -Wextra -Werror` against the
matching public headers. Run `check-character-state.py` inside the private offscreen launcher.
Require exact uniform values, all four mixed values after Select All, readonly readability,
an empty result from a no-longer-current document, zero history and unchanged SHA for both
generated ODT files. Query success is not permission to mutate character formatting.

The verified identities and results are in
[the M1-25 runtime contract](../../../docs/runtime-contract.md#m1-25-writer-character-selection-snapshot).
Roll back by reversing only 0013 with zero fuzz, rebuilding `Library_sw`, omitting
`--character-state` and selecting the complete 0012 stage. The shared gbuild tree must be
returned to its recorded 0012 source and binary identity after evidence capture.

### 0014 — script-aware Writer character state and typed consumer

Apply 0014 after 0013. It replaces only the four-field reader inside the existing bounded
query. `SwBaseShell::GetTextFontCtrlState` is Writer's own Formatting-toolbar state method;
it resolves the active Latin/CJK/CTL slots and preserves invalid items for a mixed selection.
Do not substitute `SfxBindings::QueryState`: the controlled negative probe showed that its
dispatcher path collapsed mixed state to disabled.

```bash
p14="$PWD/engine/patches/26.8.3.1/0014-writer-script-character-state.patch"
test "$(sha256sum "$p14" | cut -d' ' -f1)" = \
  c1cc22bf1015695728fe42344911f17199c257db5752477da6f7dbe26fd943f4
patch -d "$candidate" -p1 --batch --forward --fuzz=0 < "$p14"
make -C "$candidate" -f Makefile.gbuild -j2 Library_sw
test "$(sha256sum "$candidate/instdir/program/libswlo.so" | cut -d' ' -f1)" = \
  4d6eaa97aca5b8e70942813780205f4766ef3df1c1a222c19cf17024ae4c3f64
```

Stage the complete reviewed pair with `--character-state --script-character-state
--character-consumer`. The last option admits only `KitCharacterState.h` (`b635719c…`) and
`character-consumer.patch` (`e07b4a3a…`); the latter must apply with zero fuzz. The clean
stage-10 manifest is `818102af…`. Update the experimental client's generated `KitPairPin.h`
to that full digest, build only against the matching runtime, and never mix a prior helper or
manifest into this stage.

The direct probe must cover a Latin caret, a CJK caret, Select All mixed state, readonly state,
an inactive document, unchanged files and unchanged Undo/Redo. The Modern feature gate must
cover typed-schema rejection, epoch/context/ticket mismatch, timeout, helper loss/restart,
readonly publication, mixed indeterminate state and one real Classic mouse formatting/focus
path. The verified details and preserved negative evidence are in the
[M1-26 runtime contract](../../../docs/runtime-contract.md#m1-26-script-aware-typed-character-state-consumer).

Rollback by selecting the 0013 stage, omitting all three M1-26 staging options and rebuilding
the experimental client with the 0013 manifest pin. This does not restore Character JSDialog
on 26.8 and does not promote the candidate runtime.

### M2-1 — manifest-bound Engine capability admission

The M1-27 Character transaction remains an experimental additive tail API. A matching C++
layout and nominal LibreOffice version are not sufficient admission evidence. Stage the complete
reviewed M1-27 runtime from a clean official 26.8.3.1 source archive and add
`--engine-contract`. The stager then emits contract `org.libreoffice-modern.engine` version
`0.1`, ABI `lok26-unstable-tail-v1`, and the exact `writer.character-state` and
`writer.character-format-transaction` capabilities into the already pinned runtime manifest.
It also generates compile-time pins for the contract identity and the reviewed patch, source and
header digests. The reviewed binary-pair tree identity remains separate from the reproducible
official source-tar tree identity; neither check may be weakened to make a used build tree pass.

`engine-contract.patch` adds the bounded validator to the staged Modern client and
`engine-contract-admission.patch` invokes it from `RuntimeManifest::verify()` before runtime
hash admission and before `lok_init_2`. It cross-checks the two capability records against the
manifest file/header inventory and the generated pins. This is a loader admission contract, not
a second IPC protocol, a generic capability bag, a new Writer feature or a production promotion.

Compile `tests/engine-loop/check-engine-contract.cxx` against the staged `lm_backend` and run it
with the exact runtime followed by older partial/full M1 runtime roots. The checker never loads
LibreOfficeKit. It requires the exact runtime to pass and rejects missing or foreign contract
identity, duplicate/missing capabilities, wrong state/transaction source or patch, wrong header,
each of the four bound runtime libraries, mutated header inventory, prior manifest pins and a
foreign Kit ABI. The clean ignored `stage-03` evidence has manifest SHA-256
`9ff880684b746d316d65fcb0ba388e5aba1eaa32dbab65bb276b77c7d7f64d48` and identity SHA-256
`4dc9c1e313e7d0f88c3173f014d6f6f0f923a02b05f4eb3546dc0aa3c7d97bac`.

Rollback by omitting `--engine-contract` and building the matching prior client/runtime pair.
That rollback also removes admission to the additive 0013..0015 tail; it must not leave the tail
call sites enabled against a nominally compatible stock or partially patched runtime.

### 0017 — transaction-local Writer history receipt

Apply 0017 only after the reviewed 0016 stage. It does not add another Kit entry or a generic
transaction framework. The existing `applyWriterCharacterFormat` call now snapshots Writer's
Undo/Redo counts before and after its bounded mutation while the same Core call still owns the
Solar mutex, and emits those four counts in schema-2 JSON. `applied` must describe exactly one
new Undo action and a cleared Redo stack; `unchanged` and `readonly` must preserve both counts.

```bash
p17="$PWD/engine/patches/26.8.3.1/0017-writer-character-history-receipt.patch"
test "$(sha256sum "$p17" | cut -d' ' -f1)" = \
  9c8e06c18365d8c013d4b42037d0f0bcd999165533aa8cce23ff02e44427c876
patch -d "$candidate" -p1 --batch --forward --fuzz=0 < "$p17"
make -C "$candidate" -f Makefile.gbuild -j3 Library_sw
test "$(sha256sum "$candidate/instdir/program/libswlo.so" | cut -d' ' -f1)" = \
  ed6292e33f4822b9f88825331729d975b142baee64070cb4f5c2c34fa631d9f2
```

Stage the complete 0016 pair with `--character-history-receipt`. The stager upgrades only
`writer.character-format-transaction` to capability version 2 and binds the exact 0017 patch,
final Writer source and rebuilt Writer library into the existing manifest. The Modern worker
continues to guard document identity, epoch, text context, caret, selection, readback, readonly
and helper lifecycle, but no longer reconstructs this transaction's commit from separate
post-boundary history queries.

The direct transaction oracle must prove first apply, repeat no-op, Undo, Redo, readonly and
save/reopen against generated ODT input. Admission must reject the version-1 stage and every
altered receipt/source/header/library binding before loading Kit. Malformed or impossible history
counts must fail closed. A count receipt is not a completion contract for physical keys, generic
UNO dispatch or unrelated Writer operations.

Rollback by reversing only 0017 with zero fuzz, rebuilding `Library_sw`, omitting
`--character-history-receipt`, and selecting the complete manifest-bound 0016 stage. Do not mix
the schema-2 client with a schema-1 runtime, and do not use a timing delay or a separately sampled
Undo count as a substitute.

### 0019 — identity-correlated current Writer field update

Apply 0019 only after the reviewed 0018 current-field identity stage. It adds one unstable-tail
semantic operation for the existing Writer **Update Selected Field** workflow. The call accepts the
document-lifetime opaque identity published by 0018 and revalidates that identity under the same
Solar mutex that performs the update. Its schema-1 receipt reports the native outcome, target
identity before/after, expansion change, Undo/Redo counts and modified state.

The first bounded implementation supports Writer reference fields only. A reference refresh is
derived display state: creating a conventional replace-field Undo action for a copy of the same
field neither recalculates the reference nor survives Writer's automatic reference refresh. The
localized `DocumentFieldsManager` branch therefore recalculates a selected reference directly and
requires the existing Undo and Redo counts to remain unchanged. Undo/Redo continues to own the
underlying referenced-content edit; after Redo the caller must explicitly refresh the derived
reference again. Other field types fail closed as `unsupported-type` until their own semantic and
history contracts are proven.

The direct oracle uses a generated ODT with two distinct bookmark references. It proves invalid,
foreign, absent, different-target and readonly refusal; exact first-target update; immediate paint
change; no history pollution; Undo/Redo of the source edit; explicit post-Redo refresh; and saved
ODT content. It runs with `svp`, a private profile and XDG/HOME roots, and a disabled session-bus
address. No fixed delay, raw `.uno:UpdateSelectedField`, displayed-text identity or generic UNO
completion heuristic participates in the contract.

Rollback by reversing only 0019 with zero fuzz and rebuilding `Library_sw`, `Library_sofficeapp`
and `Library_vcl`. A Modern consumer must not call this tail unless its manifest admits the exact
0019 patch, source/header digests and rebuilt libraries; the existing raw command rejection remains
in force until that typed consumer and original Classic entry are validated.

### 0020 — authoritative Writer visible-page geometry

Apply 0020 only after the reviewed 0019 stage. It adds the read-only unstable-tail
`getWriterVisiblePageGeometry` query for the active Kit view. Under one Solar mutex the Writer
implementation returns the exact LOK visible rectangle, total physical-page count, ordered
intersecting page numbers with full page bounds and intersections, and the official localized
page-status text produced by `SwView::StateStatusLine`. No Writer frame or VCL object identity
crosses the Kit boundary. Desktop VCL status behavior is unchanged; only an active LOK view uses
its LOK visible area for the status calculation.

```bash
p20="$PWD/engine/patches/26.8.3.1/0020-writer-visible-page-geometry.patch"
test "$(sha256sum "$p20" | cut -d' ' -f1)" = \
  01f9c8a1d9a2496194cc962175d1ef875dcdb574f059142acb008b8825b5c2c9
patch -d "$candidate" -p1 --batch --forward --fuzz=0 < "$p20"
make -C "$candidate" -f Makefile.gbuild -j3 Library_sw Library_sofficeapp Library_vcl
```

Stage the complete 0019 pair with `--visible-page-geometry`. The stager upgrades the experimental
ABI to `lok26-unstable-tail-v5`, publishes capability `writer.visible-page-geometry` version 1,
and binds the exact patch, final Writer/VCL/Kit source, reader header and rebuilt libraries into
the existing manifest. The reviewed clean stage has manifest SHA-256
`ff17de64dee43d44778bd7918433e062d834549664cde7a6200920a1266bf5dd` and staged identity
`eec26dd48da2729dc8fe6d657c24342302e93f4885b6ec8421f80410e307780f`.

LibreOffice Core exposes no reusable layout-generation counter on this path. The Modern consumer
must therefore correlate the result with the current document epoch, a monotonic viewport request
generation and an exact echo of the requested visible rectangle. It must validate ordered page
numbers, document-contained page bounds and exact visible intersections, and reject stale,
cross-document, malformed, helper-loss or restart results. It must not invent a Core generation,
wait for an unrelated callback, or infer a page number from QML pixels.

The direct oracle must cover first, middle, partial/boundary and last-page viewports, readonly,
unchanged Undo/Redo and unchanged source files. The product consumer must cover stale rectangle,
document switch, helper disconnect/restart and a real Classic status surface. Roll back by
reversing only 0020 with zero fuzz, rebuilding the three libraries, omitting
`--visible-page-geometry`, and selecting the complete manifest-bound 0019 stage. This rollback
restores the previous callback-owned page status and does not promote the experimental runtime.

### 0021 — visible-page print bounds for ruler correlation

Apply 0021 only after 0020. The first M7-2 diagnostic preserved a real split: after scrolling to
physical page 4, the authoritative visible-page snapshot reported page 4 while the independently
timed `LOK_CALLBACK_VERTICAL_RULER_UPDATE` payload still described page 1. The callback cannot be
used as the page-identity or page-extent authority. It remains useful for the official ruler unit,
but page-specific margin placement also needs the visible page's print area from the same layout
snapshot as its full page bounds.

0021 upgrades only the existing `writer.visible-page-geometry` JSON schema from 1 to 2 and adds an
absolute `printBounds` rectangle to each intersecting page. It obtains the existing Writer page
frame print area under the same Solar mutex and does not expose a frame pointer, add a second query,
mutate the document or change the unstable-tail function-table layout:

```bash
p21="$PWD/engine/patches/26.8.3.1/0021-writer-visible-page-print-bounds.patch"
test "$(sha256sum "$p21" | cut -d' ' -f1)" = \
  b208712b6edb44620911b90d9955485b236897911bbc9fd0446d6958cd7f0585
patch -d "$candidate" -p1 --batch --forward --fuzz=0 < "$p21"
make -C "$candidate" -f Makefile.gbuild -j3 Library_sw
```

The staged contract keeps ABI `lok26-unstable-tail-v5` and raises capability
`writer.visible-page-geometry` to version 2. The typed consumer validates each print rectangle as a
positive rectangle contained by its page. It projects page offset/height and printable top/bottom
from the first authoritative visible page; only the native ruler `unit` remains callback-owned.
Malformed, stale, cross-document, helper-loss and restart results continue to fail closed. No fixed
delay or unrelated callback transition participates in the correlation.

The reviewed stage has manifest SHA-256
`a1ad82e16506d4375dc1996fa183472c74054080cb8a517574ad4a1d85a4784d` and identity SHA-256
`20b966fced3ff4d049be9b36ac9f885265a92060c108825ff4393b5f00f335ff`. Its direct oracle covers
first/middle/boundary/last and writable/read-only access with unchanged history and input; the
product contract covers stale state, document switch, helper restart and the real Classic ruler.
Roll back by reversing 0021 with zero fuzz, rebuilding `Library_sw`, restoring capability version 1
and selecting the complete manifest-bound 0020 stage. Production Promotion remains Human-gated.
