"""Compile the pinned early-entry branch with a counting SalInstance double.

This fast policy check does not load VCL or replace either runtime probe.
It operates on a disposable copy, never the supplied source tree.
"""
import hashlib
from pathlib import Path
import subprocess
import sys
import tempfile


BASE = "861effc5289d539f15c4c18d1ba8579ffd78728b"
VCL = Path("vcl/source/app/svmain.cxx")
PIN = "ea00ecf8eb557dd47d30ed643cb025d3047903f0a06e8915452d96a0590aee1e"
PATCH = (Path(__file__).resolve().parents[2] /
         "engine/patches/26.8.3.1/0001-linux-kit-unipoll-entry.patch")


def exercise(source, work, patched):
    start = source.index("    if ( IsVCLInit() )", source.index("int ImplSVMain()"))
    end = source.index("#if !defined(_WIN32) && !defined(SYSTEM_OPENSSL)", start)
    (work / "decision.inc").write_text(source[start:end])
    for platform, flags in (("linux", ["-DLINUX"]), ("other", []),
                            ("android", ["-DLINUX", "-DANDROID"])):
        expected = int(patched and platform == "linux")
        exe = work / platform
        subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                        *flags, f"-DEXPECT_ENTRY={expected}", "-I", work,
                        Path(__file__).with_name("entry.cxx"), "-o", exe], check=True)
        subprocess.run([exe], check=True)


def main(tree):
    with (tree / "ChangeLog").open() as stream:
        if f"[{BASE}]" not in stream.readline():
            raise ValueError("requires the pinned 26.8.3.1 archive")
    original = (tree / VCL).read_bytes()
    if hashlib.sha256(original).hexdigest() != PIN:
        raise ValueError("unexpected VCL entry source")
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        target = work / VCL
        target.parent.mkdir(parents=True)
        target.write_bytes(original)
        exercise(original.decode(), work, False)
        cmd = ["patch", "-p1", "--batch", "--fuzz=0", "--input", PATCH]
        subprocess.run(cmd + ["--forward"], cwd=work, check=True)
        exercise(target.read_text(), work, True)
        subprocess.run(cmd + ["--reverse"], cwd=work, check=True)
        if target.read_bytes() != original:
            raise ValueError("rollback changed pristine bytes")
    print("Entry policy passed for pristine and patched sources. Runtime not tested here.")


if __name__ == "__main__":
    main(Path(sys.argv[1]))
