"""Independent saved-ODF assertions for controlled native character-format workflows.

Invoked by the native QTest, so language/link/text regressions fail CTest rather
than depending on an optional manual inspection of an evidence directory.
"""
import json
import sys
from xml.etree import ElementTree as ET
from zipfile import ZipFile

NS = {
    "office": "urn:oasis:names:tc:opendocument:xmlns:office:1.0",
    "style": "urn:oasis:names:tc:opendocument:xmlns:style:1.0",
    "text": "urn:oasis:names:tc:opendocument:xmlns:text:1.0",
    "fo": "urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0",
    "xlink": "http://www.w3.org/1999/xlink",
    "svg": "urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0",
}


def q(name):
    prefix, local = name.split(":")
    return "{" + NS[prefix] + "}" + local


path, phase = sys.argv[1:]
with ZipFile(path) as archive:
    content = ET.fromstring(archive.read("content.xml"))
    styles = ET.fromstring(archive.read("styles.xml"))

definitions = {}
defaults = {}
faces = {}
for root in (styles, content):
    for face in root.iter(q("style:font-face")):
        faces[face.get(q("style:name"))] = face.get(q("svg:font-family"), "").strip("'")
    for element in root.iter(q("style:style")):
        definitions[element.get(q("style:name"))] = element
    for element in root.iter(q("style:default-style")):
        defaults[element.get(q("style:family"))] = element


def properties(element):
    result = {}
    for name in ("style:text-properties", "style:paragraph-properties"):
        child = element.find(q(name))
        if child is not None:
            result.update(child.attrib)
    return result


def inherited(name, seen=()):
    assert name not in seen, "cyclic saved style inheritance"
    element = definitions.get(name)
    if element is None:
        return {}
    parent = element.get(q("style:parent-style-name"))
    result = inherited(parent, seen + (name,)) if parent else {}
    result.update(properties(element))
    return result


def named_parent(name):
    seen = set()
    while name not in ("LMBodyA", "LMBodyB"):
        assert name and name not in seen and name in definitions, "lost named paragraph style"
        seen.add(name)
        name = definitions[name].get(q("style:parent-style-name"))
    return name


parents = {child: parent for parent in content.iter() for child in parent}
paragraphs = list(content.iter(q("text:p")))
cjk = phase.startswith("cjk-")
expected_text = ["Alpha 中文样例。 Alpha formatting sample.", "Beta 字体测试。"] if cjk else ["Alpha formatting sample.", "Beta formatting sample."]
assert ["".join(p.itertext()) for p in paragraphs] == expected_text, "changed original text"
assert [named_parent(p.get(q("text:style-name"))) for p in paragraphs] == ["LMBodyA", "LMBodyB"], "changed paragraph style identity"
for name, size in (("LMBodyA", "12pt"), ("LMBodyB", "18pt")):
    assert inherited(name).get(q("fo:font-size")) == size, "modified named style definition"
if cjk:
    assert phase in ("cjk-family", "cjk-size", "cjk-undo-size", "cjk-redo-size"), "unknown mixed-script phase"
    assert [inherited(name).get(q("style:font-size-asian")) for name in ("LMBodyA", "LMBodyB")] == ["20pt", "24pt"], "modified named Asian style definition"

direct = phase in ("direct", "undo", "combined-direct", "combined-undo", "collapsed-direct", "collapsed-undo")
combined = phase.startswith("combined-")
collapsed = phase.startswith("collapsed-")
no_op = phase == "no-op"
strike = phase.startswith("strike-")
escapement = phase.startswith("escapement-")
shadow_or_outline = phase.startswith("shadow-") or phase.startswith("outline-")
summary = []
for index, paragraph in enumerate(paragraphs):
    props = properties(defaults["paragraph"]) if "paragraph" in defaults else {}
    props.update(inherited(paragraph.get(q("text:style-name"))))
    depth, ancestor = 0, parents.get(paragraph)
    while ancestor is not None:
        depth += ancestor.tag == q("text:list")
        ancestor = parents.get(ancestor)
    if combined or collapsed:
        assert depth == 2, "lost existing list level during reset/undo"
    if combined:
        assert props.get(q("fo:text-align"), "start") == ("center" if direct else "start"), "incorrect paragraph alignment reset"
        assert props.get(q("fo:line-height"), "100%") == ("150%" if direct else "100%"), "incorrect paragraph line-spacing reset"

    runs = []

    def visit(element, current):
        current = dict(current)
        current.update(inherited(element.get(q("text:style-name"))))
        if element.tag == q("text:a"):
            current["_controlledHyperlink"] = True
        if element.text and element.text.strip():
            runs.append((element.text, current))
        for child in element:
            visit(child, current)
            if child.tail and child.tail.strip():
                runs.append((child.tail, current))

    visit(paragraph, props)
    if cjk:
        assert "".join(text for text, _ in runs) == expected_text[index], "incomplete mixed-script run positions"
    run_offset = 0
    for text, current in runs:
        start, end = run_offset, run_offset + len(text)
        run_offset = end
        # Reset at a collapsed caret inside Alpha clears the actual current
        # word, not the other words or the second paragraph. This is the
        # measured pinned-Core contract, including undo/redo of that boundary.
        run_direct = direct or (collapsed and not text.startswith("Alpha"))
        uniform_size = run_direct or (cjk and phase in ("cjk-size", "cjk-redo-size"))
        assert current.get(q("fo:font-size")) == ("18.5pt" if uniform_size else ("12pt", "18pt")[index]), "wrong effective font size"
        if cjk:
            assert current.get(q("style:font-size-asian")) == ("18.5pt" if uniform_size else ("20pt", "24pt")[index]), "wrong effective Asian font size"
            assert faces.get(current.get(q("style:font-name-asian"))) == "Liberation Mono", "wrong effective Asian font family"
        if escapement:
            super_run = phase in ("escapement-super", "escapement-undo") or (phase in ("escapement-collapsed-super", "escapement-mixed-undo") and text.startswith("Alpha"))
            expected = "super 58%" if super_run else "sub 58%" if phase in ("escapement-sub", "escapement-redo", "escapement-mixed-sub") else "0% 100%"
            assert current.get(q("style:text-position"), "0% 100%") == expected, "wrong saved character escapement"
        if combined or strike:
            struck = direct if combined else ((phase.endswith("on") or phase == "strike-redo") or (phase in ("strike-collapsed", "strike-mixed-undo") and text.startswith("Alpha")))
            assert current.get(q("style:text-line-through-style"), "none") == ("solid" if struck else "none"), "wrong saved strikethrough state"
            if struck:
                assert current.get(q("style:text-line-through-type"), "single") == "single", "wrong line-through type"
        if shadow_or_outline:
            shadow_active = phase in ("shadow-on", "shadow-redo", "shadow-outline-both", "shadow-outline-mixed-on") or (
                phase in ("shadow-outline-collapsed", "shadow-outline-mixed-undo") and text.startswith("Alpha")
            )
            outline_active = phase in ("outline-on", "outline-redo", "shadow-outline-both", "shadow-outline-mixed-on") or (
                phase in ("shadow-outline-collapsed", "shadow-outline-mixed-undo") and text.startswith("Alpha")
            )
            assert current.get(q("fo:text-shadow"), "none") == ("1pt 1pt" if shadow_active else "none"), "wrong saved character shadow state"
            assert current.get(q("style:text-outline"), "false") == ("true" if outline_active else "false"), "wrong saved character outline state"
        if combined:
            assert current.get(q("fo:font-style"), "normal") == ("italic" if direct else "normal"), "wrong saved italic reset/undo state"
            # Clearing direct underline keeps the ordinary Internet Link style.
            underline = "solid" if direct or current.get("_controlledHyperlink") else "none"
            assert current.get(q("style:text-underline-style"), "none") == underline, "wrong saved underline reset/undo state"
        if not no_op:
            # Identify the controlled French range by document position. A
            # merged run containing Chinese must not hide lost French metadata.
            french_start = expected_text[0].find("Alpha formatting sample.")
            french_overlap = index == 0 and end > french_start and start < french_start + len("Alpha formatting sample.")
            if not cjk or french_overlap:
                assert current.get(q("fo:language")) == "fr" and current.get(q("fo:country")) == "FR", "lost language"
            assert current.get(q("fo:font-weight"), "normal") == ("bold" if run_direct else "normal"), "wrong bold reset/undo state"
            assert faces.get(current.get(q("style:font-name"))) == ("Liberation Mono" if run_direct or cjk else "Liberation Serif"), "wrong effective font family"
    summary.append({"namedStyle": ("LMBodyA", "LMBodyB")[index], "listDepth": depth, "textRuns": len(runs)})

links = [e.get(q("xlink:href")) for e in content.iter(q("text:a"))]
assert links == ([] if no_op else ["https://example.invalid/controlled"]), "lost or changed controlled hyperlink"
print(json.dumps({"phase": phase, "status": "VERIFIED", "paragraphs": summary}))
