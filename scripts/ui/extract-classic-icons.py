#!/usr/bin/env python3
"""Extract original, pinned Colibre SVGs for Classic command surfaces.

Reads a verified local Core installation; no network, engine or registry changes.
Alias resolution follows the installed icon archive's links.txt, not UNO guesses.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import zipfile

BUILD = "f48bd21eb74b0791477f054da186b072e103d642"
RELEASE_BUILD = "8ca8d55c161d602844f5428fa4b58097424e324e"
VALIDATED_BUILDS = (BUILD, RELEASE_BUILD)
TAG = "libreoffice-25.8.3.2"
ROOT = Path(__file__).resolve().parents[2]
FIELDS = {".uno:StyleApply", ".uno:CharFontName", ".uno:FontHeight"}
DEFAULT_HIDDEN_ICONS = {
    "standard": {".uno:SpellOnline"},
    "format": set(),
    "frame": set(),
    "table": set(),
    "changes": set(),
}
# Official Text Properties controls which reuse the formatting command icon
# pack but are not present in Writer's default Formatting toolbar inventory.
FORMAT_SIDEBAR_ICONS = (".uno:Grow", ".uno:Shrink")
SIDEBAR_DECKS = (
    ("PropertyDeck", "Properties", 100,
     "sfx2/res/symphony/sidebar-property-large.svg"),
    ("StyleListDeck", "Styles", 200,
     "sfx2/res/symphony/sidebar-style-large.svg"),
    ("GalleryDeck", "Gallery", 300,
     "sfx2/res/symphony/sidebar-gallery-large.svg"),
    ("NavigatorDeck", "Navigator", 400,
     "sfx2/res/symphony/sidebar-navigator-large.svg"),
    ("WriterPageDeck", "Page", 500, "cmd/lc_adddirect.svg"),
    ("InspectorDeck", "Style Inspector", 600, "cmd/lc_inspectordeck.svg"),
    ("SwManageChangesDeck", "Manage Changes", 600,
     "cmd/lc_trackchangesbar.svg"),
    ("CommentsDeck", "Comments", 900, "cmd/lc_showannotations.svg"),
    ("A11yCheckDeck", "Accessibility Check", 900,
     "sfx2/res/symphony/sidebar-a11y-large.svg"),
    ("FindDeck", "Find", 1000, "cmd/lc_recsearch.svg"),
)
SIDEBAR_MENU = ("SidebarMenu", "Sidebar settings", "sfx2/res/menu.svg")
STYLE_FAMILIES = (
    ("Paragraph", "Paragraph Styles", 2, "sw/res/sf01.svg"),
    ("Character", "Character Styles", 1, "sw/res/sf02.svg"),
    ("Frame", "Frame Styles", 3, "sw/res/sf03.svg"),
    ("Page", "Page Styles", 4, "sw/res/sf04.svg"),
    ("List", "List Styles", 5, "sw/res/sf05.svg"),
    ("Table", "Table Styles", 6, "sw/res/sf06.svg"),
)
VIEW_LAYOUT_ICONS = (
    ("single", "emptypage.png"),
    ("single-active", "emptypage_a.png"),
    ("automatic", "twopages.png"),
    ("automatic-active", "twopages_a.png"),
    ("book", "doublepage.png"),
    ("book-active", "doublepage_a.png"),
)
SELECTION_MODE_ICONS = (
    ("standard", "standard-selection.png"),
    ("extending", "extending-selection.png"),
    ("adding", "adding-selection.png"),
    ("block", "block-selection.png"),
)
SHELL_ICONS = (
    (".uno:FullScreen", "Full Screen", "cmd/sc_fullscreen.svg"),
)


def resolve_alias(requested, links):
    resolved, chain = requested, []
    while resolved in links:
        if resolved in chain:
            raise ValueError(f"Icon alias cycle: {chain}")
        chain.append(resolved)
        resolved = links[resolved]
    return resolved, chain


BUILDID_LINE_RE = re.compile(r"\Abuildid=([0-9a-f]{40})\Z")
ANY_BUILDID_RE = re.compile(r"^\s*buildid\s*=", re.IGNORECASE)
SECTION_HEADER_RE = re.compile(r"\A\[([^\[\]\r\n]+)\]\Z")


def parse_versionrc_buildid(text):
    section = None
    matches = []
    for line in text.replace("\r\n", "\n").split("\n"):
        if line.lstrip().startswith("["):
            header = SECTION_HEADER_RE.match(line)
            section = header.group(1) if header else None
            continue
        if ANY_BUILDID_RE.match(line):
            strict = BUILDID_LINE_RE.match(line)
            if section != "Version" or not strict:
                return None
            matches.append(strict.group(1))
    if len(matches) != 1:
        return None
    return matches[0]


def sha(data):
    return hashlib.sha256(data).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    args = parser.parse_args()
    version = (args.runtime / "program/versionrc").read_text(encoding="utf-8")
    runtime_build = parse_versionrc_buildid(version)
    if runtime_build not in VALIDATED_BUILDS:
        parser.error("Core build does not match a verified 25.8.3.2 reference")
    data = json.loads((ROOT / "qml/ClassicReference.js").read_text()
                      .split("var data = ", 1)[1].strip().removesuffix(";"))
    regions = {}
    for region, expected in (("standard", 33), ("format", 25),
                             ("changes", 16), ("frame", 12), ("table", 12)):
        entries = [e for e in data[region]
                   if (e["visible"] or e["uno"] in DEFAULT_HIDDEN_ICONS[region])
                   and not e.get("separator") and e["uno"] not in FIELDS]
        if region == "frame":
            entries = [entry for entry in entries
                       if entry["uno"] in data["frameDockCommands"]]
        if region == "table":
            entries = [entry for entry in entries
                       if entry["uno"] in data["tableDockCommands"]]
        if len(entries) != expected:
            parser.error(f"Unexpected {region} icon inventory: {len(entries)}")
        if region == "format":
            entries.extend({"uno": uno} for uno in FORMAT_SIDEBAR_ICONS)
        regions[region] = {"entries": entries, "mapping": {}, "manifest": {
            "tag": TAG, "runtimeBuild": runtime_build, "region": region,
            "logicalIconSize": 16, "packs": {}, "icons": []}}
    sidebar = {"mapping": {}, "manifest": {
        "tag": TAG, "runtimeBuild": runtime_build, "region": "sidebar",
        "logicalIconSize": 18,
        "source": "officecfg/registry/data/org/openoffice/Office/UI/Sidebar.xcu",
        "packs": {}, "icons": [],
        "panelMoreOptions": {
            "sourceUrl": f"https://github.com/LibreOffice/core/blob/{TAG}/sfx2/uiconfig/ui/panel.ui",
            "logicalIconSize": 11, "icons": []}}}
    style_families = {"mapping": {}, "manifest": {
        "tag": TAG, "runtimeBuild": runtime_build,
        "region": "sidebar-style-families", "logicalIconSize": 16,
        "sources": [
            "sw/source/uibase/app/swmodule.cxx",
            "sw/inc/bitmaps.hlst",
            "sfx2/uiconfig/ui/templatepanel.ui",
        ],
        "packs": {}, "icons": []}}
    view_layout = {"manifest": {
        "tag": TAG, "runtimeBuild": runtime_build,
        "region": "writer-statusbar-view-layout", "logicalIconSize": 16,
        "officialStructure": {
            "path": "sw/uiconfig/swriter/statusbar/statusbar.xml",
            "sha256": "82952a34e48945d7aa11e17d1e40c1ec9cb555c4a31985fb5b647b578a1a4b67",
            "sourceUrl": f"https://github.com/LibreOffice/core/blob/{TAG}/sw/uiconfig/swriter/statusbar/statusbar.xml"},
        "officialBehavior": {
            "path": "sw/source/uibase/utlui/viewlayoutctrl.cxx",
            "sha256": "86de77721a612c57856667d4f989c16f5bfab363fbe38b84effa97989bef1d62",
            "sourceUrl": f"https://github.com/LibreOffice/core/blob/{TAG}/sw/source/uibase/utlui/viewlayoutctrl.cxx"},
        "typedContract": {
            "path": "sw/sdi/swriter.sdi",
            "sha256": "cb79aba1f611db2485557d8c57df89a93ebd3b6fcb16f08799cee69792f9bbcf",
            "sourceUrl": f"https://github.com/LibreOffice/core/blob/{TAG}/sw/sdi/swriter.sdi"},
        "packs": {}, "icons": []}}
    selection_mode = {"manifest": {
        "tag": TAG, "runtimeBuild": runtime_build,
        "region": "writer-statusbar-selection-mode", "logicalIconSize": 16,
        "officialStructure": {
            "path": "sw/uiconfig/swriter/statusbar/statusbar.xml",
            "sha256": "82952a34e48945d7aa11e17d1e40c1ec9cb555c4a31985fb5b647b578a1a4b67",
            "sourceUrl": f"https://github.com/LibreOffice/core/blob/{TAG}/sw/uiconfig/swriter/statusbar/statusbar.xml"},
        "officialBehavior": {
            "path": "svx/source/stbctrls/selctrl.cxx",
            "sha256": "fdff9fbcac8f569a8c6b16e009e858f71281a92d0001e1a94d8aadfacb5d33ec",
            "sourceUrl": f"https://github.com/LibreOffice/core/blob/{TAG}/svx/source/stbctrls/selctrl.cxx"},
        "officialMenu": {
            "path": "svx/uiconfig/ui/selectionmenu.ui",
            "sha256": "43ba47d31272b8343f38408930a58e338ec0ca948bb129d24e95e3a386df7584",
            "sourceUrl": f"https://github.com/LibreOffice/core/blob/{TAG}/svx/uiconfig/ui/selectionmenu.ui"},
        "typedContract": {
            "path": "sw/sdi/swriter.sdi",
            "sha256": "cb79aba1f611db2485557d8c57df89a93ebd3b6fcb16f08799cee69792f9bbcf",
            "sourceUrl": f"https://github.com/LibreOffice/core/blob/{TAG}/sw/sdi/swriter.sdi"},
        "packs": {}, "icons": []}}
    shell = {"mapping": {}, "manifest": {
        "tag": TAG, "runtimeBuild": runtime_build,
        "region": "writer-classic-shell", "logicalIconSize": 16,
        "officialStructure": {
            "path": "sw/uiconfig/swriter/toolbar/fullscreenbar.xml",
            "sha256": "02866b29edb539552932283cc6a2781929acd78c9389a86c72e7328be558cbba",
            "sourceUrl": f"https://github.com/LibreOffice/core/blob/{TAG}/sw/uiconfig/swriter/toolbar/fullscreenbar.xml"},
        "packs": {}, "icons": []}}
    assets = {}
    for mode, theme in (("light", "colibre_svg"), ("dark", "colibre_dark_svg")):
        pack = args.runtime / f"share/config/images_{theme}.zip"
        with zipfile.ZipFile(pack) as archive:
            links_data = archive.read("links.txt")
            links = dict(line.split() for line in links_data.decode().splitlines()
                         if len(line.split()) == 2)
            for region in regions.values():
                region["manifest"]["packs"][mode] = {
                    "file": pack.name, "sha256": sha(pack.read_bytes()),
                    "linksSha256": sha(links_data)}
                for entry in region["entries"]:
                    stem = entry["uno"].split(":", 1)[1].lower()
                    requested = f"cmd/sc_{stem}.svg"
                    resolved, chain = resolve_alias(requested, links)
                    content = archive.read(resolved)  # Missing icons fail closed.
                    target = ROOT / f"qml/assets/classic/colibre/{mode}/{stem}.svg"
                    assets[target] = content
                    region["mapping"][entry["uno"]] = stem
                    region["manifest"]["icons"].append({
                        "uno": entry["uno"], "mode": mode,
                        "requested": requested, "resolved": resolved,
                        "aliases": chain, "sha256": sha(content),
                        "asset": target.relative_to(ROOT).as_posix(),
                        "sourceUrl": f"https://github.com/LibreOffice/core/blob/{TAG}/"
                                     f"icon-themes/{theme}/{resolved}"})
            sidebar["manifest"]["packs"][mode] = {
                "file": pack.name, "sha256": sha(pack.read_bytes()),
                "linksSha256": sha(links_data)}
            for identifier, title, requested in (SIDEBAR_MENU,) + tuple(
                    (identifier, title, requested)
                    for identifier, title, _order, requested in SIDEBAR_DECKS):
                resolved, chain = resolve_alias(requested, links)
                content = archive.read(resolved)
                stem = "sidebar-" + identifier.lower()
                target = ROOT / f"qml/assets/classic/colibre/{mode}/{stem}.svg"
                assets[target] = content
                sidebar["mapping"][identifier] = stem
                sidebar["manifest"]["icons"].append({
                    "id": identifier, "title": title, "mode": mode,
                    "requested": requested, "resolved": resolved,
                    "aliases": chain, "sha256": sha(content),
                    "asset": target.relative_to(ROOT).as_posix(),
                    "sourceUrl": f"https://github.com/LibreOffice/core/blob/{TAG}/"
                                 f"icon-themes/{theme}/{resolved}"})
            shell["manifest"]["packs"][mode] = {
                "file": pack.name, "sha256": sha(pack.read_bytes()),
                "linksSha256": sha(links_data)}
            for uno, title, requested in SHELL_ICONS:
                resolved, chain = resolve_alias(requested, links)
                content = archive.read(resolved)
                stem = uno.split(":", 1)[1].lower()
                target = ROOT / f"qml/assets/classic/colibre/{mode}/{stem}.svg"
                assets[target] = content
                shell["mapping"][uno] = stem
                shell["manifest"]["icons"].append({
                    "uno": uno, "title": title, "mode": mode,
                    "requested": requested, "resolved": resolved,
                    "aliases": chain, "sha256": sha(content),
                    "asset": target.relative_to(ROOT).as_posix(),
                    "sourceUrl": f"https://github.com/LibreOffice/core/blob/{TAG}/"
                                 f"icon-themes/{theme}/{resolved}"})
            style_families["manifest"]["packs"][mode] = {
                "file": pack.name, "sha256": sha(pack.read_bytes()),
                "linksSha256": sha(links_data)}
            for identifier, title, family_id, requested in STYLE_FAMILIES:
                resolved, chain = resolve_alias(requested, links)
                content = archive.read(resolved)
                stem = "style-family-" + identifier.lower()
                target = ROOT / f"qml/assets/classic/colibre/{mode}/{stem}.svg"
                assets[target] = content
                style_families["mapping"][identifier] = stem
                style_families["manifest"]["icons"].append({
                    "id": identifier, "title": title,
                    "familyId": family_id, "mode": mode,
                    "requested": requested, "resolved": resolved,
                    "aliases": chain, "sha256": sha(content),
                    "asset": target.relative_to(ROOT).as_posix(),
                    "sourceUrl": f"https://github.com/LibreOffice/core/blob/{TAG}/"
                                 f"icon-themes/{theme}/{resolved}"})
    for mode, theme in (("light", "colibre"),
                        ("dark", "colibre_dark")):
        pack = args.runtime / f"share/config/images_{theme}.zip"
        with zipfile.ZipFile(pack) as archive:
            requested = "sfx2/res/symphony/morebutton.png"
            content = archive.read(requested)
            target = ROOT / f"qml/assets/classic/colibre/{mode}/sidebar-more-options.png"
            assets[target] = content
            sidebar["manifest"]["panelMoreOptions"]["icons"].append({
                "mode": mode, "pack": pack.name, "packSha256": sha(pack.read_bytes()),
                "requested": requested, "sha256": sha(content),
                "asset": target.relative_to(ROOT).as_posix(),
                "sourceUrl": f"https://github.com/LibreOffice/core/blob/{TAG}/icon-themes/{theme}/{requested}"})
            view_layout["manifest"]["packs"][mode] = {
                "file": pack.name, "sha256": sha(pack.read_bytes())}
            selection_mode["manifest"]["packs"][mode] = {
                "file": pack.name, "sha256": sha(pack.read_bytes())}
            for state, name in VIEW_LAYOUT_ICONS:
                requested = f"sw/res/{name}"
                content = archive.read(requested)
                target = ROOT / (
                    f"qml/assets/classic/colibre/{mode}/view-layout-{name}")
                assets[target] = content
                view_layout["manifest"]["icons"].append({
                    "state": state, "mode": mode,
                    "requested": requested, "sha256": sha(content),
                    "asset": target.relative_to(ROOT).as_posix(),
                    "sourceUrl": f"https://github.com/LibreOffice/core/blob/{TAG}/"
                                 f"icon-themes/{theme}/{requested}"})
            for state, name in SELECTION_MODE_ICONS:
                requested = f"svx/res/{name}"
                content = archive.read(requested)
                target = ROOT / (
                    f"qml/assets/classic/colibre/{mode}/selection-mode-{name}")
                assets[target] = content
                selection_mode["manifest"]["icons"].append({
                    "state": state, "mode": mode,
                    "requested": requested, "sha256": sha(content),
                    "asset": target.relative_to(ROOT).as_posix(),
                    "sourceUrl": f"https://github.com/LibreOffice/core/blob/{TAG}/"
                                 f"icon-themes/{theme}/{requested}"})
    # Validate both packs and inventories before touching output files.
    for target, content in assets.items():
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(content)  # Original bytes, no recoloring.
    for region, filename in (("standard", "classic-icon-sources.json"),
                             ("format", "classic-format-icon-sources.json"),
                             ("changes", "classic-changes-icon-sources.json"),
                             ("frame", "classic-frame-icon-sources.json"),
                             ("table", "classic-table-icon-sources.json")):
        (ROOT / "docs/ui" / filename).write_text(
            json.dumps(regions[region]["manifest"], indent=2) + "\n")
    (ROOT / "docs/ui/classic-sidebar-icon-sources.json").write_text(
        json.dumps(sidebar["manifest"], indent=2) + "\n")
    (ROOT / "docs/ui/classic-style-family-icon-sources.json").write_text(
        json.dumps(style_families["manifest"], indent=2) + "\n")
    (ROOT / "docs/ui/classic-view-layout-icon-sources.json").write_text(
        json.dumps(view_layout["manifest"], indent=2) + "\n")
    (ROOT / "docs/ui/classic-selection-mode-icon-sources.json").write_text(
        json.dumps(selection_mode["manifest"], indent=2) + "\n")
    (ROOT / "docs/ui/classic-shell-icon-sources.json").write_text(
        json.dumps(shell["manifest"], indent=2) + "\n")
    (ROOT / "qml/ClassicIcons.js").write_text(
        ".pragma library\n// Generated by scripts/ui/extract-classic-icons.py; "
        "see docs/ui/classic-icon-sources.json.\nvar standard = "
        + json.dumps(regions["standard"]["mapping"], indent=2) + ";\n"
        + "var formatting = " + json.dumps(regions["format"]["mapping"], indent=2)
        + ";\nvar changes = " + json.dumps(regions["changes"]["mapping"], indent=2)
        + ";\nvar frame = " + json.dumps(regions["frame"]["mapping"], indent=2)
        + ";\nvar table = " + json.dumps(regions["table"]["mapping"], indent=2)
        + ";\nvar shell = " + json.dumps(shell["mapping"], indent=2)
        + ";\n")
    (ROOT / "qml/ClassicSidebar.js").write_text(
        ".pragma library\n// Generated by scripts/ui/extract-classic-icons.py; "
        "see docs/ui/classic-sidebar-icon-sources.json.\nvar menuIcon = "
        + json.dumps(sidebar["mapping"][SIDEBAR_MENU[0]])
        + ';\nvar panelOptionsIcon = "sidebar-more-options";\nvar decks = '
        + json.dumps([
            {"id": identifier, "title": title, "orderIndex": order,
             "icon": sidebar["mapping"][identifier]}
            for identifier, title, order, _requested in SIDEBAR_DECKS
        ], indent=2) + ";\nvar styleFamilies = "
        + json.dumps([
            {"id": identifier, "title": title, "familyId": family_id,
             "icon": style_families["mapping"][identifier]}
            for identifier, title, family_id, _requested in STYLE_FAMILIES
        ], indent=2) + ";\n")
    print("Extracted 33 Standard (32 default-visible) + 25 Formatting + 16 Changes icons "
          "+ 10 Sidebar deck icons, its menu icon and 6 Styles family icons "
          "+ 6 ViewLayout and 4 SelectionMode status assets in each color mode; "
          "three selector fixtures retain text")


if __name__ == "__main__":
    main()
