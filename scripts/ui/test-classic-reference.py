#!/usr/bin/env python3
"""Pinned LibreOffice Classic layout provenance and generated-data checks."""

import csv
import importlib.util
import json
from pathlib import Path
import unittest


SCRIPT = Path(__file__).with_name("extract-classic-reference.py")
SPEC = importlib.util.spec_from_file_location("classic_reference", SCRIPT)
REFERENCE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(REFERENCE)
ROOT = REFERENCE.ROOT


def generated_data():
    source = (ROOT / "qml/ClassicReference.js").read_text()
    return json.loads(
        source.split("var data = ", 1)[1].strip().removesuffix(";")
    )


class ClassicReferenceTests(unittest.TestCase):
    def test_start_module_is_independent_of_writer(self):
        data = generated_data()
        source = data["sources"]["startMenu"]
        self.assertEqual(source["path"], "framework/uiconfig/startmodule/menubar/menubar.xml")
        self.assertEqual(source["sha256"],
                         "9661a4f6186af68726504471169ede46ffb89bccad15959aaf9343701e1910c6")
        file, tools, help = data["startMenu"]
        self.assertEqual([entry["uno"] for entry in (file, tools, help)],
                         [".uno:PickList", ".uno:ToolsMenu", ".uno:HelpMenu"])
        self.assertEqual([entry["uno"] for entry in file["children"]], [
            ".uno:AddDirect", ".uno:Open", ".uno:OpenRemote", ".uno:RecentFileList",
            "", ".uno:AutoPilotMenu", ".uno:TemplateMenu", "", ".uno:SignaturesMenu",
            "", ".uno:Quit",
        ])
        self.assertEqual(tools["children"][1]["label"], "Extensions...")
        self.assertEqual(help["children"][0]["uno"], ".uno:HelpIndex")
        self.assertTrue(all(not entry["registryId"] for root in data["startMenu"]
                            for entry in root["children"]))
        self.assertIn(".uno:CloseDoc", [entry["uno"] for entry in data["menu"][0]["children"]])

    def test_embedded_image_context_keeps_distinct_official_paths(self):
        data = generated_data()
        self.assertEqual(data["sources"]["imageContext"]["sha256"],
                         "6c79d8d85a6e3fad16598be861f6a2acf896e14d9471a51fc8345bdd4a8f64e4")
        rows = {row["uno"]: row for row in data["imageContext"]}
        self.assertEqual(rows[".uno:Copy"]["registryId"], "edit.copy")
        self.assertEqual(rows[".uno:ChangePicture"]["label"], "Replace...")
        self.assertEqual(rows[".uno:ChangePicture"]["registryId"], "writer.replaceImage")
        self.assertEqual(rows[".uno:InsertCaptionDialog"]["label"], "Insert Caption...")
        self.assertEqual(rows[".uno:InsertCaptionDialog"]["registryId"], "writer.insertTableCaption")
        self.assertEqual(rows[".uno:GraphicDialog"]["label"], "Properties...")
        self.assertEqual(rows[".uno:GraphicDialog"]["registryId"], "")
        self.assertLess(rows[".uno:ChangePicture"]["order"],
                        rows[".uno:InsertCaptionDialog"]["order"])

    def test_table_toolbar_groups_keep_official_order_and_visibility(self):
        data = generated_data()
        source = data["sources"]["table"]
        self.assertEqual(source["path"], "sw/uiconfig/swriter/toolbar/tableobjectbar.xml")
        self.assertEqual(source["sha256"], "5a36c02c012570ff184ec0b5668ca90e0c9ab3b60e125e73d12a7dda5bb00df8")
        entries = data["table"]
        end = next(i for i, item in enumerate(entries) if item["uno"] == ".uno:MergeCells")
        self.assertEqual([item["uno"] for item in entries[:end] if item["visible"]], [
            ".uno:InsertRowsBefore", ".uno:InsertRowsAfter", ".uno:InsertColumnsBefore",
            ".uno:InsertColumnsAfter", "", ".uno:DeleteRows", ".uno:DeleteColumns",
            ".uno:DeleteTable", "", ".uno:EntireCell", ".uno:SelectTable", "",
        ])
        self.assertEqual({item["uno"] for item in entries[:end] if not item["visible"]},
                         {".uno:EntireRow", ".uno:EntireColumn"})
        self.assertTrue(all(item["registryId"].startswith("writer.table")
                            for item in entries[:end] if item["visible"] and item["uno"]))
        visible_commands = [item["uno"] for item in entries[:end]
                            if item["visible"] and item["uno"]]
        self.assertEqual(data["tableDockCommands"], visible_commands + [
            ".uno:SplitCell", ".uno:SplitTable",
            ".uno:CellVertTop", ".uno:CellVertCenter", ".uno:CellVertBottom",
            ".uno:InsertCaptionDialog", ".uno:TableSort", ".uno:TableDialog",
        ])
        by_uno = {item["uno"]: item for item in entries if item["uno"]}
        self.assertEqual(by_uno[".uno:CellVertTop"]["registryId"], "writer.tableCellVertTop")
        self.assertEqual(by_uno[".uno:CellVertCenter"]["registryId"], "writer.tableCellVertCenter")
        self.assertEqual(by_uno[".uno:CellVertBottom"]["registryId"], "writer.tableCellVertBottom")
        self.assertEqual(by_uno[".uno:InsertCaptionDialog"]["registryId"], "writer.insertTableCaption")
        self.assertEqual(by_uno[".uno:TableSort"]["registryId"], "writer.tableSort")

    def test_frame_toolbar_source_and_primary_controls(self):
        data = generated_data()
        source = data["sources"]["frame"]
        self.assertEqual(source["path"], "sw/uiconfig/swriter/toolbar/frameobjectbar.xml")
        self.assertEqual(source["sha256"],
                         "5467bfd6dc49330fd3a9e8f9a8d30cfd0a7df2862c382b0d5ced1d9761a1823f")
        entries = data["frame"]
        visible = [item for item in entries if item["visible"] and not item["separator"]
                   and (item["uno"] in (".uno:AnchorMenu", ".uno:ObjectAlign")
                        or item["registryId"])]
        expected_unos = [
            ".uno:AnchorMenu", ".uno:WrapOff", ".uno:WrapOn",
            ".uno:WrapIdeal", ".uno:WrapLeft", ".uno:WrapRight", ".uno:WrapThrough",
            ".uno:ObjectAlign",
            ".uno:BringToFront", ".uno:ObjectForwardOne",
            ".uno:ObjectBackOne", ".uno:SendToBack",
        ]
        self.assertEqual([item["uno"] for item in visible], expected_unos)
        self.assertEqual(data["frameDockCommands"], expected_unos)
        self.assertTrue(all(item["registryId"].startswith("writer.imageWrap")
                            for item in visible[1:7]))
        self.assertEqual(visible[7]["uno"], ".uno:ObjectAlign")
        self.assertTrue(all(item["registryId"].startswith("writer.imageArrange")
                            for item in visible[8:]))
        hidden = next(item for item in entries if item["uno"] == ".uno:WrapContour")
        self.assertFalse(hidden["visible"])

    def test_text_context_source_is_pinned(self):
        manifest = json.loads(
            (ROOT / "docs/ui/official-reference-sources.json").read_text()
        )
        source = manifest["sources"]["textContext"]
        self.assertEqual(manifest["tag"], REFERENCE.TAG)
        self.assertEqual(
            REFERENCE.SOURCES["textContext"],
            "sw/uiconfig/swriter/popupmenu/text.xml",
        )
        self.assertEqual(source["path"], REFERENCE.SOURCES["textContext"])
        self.assertEqual(source["url"], REFERENCE.BASE + source["path"])
        self.assertEqual(
            source["sha256"],
            "ea6b116b94271e1aab836f27ceb27dc78c409cf82998a14b5ddae0231ad6517b",
        )

    def test_text_context_generated_structure(self):
        data = generated_data()
        entries = data["textContext"]
        self.assertEqual(data["tag"], REFERENCE.TAG)
        self.assertEqual(len(entries), 45)
        self.assertEqual(
            ["|" if entry["separator"] else entry["uno"] for entry in entries],
            [
                ".uno:NoBreak", "|", ".uno:Cut", ".uno:Copy", ".uno:Paste",
                ".uno:PasteSpecialMenu", "|", ".uno:UpdateCurIndex",
                ".uno:EditCurIndex", ".uno:RemoveTableOf", "|",
                ".uno:UpdateSelectedField", ".uno:ConvertSelectedField",
                ".uno:FieldDialog", ".uno:ContentControlProperties",
                ".uno:DeleteContentControl", ".uno:EditFootnote",
                ".uno:IndexEntryDialog", ".uno:AuthoritiesEntryDialog", "|",
                ".uno:FormatPaintbrush", ".uno:ResetAttributes",
                ".uno:CharacterMenu", ".uno:ParagraphMenu", ".uno:NumberingMenu",
                "|", ".uno:InsertAnnotation", ".uno:AcceptTrackedChange",
                ".uno:RejectTrackedChange", ".uno:ReinstateTrackedChange",
                ".uno:NextTrackedChange", ".uno:PreviousTrackedChange", "|",
                ".uno:OpenHyperlinkOnCursor", ".uno:EditHyperlink",
                ".uno:CopyHyperlinkLocation", ".uno:RemoveHyperlink",
                ".uno:OpenLocalURL", ".uno:OpenSmartTagMenuOnCursor",
                ".uno:ThesaurusFromContext", "|", ".uno:CurrentFootnoteDialog",
                ".uno:EditCurrentRegion", "|", ".uno:PageDialog",
            ],
        )
        by_uno = {entry["uno"]: entry for entry in entries if entry["uno"]}
        self.assertEqual(
            [child["uno"] for child in by_uno[".uno:PasteSpecialMenu"]["children"]],
            [".uno:PasteUnformatted", ".uno:PasteSpecial"],
        )
        self.assertEqual(len(by_uno[".uno:CharacterMenu"]["children"]), 7)
        self.assertEqual(len(by_uno[".uno:ParagraphMenu"]["children"]), 10)
        self.assertEqual(len(by_uno[".uno:NumberingMenu"]["children"]), 15)

    def test_inventory_contains_context_occurrences_and_registry_links(self):
        with (ROOT / "docs/ui/official-command-inventory.csv").open() as stream:
            rows = list(csv.DictReader(stream))
        context = [row for row in rows if row["region"] == "textContext"]
        image_copy, = [row for row in rows if row["region"] == "imageContext"
                       and row["uno"] == ".uno:Copy"]
        self.assertEqual(image_copy["registry_id"], "edit.copy")
        self.assertEqual(len([row for row in rows if row['region'] not in {'frame', 'imageContext', 'table', 'startMenu'}]), 917)
        self.assertEqual(len([row for row in rows if row['region'] == 'startMenu']), 42)
        self.assertEqual(len([row for row in rows if row['region'] == 'imageContext']), 52)
        self.assertEqual(len([row for row in rows if row['region'] == 'frame']), 39)
        table = [row for row in rows if row['region'] == 'table']
        self.assertEqual(len(table), 48)
        first_unsupported = next(i for i, row in enumerate(table) if row['uno'] == '.uno:MergeCells')
        connected_optional = [
            '.uno:SplitCell', '.uno:SplitTable',
            '.uno:CellVertTop', '.uno:CellVertCenter', '.uno:CellVertBottom',
            '.uno:InsertCaptionDialog', '.uno:TableSort', '.uno:TableDialog',
        ]
        self.assertEqual([row['uno'] for row in table[first_unsupported:]
                          if row['implementation'] == 'connected'],
                         connected_optional)
        self.assertTrue(all(row['implementation'] == 'not-implemented'
                            for row in table[first_unsupported:] if row['uno']
                            and row['uno'] not in set(connected_optional)))
        self.assertEqual(len(context), 79)
        self.assertEqual(
            {row["source"] for row in context},
            {REFERENCE.SOURCES["textContext"]},
        )
        registry = {
            row["uno"]: row["registry_id"]
            for row in context
            if row["registry_id"]
        }
        self.assertEqual(registry[".uno:EditCurIndex"],
                         "writer.editTableOfContents")
        self.assertEqual(registry[".uno:RemoveTableOf"],
                         "writer.removeTableOfContents")
        self.assertEqual(registry[".uno:ParagraphDialog"],
                         "writer.paragraphDialog")
        self.assertEqual(registry[".uno:ReinstateTrackedChange"],
                         "writer.reinstateTrackedChange")
        reinstate_menu = next(
            row for row in rows
            if row["region"] == "menu" and
            row["parent"] == "/.uno:EditMenu/.uno:ChangesMenu" and
            row["uno"] == ".uno:ReinstateTrackedChange"
        )
        self.assertEqual(reinstate_menu["registry_id"],
                         "writer.reinstateTrackedChange")
        self.assertEqual(reinstate_menu["implementation"], "connected")
        online_autoformat_menu = next(
            row for row in rows
            if row["region"] == "menu" and
            row["parent"] == "/.uno:ToolsMenu/.uno:AutoFormatMenu" and
            row["uno"] == ".uno:OnlineAutoFormat"
        )
        self.assertEqual(online_autoformat_menu["order"], "0")
        self.assertEqual(online_autoformat_menu["registry_id"],
                         "writer.onlineAutoFormat")
        self.assertEqual(online_autoformat_menu["implementation"], "connected")
        data = generated_data()
        while_typing = data["menu"][8]["children"][10]["children"][0]
        self.assertEqual(while_typing["uno"], ".uno:OnlineAutoFormat")
        self.assertEqual(while_typing["registryId"], "writer.onlineAutoFormat")
        format_columns = next(
            row for row in rows
            if row["region"] == "menu" and
            row["parent"] == "/.uno:FormatMenu" and
            row["uno"] == ".uno:FormatColumns"
        )
        self.assertEqual(format_columns["registry_id"],
                         "writer.pageColumns")
        self.assertEqual(format_columns["implementation"], "connected")
        align_text = {
            row["uno"]: row
            for row in rows
            if row["region"] == "menu" and
            row["parent"] == "/.uno:FormatMenu/.uno:TextAlign"
        }
        self.assertEqual(
            {uno: align_text[uno]["registry_id"] for uno in (
                ".uno:CommonAlignLeft",
                ".uno:CommonAlignHorizontalCenter",
                ".uno:CommonAlignRight",
                ".uno:CommonAlignJustified",
            )},
            {
                ".uno:CommonAlignLeft": "writer.alignLeft",
                ".uno:CommonAlignHorizontalCenter": "writer.alignCenter",
                ".uno:CommonAlignRight": "writer.alignRight",
                ".uno:CommonAlignJustified": "writer.alignJustify",
            },
        )
        self.assertTrue(all(
            align_text[uno]["implementation"] == "connected"
            for uno in (
                ".uno:CommonAlignLeft",
                ".uno:CommonAlignHorizontalCenter",
                ".uno:CommonAlignRight",
                ".uno:CommonAlignJustified",
            )
        ))
        # The vertical pseudo-slots align tables/objects rather than text
        # paragraphs in Writer.  They need a separate authoritative context
        # contract and must stay visible but disabled here.
        self.assertTrue(all(
            not align_text[uno]["registry_id"] and
            align_text[uno]["implementation"] == "not-implemented"
            for uno in (
                ".uno:CommonAlignTop",
                ".uno:CommonAlignVerticalCenter",
                ".uno:CommonAlignBottom",
            )
        ))
        self.assertEqual(registry[".uno:FontDialog"],
                         "writer.characterDialog")
        fullscreen = next(row for row in rows
                          if row["region"] == "menu" and
                          row["parent"] == "/.uno:ViewMenu" and
                          row["uno"] == ".uno:FullScreen")
        self.assertEqual(fullscreen["implementation"],
                         "qt-window-fullscreen")
        view_entries = {
            row["uno"]: row
            for row in rows
            if row["region"] == "menu" and
            row["parent"].startswith("/.uno:ViewMenu")
        }
        self.assertEqual(view_entries[".uno:AvailableToolbars"]["implementation"],
                         "qt-toolbar-visibility-menu")
        self.assertEqual(view_entries[".uno:HScroll"]["implementation"],
                         "qt-view-scrollbar-toggle")
        self.assertEqual(view_entries[".uno:VScroll"]["implementation"],
                         "qt-view-scrollbar-toggle")
        self.assertEqual(view_entries[".uno:ViewTrackChanges"]["registry_id"],
                         "writer.showTrackedChanges")
        self.assertEqual(view_entries[".uno:ViewTrackChanges"]["implementation"],
                         "connected-targeturl-alias")
        command_popup = next(row for row in rows
                             if row["region"] == "menu" and
                             row["parent"] == "/.uno:HelpMenu" and
                             row["uno"] == ".uno:CommandPopup")
        self.assertEqual(command_popup["implementation"],
                         "application-command-palette")
        about = next(row for row in rows
                     if row["region"] == "menu" and
                     row["parent"] == "/.uno:HelpMenu" and
                     row["uno"] == ".uno:About")
        self.assertEqual(about["implementation"],
                         "application-about-dialog")
        styles_entries = [row for row in rows
                          if row["uno"] == ".uno:DesignerDialog"]
        self.assertEqual(len(styles_entries), 2)
        self.assertEqual(
            {(row["region"], row["parent"], row["implementation"])
             for row in styles_entries},
            {
                ("menu", "/.uno:FormatStylesMenu",
                 "qt-styles-sidebar-deck"),
                ("format", "", "qt-styles-sidebar-deck"),
            },
        )
        arrange_expected = {
            ".uno:BringToFront": "writer.imageArrangeBringToFront",
            ".uno:ObjectForwardOne": "writer.imageArrangeForwardOne",
            ".uno:ObjectBackOne": "writer.imageArrangeBackOne",
            ".uno:SendToBack": "writer.imageArrangeSendToBack",
        }
        for region, parent in (
            ("menu", "/.uno:FormatMenu/.uno:ArrangeMenu"),
            ("imageContext", "/.uno:ArrangeFrameMenu"),
            ("frame", ""),
        ):
            subset = {row["uno"]: row for row in rows
                      if row["region"] == region and row["parent"] == parent
                      and row["uno"] in arrange_expected}
            self.assertEqual(set(subset), set(arrange_expected))
            for uno, cid in arrange_expected.items():
                self.assertEqual(subset[uno]["registry_id"], cid)
                self.assertEqual(subset[uno]["implementation"], "connected")
        for region, parent, submenu_uno in (
            ("menu", "/.uno:FormatMenu", ".uno:ArrangeMenu"),
            ("imageContext", "", ".uno:ArrangeFrameMenu"),
            ("frame", "", ".uno:ObjectAlign"),
            ("imageContext", "", ".uno:ObjectAlign"),
        ):
            submenu = next(row for row in rows
                           if row["region"] == region and row["parent"] == parent
                           and row["uno"] == submenu_uno)
            self.assertEqual(submenu["implementation"], "connected-action-submenu")
        align_expected = {
            ".uno:ObjectAlignLeft": "writer.imageAlignLeft",
            ".uno:AlignCenter": "writer.imageAlignCenter",
            ".uno:ObjectAlignRight": "writer.imageAlignRight",
            ".uno:AlignUp": "writer.imageAlignTop",
            ".uno:AlignMiddle": "writer.imageAlignMiddle",
            ".uno:AlignDown": "writer.imageAlignBottom",
        }
        align_subset = {row["uno"]: row for row in rows
                        if row["region"] == "imageContext"
                        and row["parent"] == "/.uno:ObjectAlign"
                        and row["uno"] in align_expected}
        self.assertEqual(set(align_subset), set(align_expected))
        for uno, cid in align_expected.items():
            self.assertEqual(align_subset[uno]["registry_id"], cid)
            self.assertEqual(align_subset[uno]["implementation"], "connected")

    def test_quick_styles_use_official_typed_targets(self):
        data = generated_data()
        styles = next(entry for entry in data["menu"]
                      if entry["uno"] == ".uno:FormatStylesMenu")["children"]
        targets = {
            entry["uno"]: (entry["styleName"], entry["styleFamily"])
            for entry in styles if "styleName" in entry
        }
        self.assertEqual(targets, {
            ".uno:TextBodyParaStyle": ("Text body", "ParagraphStyles"),
            ".uno:TitleParaStyle": ("Title", "ParagraphStyles"),
            ".uno:SubtitleParaStyle": ("Subtitle", "ParagraphStyles"),
            ".uno:Heading1ParaStyle": ("Heading 1", "ParagraphStyles"),
            ".uno:Heading2ParaStyle": ("Heading 2", "ParagraphStyles"),
            ".uno:Heading3ParaStyle": ("Heading 3", "ParagraphStyles"),
            ".uno:QuoteParaStyle": ("Quotations", "ParagraphStyles"),
            ".uno:PreformattedParaStyle":
                ("Preformatted Text", "ParagraphStyles"),
            ".uno:HorizontalLine":
                ("Horizontal Line", "ParagraphStyles"),
            ".uno:DefaultCharStyle": ("Standard", "CharacterStyles"),
            ".uno:EmphasisCharStyle": ("Emphasis", "CharacterStyles"),
            ".uno:StrongEmphasisCharStyle":
                ("Strong Emphasis", "CharacterStyles"),
            ".uno:QuoteCharStyle": ("Citation", "CharacterStyles"),
            ".uno:SourceCharStyle": ("Source Text", "CharacterStyles"),
        })
        # NumberingStyles has no typed catalogue/application contract in the
        # product yet and is not silently promoted by menu extraction.
        self.assertNotIn("styleName", next(
            entry for entry in styles if entry["uno"] == ".uno:BulletListStyle"))
        context_menus = {
            entry["uno"]: entry["children"]
            for entry in data["textContext"]
            if entry["uno"] in (".uno:CharacterMenu", ".uno:ParagraphMenu")
        }
        context_targets = {
            entry["uno"]: (entry["styleName"], entry["styleFamily"])
            for children in context_menus.values()
            for entry in children if "styleName" in entry
        }
        self.assertEqual(context_targets, {
            ".uno:DefaultCharStyle": ("Standard", "CharacterStyles"),
            ".uno:EmphasisCharStyle": ("Emphasis", "CharacterStyles"),
            ".uno:StrongEmphasisCharStyle":
                ("Strong Emphasis", "CharacterStyles"),
            ".uno:QuoteCharStyle": ("Citation", "CharacterStyles"),
            ".uno:SourceCharStyle": ("Source Text", "CharacterStyles"),
            ".uno:TextBodyParaStyle": ("Text body", "ParagraphStyles"),
            ".uno:Heading1ParaStyle": ("Heading 1", "ParagraphStyles"),
            ".uno:Heading2ParaStyle": ("Heading 2", "ParagraphStyles"),
            ".uno:Heading3ParaStyle": ("Heading 3", "ParagraphStyles"),
            ".uno:PreformattedParaStyle":
                ("Preformatted Text", "ParagraphStyles"),
        })
        # The context XML uses an identity with no pinned typed TargetURL.
        # Keep it visible but disabled instead of guessing a style parameter.
        self.assertNotIn("styleName", next(
            entry for entry in context_menus[".uno:ParagraphMenu"]
            if entry["uno"] == ".uno:QuotationsParStyle"))

        with (ROOT / "docs/ui/official-command-inventory.csv").open() as stream:
            rows = list(csv.DictReader(stream))
        implemented = [row for row in rows
                       if ((row["region"], row["parent"]) in
                           REFERENCE.STYLE_APPLY_PARENTS) and
                       row["implementation"] == "qt-native-style-application"]
        self.assertEqual(len(implemented), 24)
        self.assertEqual(
            {(row["region"], row["parent"], row["uno"])
             for row in implemented},
            {("menu", "/.uno:FormatStylesMenu", uno) for uno in targets}
            | {("textContext", "/.uno:CharacterMenu", uno)
               for uno in context_targets
               if context_targets[uno][1] == "CharacterStyles"}
            | {("textContext", "/.uno:ParagraphMenu", uno)
               for uno in context_targets
               if context_targets[uno][1] == "ParagraphStyles"},
        )

    def test_new_menu_uses_pinned_dynamic_source(self):
        data = generated_data()
        entries = data["newMenu"]
        self.assertEqual(len(entries), 15)
        self.assertEqual(
            ["|" if entry["separator"] else entry["uno"]
             for entry in entries],
            [
                "private:factory/swriter", "private:factory/scalc",
                "private:factory/simpress?slot=6686",
                "private:factory/sdraw", "private:factory/smath",
                "private:factory/sdatabase?Interactive", "|",
                "private:factory/swriter/web",
                "private:factory/swriter?slot=21053", "|",
                "private:factory/swriter?slot=21051",
                "private:factory/swriter?slot=21052", "|",
                "private:factory/swriter/GlobalDocument", ".uno:NewDoc",
            ],
        )
        self.assertTrue(entries[0]["newWriterDocument"])
        self.assertFalse(any(entry.get("newWriterDocument", False)
                             for entry in entries[1:]))
        source = data["sources"]["newMenu"]
        self.assertEqual(source["path"], REFERENCE.SOURCES["newMenu"])

    def test_table_size_menu_connects_distribute_rows_only(self):
        data = generated_data()
        table_menu = data["menu"][6]
        self.assertEqual(table_menu["uno"], ".uno:TableMenu")
        size_menu = table_menu["children"][4]
        self.assertEqual(size_menu["uno"], ".uno:TableAutoFitMenu")
        distribute_rows = size_menu["children"][3]
        distribute_columns = size_menu["children"][8]
        merge_table = table_menu["children"][8]
        self.assertEqual(distribute_rows["uno"], ".uno:DistributeRows")
        self.assertEqual(distribute_rows["registryId"], "writer.tableDistributeRows")
        self.assertEqual(distribute_columns["uno"], ".uno:DistributeColumns")
        self.assertEqual(distribute_columns["registryId"], "")
        self.assertEqual(merge_table["uno"], ".uno:MergeTable")
        self.assertEqual(merge_table["registryId"], "")
        dock_unos = set(data["tableDockCommands"])
        self.assertNotIn(".uno:DistributeRows", dock_unos)
        self.assertNotIn(".uno:DistributeColumns", dock_unos)
        self.assertNotIn(".uno:MergeTable", dock_unos)
        self.assertNotIn(".uno:OptimizeTable", dock_unos)

        with (ROOT / "docs/ui/official-command-inventory.csv").open() as stream:
            rows = list(csv.DictReader(stream))
        size_rows = {
            (row["order"], row["uno"]): row
            for row in rows
            if row["region"] == "menu" and
            row["parent"] == "/.uno:TableMenu/.uno:TableAutoFitMenu"
        }
        self.assertEqual(size_rows[("3", ".uno:DistributeRows")]["registry_id"],
                         "writer.tableDistributeRows")
        self.assertEqual(size_rows[("3", ".uno:DistributeRows")]["implementation"],
                         "connected")
        self.assertEqual(size_rows[("8", ".uno:DistributeColumns")]["registry_id"], "")
        self.assertEqual(size_rows[("8", ".uno:DistributeColumns")]["implementation"],
                         "not-implemented")
        merge_row = next(
            row for row in rows
            if row["region"] == "menu" and
            row["parent"] == "/.uno:TableMenu" and
            row["order"] == "8" and
            row["uno"] == ".uno:MergeTable"
        )
        self.assertEqual(merge_row["registry_id"], "")
        self.assertEqual(merge_row["implementation"], "not-implemented")
        optimize_row = next(
            row for row in rows
            if row["region"] == "table" and
            row["order"] == "18" and
            row["uno"] == ".uno:OptimizeTable"
        )
        self.assertEqual(optimize_row["registry_id"], "")
        self.assertEqual(optimize_row["implementation"], "not-implemented")


if __name__ == "__main__":
    unittest.main()
