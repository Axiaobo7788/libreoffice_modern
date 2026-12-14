# Linux Kit entry experiment

Isolated M1-2 candidate only. The application build, runtime manifest and
stock reproducer do not consume this directory. Use the official
`libreoffice-26.8.3.1` core archive, commit
`861effc5289d539f15c4c18d1ba8579ffd78728b`, archive SHA-256
`83006a81376988d04a73eaa4dcf44f6f12774a81fd763726406a831905a9de28`.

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
