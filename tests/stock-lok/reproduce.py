"""Generate the only input, exercise stock LOK twice and compare both ODTs."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from xml.etree import ElementTree as ET
from zipfile import ZipFile, ZipInfo

TABLE = "{urn:oasis:names:tc:opendocument:xmlns:table:1.0}"
TEXT = "{urn:oasis:names:tc:opendocument:xmlns:text:1.0}"
MIME = "application/vnd.oasis.opendocument.text"
REPLACE_CASES = ("cancel-replace", "written-replace")
PAYLOAD_CASES = ("cancel-payload", "written-payload")
PAIR_CASES = ("pair-owner", "pair-turn", "pair-paragraphs", "pair-duplicate", "pair-replay", "pair-cancel-first",
              "pair-cancel-next", "pair-expired", "pair-stale", "pair-move")
NESTED_CASES = ("nested-ordered", "nested-omit", "nested-extra", "nested-move", "nested-early",
                "nested-cancel", "nested-late")
PREFILLED_CASES = ("prefilled", "shift", "select", "changed")
RETURN_CASES = ("return-direct", "return-observed")
SDK_CASES = (*PREFILLED_CASES, *NESTED_CASES, "guard", "omitted", "extra", "interposed", "occupied", "watch", "move",
             "kit-cells", "uno-cells", "cancel-close", *REPLACE_CASES, *PAYLOAD_CASES, *PAIR_CASES)
KEY_CASES = ("keys", "history-keys", "exit-keys")
SAVEPOINT_CASES = ("savepoint-key", "savepoint-paste")
QUEUE_CASES = ("queue-keys", "queue-notify", "queue-silent", "queue-replace", "queue-omit", "queue-observe")
PLAIN_SAVE_CASES = ("save-key", "save-text", *SAVEPOINT_CASES, *QUEUE_CASES)
SAVE_CASES = PLAIN_SAVE_CASES + NESTED_CASES
TAIL_CASES = ("tail-key", "tail-text")
HISTORY_CASES = ("history-repeat", "history-control")
EXPECTED = ["A1 中文", "B1 value", "", ""]
ORIGINAL_B1 = "Keep B1 原文"


class UncertainEffect(RuntimeError):
    """The operation may have modified the model. Do not replay it."""


class UnexpectedMarkup(ValueError):
    """The strict plain-text oracle cannot interpret a generated paragraph."""


def sha(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def generate(path, *, with_table=True, prefilled=False):
    if prefilled and not with_table:
        raise ValueError("prefilled B1 requires a table")
    empty = '<table:table-cell><text:p/></table:table-cell>'
    b1 = f'<table:table-cell><text:p>{ORIGINAL_B1}</text:p></table:table-cell>' if prefilled else empty
    top = f'<table:table-row>{empty}{b1}</table:table-row>'
    bottom = f'<table:table-row>{empty}{empty}</table:table-row>'
    table = ('<table:table table:name="Table1"><table:table-column table:number-columns-repeated="2"/>'
             f'\n {top}{bottom}</table:table>') if with_table else ""
    content = f"""<office:document-content office:version="1.3"
 xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0"
 xmlns:table="{TABLE[1:-1]}" xmlns:text="{TEXT[1:-1]}">
 <office:body><office:text><text:p>Start</text:p>
 {table}<text:p>End</text:p></office:text></office:body>
</office:document-content>"""
    manifest = f"""<manifest:manifest xmlns:manifest="urn:oasis:names:tc:opendocument:xmlns:manifest:1.0" manifest:version="1.3">
 <manifest:file-entry manifest:full-path="/" manifest:media-type="{MIME}"/>
 <manifest:file-entry manifest:full-path="content.xml" manifest:media-type="text/xml"/>
</manifest:manifest>"""
    with ZipFile(path, "x") as z:
        for name, value in [("mimetype", MIME), ("content.xml", content), ("META-INF/manifest.xml", manifest)]:
            z.writestr(ZipInfo(name), value)


def inspect(path, *, two_in_a2=False):
    with ZipFile(path) as z:
        if z.testzip() or z.namelist().count("content.xml") != 1:
            raise ValueError("bad ODT")
        raw = z.read("content.xml")
    with path.with_suffix(".xml").open("xb") as output:
        output.write(raw)
    body, = ET.fromstring(raw).iter("{urn:oasis:names:tc:opendocument:xmlns:office:1.0}text")
    table, = body.iter(TABLE + "table")
    rows = list(table.iter(TABLE + "table-row"))
    result = []
    if len(rows) != 2 or any(r.get(TABLE + "number-rows-repeated", "1") != "1" for r in rows):
        raise ValueError("expected two rows")
    for row in rows:
        cells = row.findall(TABLE + "table-cell")
        if len(cells) != 2 or len(row) != 2:
            raise ValueError("expected two physical cells")
        for cell in cells:
            # Preserve a refused write for reload. Only physical paragraphs may yield LF.
            limit = 2 if two_in_a2 and len(result) == 2 else 1
            if (not 1 <= len(cell) <= limit
                    or any(p.tag != TEXT + "p" or len(p) or "\n" in (p.text or "") for p in cell)
                    or any(cell.get(TABLE + key, "1") != "1" for key in
                           ("number-columns-repeated", "number-columns-spanned", "number-rows-spanned"))):
                if (len(cell) == 1 and cell[0].tag == TEXT + "p" and len(cell[0])
                        and all(x.tag == TEXT + "span" and not len(x) for x in cell[0])):
                    raise UnexpectedMarkup("unexpected markup in plain text test")
                raise ValueError("unexpected markup in plain text test")
            result.append("\n".join(p.text or "" for p in cell))
    return {"cells": result, "odt": sha(path), "xml": hashlib.sha256(raw).hexdigest()}


def check_trace(path):
    """Only attribute a failure to Tab if the native setup actually reached A1."""
    events = [line.split("\t", 4) for line in path.read_text().splitlines()]
    tab, = [i for i, row in enumerate(events) if row[3] in ("tab.issue", "tab.deliberately.omitted", "cells.begin")]
    before = events[:tab]
    jump, = [json.loads(row[4]) for row in before if row[3] == "callback.16"]
    cell = [json.loads(row[4]) for row in before if row[3] == "callback.67"][-1]
    paragraph, = [json.loads(row[4]) for row in before if row[3] == "paragraph"]
    if (jump["commandName"] != ".uno:JumpToNextTable" or jump["success"] is not True
            or (int(cell["row"]), int(cell["col"])) != (0, 0)
            or paragraph["content"] != EXPECTED[0] or int(paragraph["position"]) != len(EXPECTED[0])):
        raise ValueError("unconfirmed starting position")
    return not any(row[3] == "observation.deadline" for row in events)


def check_return_setup(path, mode):
    """Validate the starting position independently of the return paste outcome."""
    rows = [line.split("\t", 4) for line in path.read_text().splitlines()]
    order = ["tab.issue", "tab.posted", "paste.B.issue", "paste.B.return",
             "back.issue", "back.posted", "paste.return.issue", "paste.return.result",
             "save.issue", "save.return"]
    steps = [row for row in rows if row[3] in order]
    if ([row[3] for row in steps] != order or len({row[2] for row in steps}) != 1
            or any(steps[i][4] != "true" for i in (3, 7, 9))):
        return False
    at = {row[3]: i for i, row in enumerate(rows) if row[3] in order}

    def position(start, end, col, text, offset):
        window = rows[at[start]+1:at[end]]
        cells = [json.loads(row[4]) for row in window if row[3] == "callback.67"]
        reads = [json.loads(row[4]) for row in window if row[3] == "paragraph"]
        return (len(cells) == 1 and (int(cells[0]["row"]), int(cells[0]["col"])) == (0, col)
                and len(reads) == 1 and reads[0]["content"] == text
                and (int(reads[0]["position"]), int(reads[0]["start"]), int(reads[0]["end"])) == (offset, -1, -1))

    if not position("tab.issue", "paste.B.issue", 1, ORIGINAL_B1, 0):
        return False
    inserted = rows[at["paste.B.issue"]+1:at["back.issue"]]
    reads = [json.loads(row[4]) for row in inserted if row[3] == "paragraph"]
    if (any(row[3] == "callback.67" for row in inserted) or len(reads) != 1
            or reads[0]["content"] != EXPECTED[1] + ORIGINAL_B1
            or (int(reads[0]["position"]), int(reads[0]["start"]), int(reads[0]["end"])) != (8, -1, -1)):
        return False
    if mode == "return-observed":
        return position("back.issue", "paste.return.issue", 0, EXPECTED[0], 0)
    return not any(row[3] == "paragraph" for row in rows[at["back.issue"]+1:at["paste.return.issue"]])


def queue_observations(path, mode):
    """Keep location, effect, notification and persistence separately observable."""
    rows = [line.split("\t", 4) for line in path.read_text().splitlines()]
    names = [r[3] for r in rows]
    omitted = mode == "queue-omit"
    notify = mode in ("queue-notify", "queue-observe")
    order = ["paragraph", "kit.clipboard"]
    order.extend(["tab.deliberately.omitted"] if omitted else ["tab.issue", "tab.posted"])
    order.extend(["paste.issue", "paste.posted"])
    if mode == "queue-replace":
        order.append("kit.clipboard")
    if mode == "queue-observe":
        order.append("paragraph")
    order.extend(["save.issue", "save.posted", "paragraph", "copy.issue", "copy.return", "closed"])
    wanted = "notify" if notify else "silent" if mode == "queue-silent" else "Ctrl+S"
    if ([x for x in names if x in order or x.startswith("tab.")] != order
            or rows[names.index("save.issue")][4] != wanted
            or rows[names.index("paste.issue")][4] != "Ctrl+V"
            or rows[names.index("copy.return")][4] != "true"):
        raise ValueError("invalid queued input trace")
    packets = [r[4] for r in rows if r[3] == "kit.clipboard"]
    if packets != [EXPECTED[1]] + (["other packet"] if mode == "queue-replace" else []):
        raise ValueError("invalid Kit clipboard sequence")
    tail = rows[names.index("kit.clipboard"):names.index("copy.issue")]
    save = rows[names.index("save.issue"):names.index("copy.issue")]
    commands = [json.loads(r[4]) for r in save if r[3] == "callback.16"]
    cells = [json.loads(r[4]) for r in tail if r[3] == "callback.67"]
    positions = [[int(c["row"]), int(c["col"])] for c in cells]
    texts = [json.loads(r[4]) for r in tail if r[3] == "paragraph"]
    at_end = [(p["content"], int(p["position"])) for p in texts]
    result_ok = (len(commands) == 1 and commands[0]["commandName"] == ".uno:Save"
                 and commands[0]["success"] is True) if notify else not commands
    effect = at_end == [(EXPECTED[1], len(EXPECTED[1]))] * (2 if mode == "queue-observe" else 1)
    clean = any(r[3:] == ["callback.8", ".uno:ModifiedStatus=false"] for r in save)
    deadlines = [r[4] for r in tail if r[3] == "observation.deadline"]
    return dict(saveResults=commands, afterTabCells=positions, paragraphs=texts, cleanObserved=clean,
                deadlines=deadlines, observationsMatch=not omitted and not deadlines and clean
                and result_ok and positions == [[0, 1]] and effect)


def tail_observations(path, wanted):
    """The generated case requires an observed empty B1 before posting either edit."""
    rows = [line.split("\t", 4) for line in path.read_text().splitlines()]
    names = [r[3] for r in rows]
    phases = ("tab.issue", "input.issue", "input.posted", "paste.tail.issue",
              "paste.tail.return", "save.issue", "save.return", "closed")
    if [k for k in names if k in phases] != list(phases):
        raise ValueError("missing or out-of-order input trace")
    setup = rows[names.index("tab.issue"):names.index("input.issue")]
    cell = [json.loads(row[4]) for row in setup if row[3] == "callback.67"][-1]
    before, = [json.loads(row[4]) for row in setup if row[3] == "paragraph"]
    after, = [json.loads(row[4]) for row in rows[names.index("paste.tail.return"):]
              if row[3] == "paragraph"]
    confirmed = ((int(cell["row"]), int(cell["col"])) == (0, 1)
                 and cell["paragraph"]["content"] == before["content"] == ""
                 and int(before["position"]) == 0)
    return dict(emptyB1Observed=confirmed, afterInput=after["content"],
                caretMatches=after["content"] == wanted and int(after["position"]) == len(wanted))


def savepoint_observations(path):
    rows = [line.split("\t", 4) for line in path.read_text().splitlines()]
    phases = ("edit.issue", "edit.return", "paragraph", "save.issue", "save.return",
              "edit.issue", "edit.return", "paragraph", "command.issue", "callback.16", "paragraph", "undo.list",
              "command.issue", "callback.16", "paragraph", "undo.list", "copy.issue", "copy.return", "closed")
    first = next((i for i, r in enumerate(rows) if r[3] == "edit.issue"), len(rows))
    if (tuple(r[3] for r in rows[first:] if r[3] in phases) != phases
            or [r[4] for r in rows if r[3] == "edit.issue"] != ["b", "c"]
            or [r[4] for r in rows if r[3] == "command.issue"] != [".uno:Undo", ".uno:Redo"]
            or any(r[3] == "observation.deadline" for r in rows)):
        raise ValueError("incomplete savepoint trace")
    cell, = [json.loads(r[4]) for r in rows[:first] if r[3] == "callback.67"]
    replies = [json.loads(r[4]) for r in rows if r[3] == "callback.16"]
    if ((int(cell["row"]), int(cell["col"])) != (0, 0)
            or any(r[3] == "callback.67" for r in rows[first:])
            or [r["commandName"] for r in replies] != [".uno:JumpToNextTable", ".uno:Undo", ".uno:Redo"]
            or replies[0]["success"] is not True):
        raise ValueError("unconfirmed A1 or missing commands")
    texts = [json.loads(r[4])["content"] for r in rows if r[3] == "paragraph"]
    # Keep false command results. They do not say whether Writer changed the document.
    state, changes = "initial", {}
    for row in rows:
        if row[3] in ("edit.issue", "save.issue", "command.issue", "copy.issue"):
            state = row[4] or row[3]
        if row[3] == "callback.8" and row[4].startswith(".uno:ModifiedStatus="):
            changes.setdefault(state, []).append(row[4].split("=", 1)[1])
    expected = {"b": ["true"], "save.issue": ["false"], "c": ["true"],
                ".uno:Undo": ["false"], ".uno:Redo": ["true"]}
    return dict(paragraphs=texts, modifiedNotifications=changes,
                commandResults=[r["success"] for r in replies[1:]],
                observationComplete=texts[:2] == ["b", "bc"] and texts[3] == "bc",
                savepointPreserved=texts[2] == "b" and changes == expected)


def history_observations(path, wanted):
    """Check the actual edit separately from its history fingerprint."""
    rows = [line.split("\t", 4) for line in path.read_text().splitlines()]
    names = [r[3] for r in rows]
    query = [".uno:UndoCount", ".uno:Undo", ".uno:RedoCount", ".uno:Redo"]
    sample = ["typing", "paragraph", *query]
    phases = ["tab.issue", "tab.posted", "paragraph", *sample, *sample,
              "history.comparison", "save.issue", "save.return", "closed"]
    if [k for k in names[names.index("tab.issue"):] if k in phases] != phases:
        raise ValueError("incomplete history trace")
    cells = [json.loads(r[4]) for r in rows[names.index("tab.issue"):names.index("typing")]
             if r[3] == "callback.67"]
    if (not cells or (int(cells[-1]["row"]), int(cells[-1]["col"])) != (0, 1)
            or cells[-1]["paragraph"]["content"] != ""):
        raise ValueError("missing B1 context")
    after = [json.loads(r[4]) for r in rows[names.index("tab.issue"):] if r[3] == "paragraph"]
    text = ["", wanted[:-1], wanted]
    if [(p["content"], int(p["position"])) for p in after] != [(s, len(s)) for s in text]:
        raise ValueError("unexpected grouped text or cursor")
    for i, name in enumerate(names):
        if name != query[0]:
            continue
        count, undo, redo_count, redo = [r[4] for r in rows[i:i+4]]
        actions = json.loads(undo)["actions"]
        if (int(count) != 2 or not isinstance(actions, list) or len(actions) != 2
                or int(redo_count) != 0 or json.loads(redo)["actions"] not in ("", [])):
            raise ValueError("missing or inconsistent grouped history")
    result = rows[names.index("history.comparison")][4]
    if result not in ("different", "identical"):
        raise ValueError("missing history comparison")
    return result == "different"


def key_observations(path, mode):
    rows = [line.split("\t", 4) for line in path.read_text().splitlines()]
    tab, = [i for i, row in enumerate(rows) if row[3] == "tab.issue"]
    commands = [json.loads(row[4])["commandName"] for row in rows[:tab] if row[3] == "callback.16"]
    expected = [".uno:GoToEndOfDoc", ".uno:InsertTable"]
    if mode == "exit-keys":
        expected.append(".uno:GoToStartOfDoc")
    if mode != "keys":
        expected.extend([".uno:Undo", ".uno:Redo"])

    def cells(part):
        return [[int(obj["row"]), int(obj["col"])] for obj in
                (json.loads(x[4]) for x in part if x[3] == "callback.67")]
    initial = cells(rows[:tab])
    if mode == "exit-keys" and [-1, -1] not in initial:
        raise ValueError("missing table exit")
    if commands != expected or not initial or initial[-1] != [0, 0]:
        raise ValueError("table or command precondition missing")
    final = cells(rows[tab:])
    deadlines = [row[3] for row in rows if row[3].endswith(".deadline")]
    paragraphs = [json.loads(row[4])["content"] for row in rows if row[3] == "paragraph"]
    if paragraphs != [EXPECTED[0], "b"]:
        raise ValueError("native text disagrees with control")
    return dict(initialCells=initial, afterTabCells=final, deadlines=deadlines,
                observationComplete=not deadlines and final == [[0, 1]])


def run(program, binary, output, mode="immediate", *, prefilled=False):
    if mode in PREFILLED_CASES or mode in RETURN_CASES:
        prefilled = True
    elif prefilled and mode != "immediate":
        raise ValueError("prefilled B1 is only defined for the immediate sequence")
    if sha(program / "libmergedlo.so") != "c26bba443113346b1116cae5db5eebe6552e29799f74bd5f8866b2e3cacfa5d7":
        raise ValueError("requires the pinned stock TDF Linux x86-64 merged library")
    output.mkdir(mode=0o700)
    keys = mode in KEY_CASES
    source_odt = output / "input.odt"
    generate(source_odt, with_table=not keys, prefilled=prefilled)
    report = {"mode": mode, "binary": sha(binary), "core": sha(program / "libmergedlo.so"),
              "input": {"odt": sha(source_odt)} if keys else inspect(source_odt)}
    if not keys and report["input"]["cells"] != ["", ORIGINAL_B1 if prefilled else "", "", ""]:
        raise ValueError("unexpected initial table")

    def capture(name, *, two_in_a2=False):
        path = output / (name + ".odt")
        try:
            report[name] = inspect(path, two_in_a2=two_in_a2)
        except UnexpectedMarkup as exc:
            # Preserve the strict failure, but still export this generated ODT
            # in a new process. Never issue the original input a second time.
            report[name] = {"odt": sha(path), "xml": sha(path.with_suffix(".xml")),
                            "inspectionError": str(exc)}

    steps = [(mode, "input", "filled"), ("reload", "filled", "reloaded")]
    if mode in SAVE_CASES:
        steps.append(("reload", "copy", "copy-reloaded"))
    for kind, src, dst in steps:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp).resolve()
            env = dict(PATH="/usr/bin:/bin", LANG="C.UTF-8", SAL_USE_VCLPLUGIN="svp",
                       SAL_LOK_OPTIONS="compact_fonts", SAL_DISABLE_OPENCL="1",
                       VCL_HIDE_WINDOWS="1", OOO_DISABLE_RECOVERY="1",
                       URE_BOOTSTRAP=(program / "fundamentalrc").as_uri(),
                       DBUS_SESSION_BUS_ADDRESS="disabled:")
            if mode in SDK_CASES:
                env["LD_LIBRARY_PATH"] = str(program)
            for var in ("HOME", "TMPDIR", "XDG_CONFIG_HOME", "XDG_DATA_HOME", "XDG_CACHE_HOME", "XDG_RUNTIME_DIR"):
                (root / var).mkdir(mode=0o700)
                env[var] = str(root / var)
            source, target = root / "input.odt", root / "output.odt"
            shutil.copyfile(output / (src + ".odt"), source)
            if kind in QUEUE_CASES or kind in NESTED_CASES:
                # Save targets a disposable clone. The seed and both independent
                # reload inputs retain the original immutability checks.
                with source.open("rb") as f, target.open("xb") as work:
                    shutil.copyfileobj(f, work)
                if sha(target) != report["input"]["odt"]:
                    raise ValueError("unexpected in-place Save input")
            if kind in REPLACE_CASES:
                generate(root / "input.odt.replacement.odt")
            args = [binary, program, (root / "profile").as_uri(), source.as_uri(), target.as_uri(), kind]
            label = "copy-reload" if src == "copy" else kind
            with (output / (label + ".tsv")).open("xb") as log, (output / (label + ".stderr")).open("xb") as err:
                proc = subprocess.run(args, env=env, cwd=root, timeout=45, stdout=log, stderr=err)
            report[label + "Exit"] = proc.returncode
            # Preserve the export and reload after a rejected or uncertain SDK write.
            # Neither status satisfies the success condition below.
            sdk_write = kind in SDK_CASES
            if proc.returncode != 0 and not (sdk_write and proc.returncode in (10, 11)):
                raise RuntimeError(f"{kind} failed: {proc.returncode}")
            if sha(source) != report[src]["odt"]:
                raise RuntimeError("input changed")
            shutil.copyfile(target, output / (dst + ".odt"))
            capture(dst, two_in_a2=mode == "pair-paragraphs")
            if kind in SAVE_CASES:
                shutil.copyfile(root / "output.odt.copy.odt", output / "copy.odt")
                capture("copy")
            if kind in REPLACE_CASES:
                if sha(root / "input.odt.replacement.odt") != report["input"]["odt"]:
                    raise RuntimeError("replacement input changed")
                shutil.copyfile(root / "output.odt.replacement.odt", output / "replacement.odt")
                capture("replacement")
    if any(isinstance(v, dict) and "inspectionError" in v for v in report.values()):
        report["matches"] = False
        with (output / "result.json").open("x") as f:
            json.dump(report, f, ensure_ascii=False, indent=2)
        if report[mode + "Exit"] == 11:
            raise UncertainEffect("uncertain effect, do not retry")
        raise UnexpectedMarkup("unexpected markup in plain text test, retained reload evidence")
    trace = output / (mode + ".tsv")
    if mode in SAVEPOINT_CASES:
        report.update(savepoint_observations(trace))
    elif keys:
        report.update(key_observations(trace, mode))
    else:
        report["observationComplete"] = check_trace(trace)
    if mode in QUEUE_CASES:
        report.update(queue_observations(trace, mode))
        report["observationComplete"] &= report["observationsMatch"]
    wanted = [EXPECTED[0], "b", "", ""] if keys or mode == "save-key" else EXPECTED
    if prefilled:
        # The unmodified 25.8.3.2 helper reached B1 at offset 0, with no selection.
        wanted = [EXPECTED[0], EXPECTED[1] + ORIGINAL_B1, "", ""]
        report["expectedCells"] = wanted
    if mode in RETURN_CASES:
        report["returnSetup"] = check_return_setup(trace, mode)
        report["observationComplete"] &= report["returnSetup"]
        wanted = ["R:" + EXPECTED[0], EXPECTED[1] + ORIGINAL_B1, "", ""]
        report["expectedCells"] = wanted
    if mode in TAIL_CASES:
        wanted = [EXPECTED[0], "b-paste" if mode == "tail-key" else "B1 value-paste", "", ""]
        report.update(tail_observations(trace, wanted[1]))
        report["observationComplete"] &= report["emptyB1Observed"] and report["caretMatches"]
    if mode in HISTORY_CASES:
        wanted = [EXPECTED[0], "b" * 64 + ("b" if mode == "history-repeat" else "c"), "", ""]
        report["historyDistinguishesEdit"] = history_observations(trace, wanted[1])
    if mode == "double-immediate" or mode in PAIR_CASES:
        wanted = [EXPECTED[0], EXPECTED[1], "A2 value", ""]
    if mode == "pair-paragraphs":
        wanted[2] = "A2 first\nA2 second"
    snapshots = ["filled", "reloaded"]
    if mode in SAVE_CASES:
        snapshots.extend(["copy", "copy-reloaded"])
        report["changedAfterSave"] = report["filled"]["cells"] != report["copy"]["cells"]
    if mode in SAVEPOINT_CASES:
        report["matches"] = all(report[k]["cells"] == ["bc" if k.startswith("copy") else "b", "", "", ""]
                                for k in snapshots)
    else:
        report["matches"] = all(report[k]["cells"] == wanted for k in snapshots)
    with (output / "result.json").open("x") as f:
        json.dump(report, f, ensure_ascii=False, indent=2)
    print(output.name, report["filled"]["cells"], report["reloaded"]["cells"], flush=True)
    if report[mode + "Exit"] == 11:
        raise UncertainEffect("uncertain effect, do not retry")
    return (report["matches"] and report["observationComplete"] and report.get("savepointPreserved", True)
            and report.get("historyDistinguishesEdit", True)
            and report[mode + "Exit"] == report["reloadExit"] == 0)


if __name__ == "__main__":
    modes = PLAIN_SAVE_CASES + TAIL_CASES + HISTORY_CASES + RETURN_CASES + ("--prefilled-b1",)
    if len(sys.argv) != 4 and not (len(sys.argv) == 5 and sys.argv[4] in modes):
        sys.exit("usage: reproduce.py PROGRAM_DIR PROBE_BINARY NEW_OUTPUT_DIR [" + "|".join(modes) + "]")
    mode = sys.argv[4] if len(sys.argv) == 5 else "immediate"
    prefilled = mode == "--prefilled-b1"
    sys.exit(0 if run(*(Path(arg).resolve() for arg in sys.argv[1:4]),
                      mode="immediate" if prefilled else mode, prefilled=prefilled) else 1)
