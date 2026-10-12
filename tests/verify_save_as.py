"""Independent serialization oracle for the owned Save As text-format slice.

Not a general DOCX fidelity validator. Font size/b/i/u encoding follows Writer
25.8.3.2 DocxAttributeOutput (sw/source/filter/ww8/docxattributeoutput.cxx).
Every controlled text run must retain the applied direct format, not just a
native callback or one representative XML property.
"""
import json
import sys
from xml.etree import ElementTree as ET
from zipfile import ZipFile

path, phase = sys.argv[1:]
assert phase in ("initial", "repeated", "roundtrip")
expected = ["Save As 中文 formatting", "Second line" + (" 后续 Later edit" if phase != "initial" else "")]
with ZipFile(path) as z:
    assert z.testzip() is None, "corrupt saved ZIP"
    paragraphs, runs = [], []
    if path.lower().endswith(".docx"):
        assert phase != "roundtrip"
        w = "{http://schemas.openxmlformats.org/wordprocessingml/2006/main}"
        document = ET.fromstring(z.read("word/document.xml"))
        styles = ET.fromstring(z.read("word/styles.xml"))
        content_types = ET.fromstring(z.read("[Content_Types].xml"))
        assert any(x.get("PartName") == "/word/document.xml" and x.get("ContentType") ==
                   "application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"
                   for x in content_types), "not a DOCX document payload"

        def properties(element):
            result = {}
            if element is not None:
                for child in element:
                    name = child.tag.removeprefix(w)
                    if name == "rFonts":
                        result.update({"font-" + k.removeprefix(w): v for k, v in child.attrib.items()})
                    else:
                        result[name] = child.get(w + "val", "true")
            return result

        definitions = {s.get(w + "styleId"): s for s in styles.findall(w + "style")}
        defaults = properties(styles.find(w + "docDefaults/" + w + "rPrDefault/" + w + "rPr"))
        default_para = next((s.get(w + "styleId") for s in definitions.values()
                             if s.get(w + "type") == "paragraph" and s.get(w + "default") == "1"), None)

        def inherited(name, seen=()):
            assert name not in seen, "cyclic saved style"
            if name not in definitions:
                assert name is None, "unknown saved style"
                return {}
            s = definitions[name]
            parent = s.find(w + "basedOn")
            result = inherited(parent.get(w + "val"), seen + (name,)) if parent is not None else {}
            result.update(properties(s.find(w + "rPr")))
            return result

        for paragraph in document.find(w + "body").iter(w + "p"):
            style = paragraph.find(w + "pPr/" + w + "pStyle")
            base = dict(defaults)
            base.update(inherited(style.get(w + "val") if style is not None else default_para))
            text = []
            for run in paragraph.iter(w + "r"):
                content = "".join(t.text or "" for t in run.iter(w + "t"))
                if not content:
                    continue
                direct = run.find(w + "rPr")
                rstyle = direct.find(w + "rStyle") if direct is not None else None
                effective = dict(base)
                if rstyle is not None:
                    effective.update(inherited(rstyle.get(w + "val")))
                effective.update(properties(direct))
                text.append(content)
                assert effective.get("b") not in (None, "false", "0", "off"), "lost saved bold"
                assert effective.get("i") not in (None, "false", "0", "off"), "lost saved italic"
                assert effective.get("u") == "single", "lost saved underline"
                assert effective.get("sz") == "37", "wrong saved half-point size"
                assert effective.get("font-ascii") == "Liberation Mono", "lost saved Latin font"
                if any('\u4e00' <= c <= '\u9fff' for c in content):
                    assert effective.get("font-eastAsia") == "Liberation Mono", "lost saved CJK font"
                runs.append(content)
            paragraphs.append("".join(text))
    else:
        assert phase == "roundtrip" and z.read("mimetype") == b"application/vnd.oasis.opendocument.text"
        ns = {"office": "urn:oasis:names:tc:opendocument:xmlns:office:1.0",
              "style": "urn:oasis:names:tc:opendocument:xmlns:style:1.0",
              "text": "urn:oasis:names:tc:opendocument:xmlns:text:1.0",
              "fo": "urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0",
              "svg": "urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0"}
        def q(name):
            a, b = name.split(":")
            return "{" + ns[a] + "}" + b
        content = ET.fromstring(z.read("content.xml"))
        styles = ET.fromstring(z.read("styles.xml"))
        definitions, faces, defaults = {}, {}, {}
        def normalized(raw):
            # Imported DOCX fonts may serialize as a direct fo:font-family
            # rather than a font-face declaration. Resolve at each style level
            # so a child's family replaces an inherited font-name reference.
            result = dict(raw)
            for suffix, name, family in (("latin", "style:font-name", "fo:font-family"),
                                         ("asian", "style:font-name-asian", "style:font-family-asian")):
                if q(name) in raw:
                    result["_font-" + suffix] = faces.get(raw[q(name)])
                if q(family) in raw:
                    result["_font-" + suffix] = raw[q(family)].strip("'\"")
            return result
        for root in (styles, content):
            for s in root.iter(q("style:style")):
                definitions[s.get(q("style:name"))] = s
            for f in root.iter(q("style:font-face")):
                faces[f.get(q("style:name"))] = f.get(q("svg:font-family"), "").strip("'\"")
            for s in root.iter(q("style:default-style")):
                t = s.find(q("style:text-properties"))
                if t is not None and s.get(q("style:family")) in ("text", "paragraph"):
                    defaults.update(t.attrib)
        def inherited(name, seen=()):
            assert name not in seen, "cyclic saved ODF style"
            if name not in definitions:
                assert name is None, "unknown saved ODF style"
                return {}
            s = definitions[name]
            result = inherited(s.get(q("style:parent-style-name")), seen + (name,))
            t = s.find(q("style:text-properties"))
            if t is not None:
                result.update(normalized(t.attrib))
            return result
        def visit(element, parent):
            effective = dict(parent)
            effective.update(inherited(element.get(q("text:style-name"))))
            if element.tag == q("text:s"):
                return [(" " * int(element.get(q("text:c"), "1")), effective)]
            parts = [(element.text, effective)] if element.text else []
            for child in element:
                parts += visit(child, effective)
                if child.tail:
                    parts.append((child.tail, effective))
            return parts
        for paragraph in content.find(q("office:body") + "/" + q("office:text")).iter(q("text:p")):
            parts = visit(paragraph, normalized(defaults))
            paragraphs.append("".join(t for t, _ in parts))
            for text, p in parts:
                if not text.strip():
                    continue
                assert p.get(q("fo:font-weight")) == "bold", "lost roundtrip bold"
                assert p.get(q("fo:font-style")) == "italic", "lost roundtrip italic"
                assert p.get(q("style:text-underline-style")) == "solid", "lost roundtrip underline"
                assert p.get(q("fo:font-size")) == "18.5pt", "lost roundtrip size"
                assert p.get("_font-latin") == "Liberation Mono", "lost roundtrip Latin font"
                if any('\u4e00' <= c <= '\u9fff' for c in text):
                    assert p.get("_font-asian") == "Liberation Mono", "lost roundtrip CJK font"
                runs.append(text)
assert paragraphs == expected, "saved text mismatch: " + repr(paragraphs)
assert runs, "no saved text checked"
print(json.dumps({"phase": phase, "paragraphs": paragraphs, "textRunsChecked": len(runs), "status": "PASS"}, ensure_ascii=False))
