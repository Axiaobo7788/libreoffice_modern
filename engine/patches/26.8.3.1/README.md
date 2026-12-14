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
