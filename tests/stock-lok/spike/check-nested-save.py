"""Compare the same guarded Kit edit with early versus dependent Save."""
import json
import os
from pathlib import Path
import sys

from check import probe, require


def inspect(out, mode):
    report = json.loads((out / "result.json").read_text())
    rows = [r.split("\t", 4) for r in (out / (mode + ".tsv")).read_text().splitlines()]
    names = [r[4] if r[3] == "file.event" else r[3] for r in rows]

    def one(name):
        require(names.count(name) == 1, mode + ": " + name)
        return rows[names.index(name)]

    def order(*events):
        seq = [int(one(e)[0]) for e in events]
        require(seq == sorted(seq), f"{mode}: wrong order {events}")

    require([int(r[0]) for r in rows] == list(range(1, len(rows) + 1))
            and all(int(a[1]) <= int(b[1]) for a, b in zip(rows, rows[1:])), mode + ": sequence")
    require(report["mode"] == mode and report["observationComplete"]
            and report["reloadExit"] == report["copy-reloadExit"] == 0, mode + ": incomplete")
    require("file.disposed" not in names and one("copy.return")[4] == "true", mode + ": copy")
    omit = mode == "nested-omit"
    extra = mode == "nested-extra"
    moved = mode == "nested-move"
    early = mode == "nested-early"
    cancelled = mode == "nested-cancel"
    late = mode == "nested-late"
    no_paste = omit or extra or cancelled
    withheld = omit or extra or moved
    tab = "tab.deliberately.omitted" if omit else "tab.issue"
    delivery = "cancel.before-access" if cancelled else "target.check"
    order(tab, "edit.queue", delivery, "edit.drained", "copy.issue", "copy.return", "closed")
    require(names.count("tab.extra") == int(extra) and names.count("tab.after") == int(moved)
            and int(one("edit.queue")[4]) > 0, mode + ": control")
    vcl = one(tab)[2]
    require(one(delivery)[2] == vcl != rows[0][2], mode + ": VCL delivery")
    require(names.count("cancel.won") == names.count("cancel.before-access") == int(cancelled)
            and names.count("cancel.lost") == int(late)
            and names.count("target.check") == int(not cancelled), mode + ": cancellation")
    if cancelled or late:
        event = "cancel.won" if cancelled else "cancel.lost"
        order("OnSave", event, "OnSaveDone")
        require(one(event)[4] == one("edit.queue")[4] and one(event)[2] == vcl,
                mode + ": foreign cancellation")
    require(names.count("save.withheld") == int(withheld)
            and names.count("save.checked") == int(mode == "nested-ordered" or late), mode + ": admission")
    for event in ("save.issue", "OnSave", "OnSaveDone", "save.posted"):
        require(names.count(event) == int(not withheld), f"{mode}: {event}")
    replies = [json.loads(r[4]) for r in rows if r[3] == "callback.16"]
    saves = [r for r in replies if r["commandName"] == ".uno:Save"]
    require([r["success"] for r in saves] == ([] if withheld else [True]), mode + ": Save result")
    require(names.count("OnSaveFailed") == 0, mode + ": save failure")
    require(names.count("paste.B.issue") == names.count("native.true") == int(not no_paste)
            and "native.false" not in names, mode + ": paste count")
    require(names.count("tab.issue") == int(not omit)
            and names.count("tab.deliberately.omitted") == int(omit), mode + ": Tab count")
    if extra:
        order(tab, "tab.extra", "edit.queue")
    if withheld:
        order("edit.drained", "save.withheld", "copy.issue")
        if moved:
            order("edit.drained", "tab.after", "save.withheld")
        require(report["filled"]["odt"] == report["input"]["odt"], mode + ": changed original")
    else:
        order("save.issue", "OnSave", "OnSaveDone", "save.posted", "copy.issue")
        require(one("OnSave")[2] == one("OnSaveDone")[2] == vcl, mode + ": save thread")
        require(any(r[4] == ".uno:ModifiedStatus=false" for r in rows[names.index("save.issue"):names.index("copy.issue")]
                    if r[3] == "callback.8"), mode + ": no clean notification")
    if cancelled:
        order("edit.queue", "save.issue", "cancel.won", delivery, "edit.drained")
    elif early:
        order("edit.queue", "save.issue", "edit.drained")
        if one("edit.drained")[4] == "unknown":
            require(report[mode + "Exit"] == 11 and "paste.B.readback" not in names,
                    mode + ": uncertain write lost")
    elif not withheld:
        order("paste.B.readback", "edit.drained", "save.checked", "save.issue")
    if not no_paste:
        order("target.check", "paste.B.issue", "native.true", "edit.drained")
        require(one("paste.B.issue")[2] == one("native.true")[2] == vcl, mode + ": paste thread")
    if "paste.B.readback" in names:
        order("native.true", "paste.B.readback", "edit.drained")
    if not early:
        require(one("edit.drained")[4] == ("rejected" if no_paste else "confirmed")
                and names.count("paste.B.readback") == int(not no_paste), mode + ": effect")
    snapshots = [report[k]["cells"] for k in ("filled", "reloaded", "copy", "copy-reloaded")]
    require(snapshots[0] == snapshots[1] and snapshots[2] == snapshots[3], mode + ": reload")
    if cancelled:
        # The external Save itself was not prevented. Never count it as a saved edit.
        require(report[mode + "Exit"] == 10 and not report["matches"]
                and snapshots == [[probe.EXPECTED[0], "", "", ""]] * 4,
                mode + ": unexpected write or false confirmation")
        return True
    if withheld:
        expected = probe.EXPECTED if moved else [probe.EXPECTED[0], "", "", ""]
        require(snapshots[0] == [""] * 4 and snapshots[2] == expected
                and report[mode + "Exit"] == (11 if moved else 10) and not report["matches"],
                mode + ": dependent save was not safely withheld")
        return True
    if early:
        nested = names.index("OnSave") < names.index("paste.B.issue") < names.index("OnSaveDone")
        print("Paste inside Save", nested, "effect", one("edit.drained")[4], flush=True)
    return (report[mode + "Exit"] == 0 and report["matches"] and snapshots == [probe.EXPECTED] * 4
            and one("edit.drained")[4] == "confirmed" and names.count("paste.B.readback") == 1)


def main(program, build):
    root = Path(os.environ["LM_TEST_EVIDENCE"]).resolve(strict=True) / "nested"
    root.mkdir(mode=0o700)
    ok = True
    for mode in probe.NESTED_CASES:
        out = root / mode
        try:
            matched = probe.run(program, build / "guard", out, mode)
        except probe.UncertainEffect:
            if mode not in ("nested-move", "nested-early"):
                raise
            matched = False
        checked = inspect(out, mode)
        if mode in ("nested-ordered", "nested-early", "nested-late"):
            checked = checked and matched
        if mode == "nested-cancel":
            require(not matched, mode + ": rejected edit reported success")
        ok = ok and checked
    return int(not ok)


if __name__ == "__main__":
    sys.exit(main(*(Path(a).resolve(strict=True) for a in sys.argv[1:])))
