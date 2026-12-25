#!/usr/bin/env python3
"""Generate self-owned Writer fixtures; never inspect personal documents."""
import argparse
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED, ZIP_STORED
p = argparse.ArgumentParser()
p.add_argument('output', type=Path)
args = p.parse_args()
args.output.mkdir(parents=True, exist_ok=True)
paragraphs = []
for page in range(1, 9):
    paragraphs.append(f'<text:p text:style-name="PageStart">Architecture validation — page {page}</text:p>')
    for line in range(18):
        paragraphs.append(f'<text:p>LibreOffice Modern real document tile rendering. Page {page}, line {line+1}. 中文输入验证。</text:p>')
content = '''<?xml version="1.0" encoding="UTF-8"?>
<office:document-content xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0" xmlns:text="urn:oasis:names:tc:opendocument:xmlns:text:1.0" xmlns:style="urn:oasis:names:tc:opendocument:xmlns:style:1.0" xmlns:fo="urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0" office:version="1.3">
<office:automatic-styles><style:style style:name="PageStart" style:family="paragraph"><style:paragraph-properties fo:break-before="page"/></style:style></office:automatic-styles><office:body><office:text>''' + ''.join(paragraphs) + '</office:text></office:body></office:document-content>'
manifest = '''<?xml version="1.0"?><manifest:manifest xmlns:manifest="urn:oasis:names:tc:opendocument:xmlns:manifest:1.0" manifest:version="1.3"><manifest:file-entry manifest:full-path="/" manifest:media-type="application/vnd.oasis.opendocument.text"/><manifest:file-entry manifest:full-path="content.xml" manifest:media-type="text/xml"/></manifest:manifest>'''
with ZipFile(args.output/'多页 validation.odt', 'w', ZIP_DEFLATED) as z:
    z.writestr('mimetype', 'application/vnd.oasis.opendocument.text', compress_type=ZIP_STORED)
    z.writestr('content.xml', content)
    z.writestr('META-INF/manifest.xml', manifest)

# Same page geometry and tile grid, but different page-one text pixels for
# the helper-restart frame oracle.
recovery_content = content.replace(
    'Architecture validation — page 1', 'Architecture rendering! — page 1'
).replace('real document tile rendering. Page 1',
          'fresh document tile painting. Page 1')
with ZipFile(args.output/'helper recovery rendering.odt', 'w', ZIP_DEFLATED) as z:
    z.writestr('mimetype', 'application/vnd.oasis.opendocument.text', compress_type=ZIP_STORED)
    z.writestr('content.xml', recovery_content)
    z.writestr('META-INF/manifest.xml', manifest)

# Empty Writer fixture for no-op editing tests, owned by this repository.
with ZipFile(args.output/'blank validation.odt', 'w', ZIP_DEFLATED) as z:
    z.writestr('mimetype', 'application/vnd.oasis.opendocument.text', compress_type=ZIP_STORED)
    z.writestr('content.xml', content[:content.index('<office:body>')] + '<office:body><office:text><text:p/></office:text></office:body></office:document-content>')
    z.writestr('META-INF/manifest.xml', manifest)

# Controlled image/table content for invalidation and reflow regression.
# Writer's own LoadReadonly document setting, rather than Unix permissions
# (which the headless loader need not treat as IsLoadReadonly).
settings = '''<?xml version="1.0"?><office:document-settings xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0" xmlns:config="urn:oasis:names:tc:opendocument:xmlns:config:1.0" xmlns:ooo="http://openoffice.org/2004/office" office:version="1.3"><office:settings><config:config-item-set config:name="ooo:configuration-settings"><config:config-item config:name="LoadReadonly" config:type="boolean">true</config:config-item></config:config-item-set></office:settings></office:document-settings>'''
# Same controlled eight-page body, with actual native LoadReadonly configuration.
with ZipFile(args.output/'readonly multi-page.odt', 'w', ZIP_DEFLATED) as z:
    z.writestr('mimetype', 'application/vnd.oasis.opendocument.text', compress_type=ZIP_STORED)
    z.writestr('content.xml', content)
    z.writestr('settings.xml', settings)
    z.writestr('META-INF/manifest.xml', manifest.replace('</manifest:manifest>', '<manifest:file-entry manifest:full-path="settings.xml" manifest:media-type="text/xml"/></manifest:manifest>'))

# Page 2 is automatically blank so the right-page chapter starts on physical
# page 3. The PDF filter skips that blank by default, even in page-range mode.
pdf_range_content = content[:content.index('<office:automatic-styles>')] + '''<office:automatic-styles>
<style:style style:name="OddStart" style:family="paragraph" style:master-page-name="RightOnly">
<style:paragraph-properties fo:break-before="page" style:page-number="3"/>
</style:style>
</office:automatic-styles><office:body><office:text>
<text:p>First physical page</text:p>
<text:p text:style-name="OddStart">Right-page chapter starts here</text:p>
</office:text></office:body></office:document-content>'''
pdf_range_styles = '''<office:document-styles
 xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0"
 xmlns:style="urn:oasis:names:tc:opendocument:xmlns:style:1.0"
 xmlns:fo="urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0" office:version="1.3">
 <office:automatic-styles>
   <style:page-layout style:name="Normal"><style:page-layout-properties fo:page-width="21cm" fo:page-height="29.7cm" fo:margin="2cm"/></style:page-layout>
   <style:page-layout style:name="Odd" style:page-usage="right"><style:page-layout-properties fo:page-width="21cm" fo:page-height="29.7cm" fo:margin="2cm"/></style:page-layout>
 </office:automatic-styles>
 <office:master-styles>
   <style:master-page style:name="Standard" style:page-layout-name="Normal"/>
   <style:master-page style:name="RightOnly" style:page-layout-name="Odd"/>
 </office:master-styles>
</office:document-styles>'''
with ZipFile(args.output/'readonly pdf page range.odt', 'w', ZIP_DEFLATED) as z:
    z.writestr('mimetype', 'application/vnd.oasis.opendocument.text', compress_type=ZIP_STORED)
    z.writestr('content.xml', pdf_range_content)
    z.writestr('settings.xml', settings)
    z.writestr('styles.xml', pdf_range_styles)
    extra = ''.join(f'<manifest:file-entry manifest:full-path="{name}" manifest:media-type="text/xml"/>'
                    for name in ('settings.xml', 'styles.xml'))
    z.writestr('META-INF/manifest.xml', manifest.replace(
        '</manifest:manifest>', extra + '</manifest:manifest>'))

# Text from File must check page styles before Writer can clear its Undo stack.
for variant in ('header', 'footer', 'malformed'):
    styles = pdf_range_styles.replace(
        'office:version="1.3"',
        'xmlns:text="urn:oasis:names:tc:opendocument:xmlns:text:1.0" office:version="1.3"')
    if variant == 'malformed':
        styles = styles.removesuffix('</office:document-styles>')
    else:
        styles = styles.replace(
            'style:name="RightOnly" style:page-layout-name="Odd"/>',
            'style:name="RightOnly" style:page-layout-name="Odd">'
            f'<style:{variant}><text:p>Controlled imported page {variant}</text:p>'
            f'</style:{variant}></style:master-page>')
    with ZipFile(args.output/f'import page-style {variant}.odt', 'w', ZIP_DEFLATED) as z:
        z.writestr('mimetype', 'application/vnd.oasis.opendocument.text', compress_type=ZIP_STORED)
        z.writestr('content.xml', pdf_range_content)
        z.writestr('styles.xml', styles)
        z.writestr('META-INF/manifest.xml', manifest.replace(
            '</manifest:manifest>',
            '<manifest:file-entry manifest:full-path="styles.xml" manifest:media-type="text/xml"/></manifest:manifest>'))

with ZipFile(args.output/'readonly validation.odt', 'w', ZIP_DEFLATED) as z:
    z.writestr('mimetype', 'application/vnd.oasis.opendocument.text', compress_type=ZIP_STORED)
    z.writestr('content.xml', content)
    z.writestr('settings.xml', settings)
    z.writestr('META-INF/manifest.xml', manifest.replace('</manifest:manifest>', '<manifest:file-entry manifest:full-path="settings.xml" manifest:media-type="text/xml"/></manifest:manifest>'))

# Exact bookmark-navigation fixtures.  Range bookmarks expose their current
# identity through the public .uno:Bookmark query; collapsed point bookmarks
# deliberately exercise the weaker, movement-observed LOK postcondition used
# by Writer 25.8.3.2.  Both remain controlled repository-owned content.
bookmark_names = {
    1: ('LM First α', 3),
    4: ('LM Middle 中文', 13),
    8: ('LM Last % mark', 26),
}

def bookmark_content(point):
    marked = content
    for page, (name, offset) in bookmark_names.items():
        body = f'Architecture validation — page {page}'
        needle = f'<text:p text:style-name="PageStart">{body}</text:p>'
        if point:
            replacement = (
                f'<text:p text:style-name="PageStart">{body[:offset]}'
                f'<text:bookmark text:name="{name}"/>{body[offset:]}</text:p>')
        else:
            replacement = (
                f'<text:p text:style-name="PageStart">'
                f'<text:bookmark-start text:name="{name}"/>{body}'
                f'<text:bookmark-end text:name="{name}"/></text:p>')
        if marked.count(needle) != 1:
            raise RuntimeError(f'expected exactly one controlled page {page} heading')
        marked = marked.replace(needle, replacement)
    return marked

for name, point, readonly in [
        ('bookmark range navigation.odt', False, False),
        ('bookmark point navigation.odt', True, False),
        ('readonly bookmark point navigation.odt', True, True)]:
    with ZipFile(args.output/name, 'w', ZIP_DEFLATED) as z:
        z.writestr('mimetype', 'application/vnd.oasis.opendocument.text',
                   compress_type=ZIP_STORED)
        z.writestr('content.xml', bookmark_content(point))
        if readonly:
            z.writestr('settings.xml', settings)
        extra = ('<manifest:file-entry manifest:full-path="settings.xml" '
                 'manifest:media-type="text/xml"/>') if readonly else ''
        z.writestr('META-INF/manifest.xml', manifest.replace(
            '</manifest:manifest>', extra + '</manifest:manifest>'))

# Exact deletion fixture deliberately includes a same-prefix neighbour.  It
# proves that the singular .uno:DeleteBookmark contract never degrades into
# the distinct prefix-oriented bulk command.
deletion_bookmark_names = {
    1: ('LM Exact 中文 %', 3),
    4: ('LM Exact 中文 % extended', 13),
    8: ('LM Other α', 26),
}

def deletion_bookmark_content():
    marked = content
    for page, (name, _) in deletion_bookmark_names.items():
        body = f'Architecture validation — page {page}'
        needle = f'<text:p text:style-name="PageStart">{body}</text:p>'
        replacement = (
            f'<text:p text:style-name="PageStart">'
            f'<text:bookmark-start text:name="{name}"/>{body}'
            f'<text:bookmark-end text:name="{name}"/></text:p>')
        if marked.count(needle) != 1:
            raise RuntimeError(f'expected exactly one controlled page {page} heading')
        marked = marked.replace(needle, replacement)
    return marked

protected_bookmark_settings = settings.replace(
    '<config:config-item config:name="LoadReadonly" config:type="boolean">true</config:config-item>',
    '<config:config-item config:name="LoadReadonly" config:type="boolean">false</config:config-item>'
    '<config:config-item config:name="ProtectBookmarks" config:type="boolean">true</config:config-item>')
for name, document_settings in [
        ('bookmark deletion.odt', None),
        ('readonly bookmark deletion.odt', settings),
        ('protected bookmark deletion.odt', protected_bookmark_settings)]:
    with ZipFile(args.output/name, 'w', ZIP_DEFLATED) as z:
        z.writestr('mimetype', 'application/vnd.oasis.opendocument.text',
                   compress_type=ZIP_STORED)
        z.writestr('content.xml', deletion_bookmark_content())
        if document_settings:
            z.writestr('settings.xml', document_settings)
        extra = ('<manifest:file-entry manifest:full-path="settings.xml" '
                 'manifest:media-type="text/xml"/>') if document_settings else ''
        z.writestr('META-INF/manifest.xml', manifest.replace(
            '</manifest:manifest>', extra + '</manifest:manifest>'))

# Controlled multi-page, multi-comment navigation fixtures (writable and
# native LoadReadonly). Includes collapsed and selected-text annotations across
# pages 1, 4, and 8, multi-line text, CJK author/body, and one resolved comment.
def comment_navigation_content():
    annotated = content.replace(
        'office:version="1.3">',
        'xmlns:dc="http://purl.org/dc/elements/1.1/" '
        'xmlns:loext="urn:org:documentfoundation:names:experimental:office:xmlns:loext:1.0" '
        'office:version="1.3">',
        1,
    )
    replacements = [
        (
            '<text:p text:style-name="PageStart">Architecture validation — page 1</text:p>',
            '<text:p text:style-name="PageStart">'
            '<office:annotation office:name="lm_c1">'
            '<dc:creator>LM Alpha</dc:creator>'
            '<dc:date>2026-11-26T09:00:00</dc:date>'
            '<text:p>Page one collapsed comment</text:p>'
            '</office:annotation>'
            'Architecture validation — page 1</text:p>',
        ),
        (
            '<text:p text:style-name="PageStart">Architecture validation — page 4</text:p>',
            '<text:p text:style-name="PageStart">'
            '<office:annotation office:name="lm_c2" loext:resolved="true">'
            '<dc:creator>LM 中文审阅者</dc:creator>'
            '<dc:date>2026-11-26T09:05:00</dc:date>'
            '<text:p>Page four resolved line 1</text:p>'
            '<text:p>Line 2 中文说明 with a deliberately long trailing phrase for single-line elision verification</text:p>'
            '</office:annotation>'
            'Architecture<office:annotation-end office:name="lm_c2"/> validation — page 4</text:p>',
        ),
        (
            '<text:p text:style-name="PageStart">Architecture validation — page 8</text:p>',
            '<text:p text:style-name="PageStart">'
            '<office:annotation office:name="lm_c3">'
            '<dc:creator>LM Omega</dc:creator>'
            '<dc:date>2026-11-26T09:10:00</dc:date>'
            '<text:p>Page eight trailing comment</text:p>'
            '</office:annotation>'
            'Architecture validation — page 8</text:p>',
        ),
    ]
    for needle, replacement in replacements:
        if annotated.count(needle) != 1:
            raise RuntimeError(f'expected exactly one occurrence of {needle}')
        annotated = annotated.replace(needle, replacement, 1)
    return annotated

for name, readonly in [
        ('comment navigation.odt', False),
        ('readonly comment navigation.odt', True)]:
    with ZipFile(args.output/name, 'w', ZIP_DEFLATED) as z:
        z.writestr('mimetype', 'application/vnd.oasis.opendocument.text',
                   compress_type=ZIP_STORED)
        z.writestr('content.xml', comment_navigation_content())
        if readonly:
            z.writestr('settings.xml', settings)
        extra = ('<manifest:file-entry manifest:full-path="settings.xml" '
                 'manifest:media-type="text/xml"/>') if readonly else ''
        z.writestr('META-INF/manifest.xml', manifest.replace(
            '</manifest:manifest>', extra + '</manifest:manifest>'))

# Latin-script formatting with explicit uniform paragraphs and a mixed selection.
# Values are document content, not a font catalogue or a simulated native state.
format_content = '''<?xml version="1.0" encoding="UTF-8"?>
<office:document-content xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0" xmlns:text="urn:oasis:names:tc:opendocument:xmlns:text:1.0" xmlns:style="urn:oasis:names:tc:opendocument:xmlns:style:1.0" xmlns:fo="urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0" xmlns:svg="urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0" office:version="1.3">
<office:font-face-decls><style:font-face style:name="Serif" svg:font-family="Liberation Serif"/><style:font-face style:name="Sans" svg:font-family="Liberation Sans"/></office:font-face-decls>
<office:automatic-styles><style:style style:name="Uniform" style:family="paragraph"><style:text-properties style:font-name="Serif" fo:font-size="12pt"/></style:style><style:style style:name="Other" style:family="paragraph"><style:text-properties style:font-name="Sans" fo:font-size="18pt"/></style:style></office:automatic-styles>
<office:body><office:text><text:p text:style-name="Uniform">Alpha formatting sample.</text:p><text:p text:style-name="Other">Beta formatting sample.</text:p></office:text></office:body></office:document-content>'''
for name, readonly in [('formatting validation.odt', False), ('readonly formatting.odt', True)]:
    with ZipFile(args.output/name, 'w', ZIP_DEFLATED) as z:
        z.writestr('mimetype', 'application/vnd.oasis.opendocument.text', compress_type=ZIP_STORED)
        z.writestr('content.xml', format_content)
        if readonly:
            z.writestr('settings.xml', settings)
        z.writestr('META-INF/manifest.xml', manifest.replace('</manifest:manifest>', '<manifest:file-entry manifest:full-path="settings.xml" manifest:media-type="text/xml"/></manifest:manifest>') if readonly else manifest)

# Two explicit direct colors make the native cursor and mixed-selection state
# observable without deriving it from a UI fixture or platform font catalogue.
color_content = format_content.replace(
    '<style:text-properties style:font-name="Serif" fo:font-size="12pt"/>',
    '<style:text-properties style:font-name="Serif" fo:font-size="12pt" fo:color="#ff0000"/>').replace(
    '<style:text-properties style:font-name="Sans" fo:font-size="18pt"/>',
    '<style:text-properties style:font-name="Sans" fo:font-size="18pt" fo:color="#0000ff"/>').replace(
    'Alpha formatting sample.', 'Red controlled paragraph.').replace(
    'Beta formatting sample.', 'Blue controlled paragraph.')
for name, readonly in [('font color validation.odt', False),
                       ('readonly font color.odt', True)]:
    with ZipFile(args.output/name, 'w', ZIP_DEFLATED) as z:
        z.writestr('mimetype', 'application/vnd.oasis.opendocument.text', compress_type=ZIP_STORED)
        z.writestr('content.xml', color_content)
        if readonly:
            z.writestr('settings.xml', settings)
        z.writestr('META-INF/manifest.xml', manifest.replace(
            '</manifest:manifest>',
            '<manifest:file-entry manifest:full-path="settings.xml" manifest:media-type="text/xml"/></manifest:manifest>')
            if readonly else manifest)

# Literal Find uses repeated Latin and Chinese terms; this is owned content,
# not a query into personal documents. Readonly uses native LoadReadonly.
search_content = format_content[:format_content.index('<office:body>')] + '<office:body><office:text><text:p text:style-name="Uniform">Alpha alpha 中文查找 Alpha omega 中文查找.</text:p></office:text></office:body></office:document-content>'
word_search_content = search_content.replace(
    'Alpha alpha 中文查找 Alpha omega 中文查找.', 'cater cat scatter CAT catfish.')
regexp_search_content = search_content.replace(
    'Alpha alpha 中文查找 Alpha omega 中文查找.', 'Alpha12 plain alpha50 Alpha34.')
diacritic_search_content = search_content.replace(
    'Alpha alpha 中文查找 Alpha omega 中文查找.', 'cafe café Cafe Café')
scoped_search_content = search_content.replace(
    'Alpha alpha 中文查找 Alpha omega 中文查找.',
    'Scope target target</text:p><text:p text:style-name="Uniform">Outside target target'
    '</text:p><text:p text:style-name="Uniform">Scope target target')
for name, readonly, search_document in [
    ('search validation.odt', False, search_content),
    ('readonly search.odt', True, search_content),
    ('whole word search.odt', False, word_search_content),
    ('readonly whole word search.odt', True, word_search_content),
    ('regular expression search.odt', False, regexp_search_content),
    ('readonly regular expression search.odt', True, regexp_search_content),
    ('diacritic search.odt', False, diacritic_search_content),
    ('readonly diacritic search.odt', True, diacritic_search_content),
    ('scoped search.odt', False, scoped_search_content),
    ('readonly scoped search.odt', True, scoped_search_content),
]:
    with ZipFile(args.output/name, 'w', ZIP_DEFLATED) as z:
        z.writestr('mimetype', 'application/vnd.oasis.opendocument.text', compress_type=ZIP_STORED)
        z.writestr('content.xml', search_document)
        if readonly: z.writestr('settings.xml', settings)
        z.writestr('META-INF/manifest.xml', manifest.replace('</manifest:manifest>', '<manifest:file-entry manifest:full-path="settings.xml" manifest:media-type="text/xml"/></manifest:manifest>') if readonly else manifest)

# A controlled active list opened through the same native readonly setting.
# Exercise readonly gating while list state is true, not just a plain paragraph.
list_style = '<text:list-style style:name="LMBullets"><text:list-level-style-bullet text:level="1" text:bullet-char="•"><style:list-level-properties text:space-before="0.25in" text:min-label-width="0.25in"/></text:list-level-style-bullet></text:list-style>'
readonly_list = format_content.replace('</office:automatic-styles>', list_style + '</office:automatic-styles>')
readonly_list = readonly_list.replace('<office:text><text:p', '<office:text><text:list text:style-name="LMBullets"><text:list-item><text:p')
readonly_list = readonly_list.replace('</text:p><text:p', '</text:p></text:list-item><text:list-item><text:p')
readonly_list = readonly_list.replace('</text:p></office:text>', '</text:p></text:list-item></text:list></office:text>')
with ZipFile(args.output/'readonly list.odt', 'w', ZIP_DEFLATED) as z:
    z.writestr('mimetype', 'application/vnd.oasis.opendocument.text', compress_type=ZIP_STORED)
    z.writestr('content.xml', readonly_list)
    z.writestr('settings.xml', settings)
    z.writestr('META-INF/manifest.xml', manifest.replace('</manifest:manifest>', '<manifest:file-entry manifest:full-path="settings.xml" manifest:media-type="text/xml"/></manifest:manifest>'))

# Explicit numbered-list fixtures exercise the official No List, Restart
# Numbering and Continue Previous Numbering entries.  They are deliberately
# small so saved ODF structure, rather than screenshot text, is the oracle.
number_list_style = '''<text:list-style style:name="LMNumbers">
<text:list-level-style-number text:level="1" style:num-format="1" style:num-suffix=".">
<style:list-level-properties text:list-level-position-and-space-mode="label-alignment">
<style:list-level-label-alignment text:label-followed-by="listtab" text:list-tab-stop-position="0.5in" fo:text-indent="-0.25in" fo:margin-left="0.5in"/>
</style:list-level-properties></text:list-level-style-number></text:list-style>'''
number_list_header = format_content[:format_content.index('<office:body>')].replace(
    '</office:automatic-styles>', number_list_style + '</office:automatic-styles>')
number_list_body = '''<office:body><office:text>
<text:list text:style-name="LMNumbers">
<text:list-item><text:p text:style-name="Uniform">Alpha numbered item.</text:p></text:list-item>
<text:list-item><text:p text:style-name="Other">Beta numbered item.</text:p></text:list-item>
</text:list></office:text></office:body></office:document-content>'''
separate_number_list_body = '''<office:body><office:text>
<text:list text:style-name="LMNumbers"><text:list-item><text:p text:style-name="Uniform">Alpha numbered item.</text:p></text:list-item></text:list>
<text:p>Between controlled lists.</text:p>
<text:list text:style-name="LMNumbers"><text:list-item><text:p text:style-name="Other">Beta numbered item.</text:p></text:list-item></text:list>
</office:text></office:body></office:document-content>'''
for name, body, readonly in [
        ('number list validation.odt', number_list_body, False),
        ('separate number lists.odt', separate_number_list_body, False),
        ('readonly number list.odt', number_list_body, True)]:
    with ZipFile(args.output/name, 'w', ZIP_DEFLATED) as z:
        z.writestr('mimetype', 'application/vnd.oasis.opendocument.text',
                   compress_type=ZIP_STORED)
        z.writestr('content.xml', number_list_header + body)
        if readonly:
            z.writestr('settings.xml', settings)
        extra = '<manifest:file-entry manifest:full-path="settings.xml" manifest:media-type="text/xml"/>' if readonly else ''
        z.writestr('META-INF/manifest.xml', manifest.replace(
            '</manifest:manifest>', extra + '</manifest:manifest>'))

# Two wrapped paragraphs make alignment observable on the canvas as well as ODT.
alignment_content = format_content.replace('Alpha formatting sample.', 'Alpha alignment sample with enough controlled words to wrap across several lines and make the paragraph alignment visible in the actual Writer canvas.').replace('Beta formatting sample.', 'Beta alignment sample with enough controlled words to wrap across several lines and verify both paragraphs after undo redo save and reopen.')
with ZipFile(args.output/'alignment validation.odt', 'w', ZIP_DEFLATED) as z:
    z.writestr('mimetype', 'application/vnd.oasis.opendocument.text', compress_type=ZIP_STORED)
    z.writestr('content.xml', alignment_content)
    z.writestr('META-INF/manifest.xml', manifest)

# Named paragraph styles, rather than automatic direct-formatting styles above.
# The official increase limit is exactly 5670 twips = 3.9375 inches. Both
# paragraphs start at that limit, so native Increase must be disabled.
limit_content = format_content.replace('<style:text-properties',
    '<style:paragraph-properties fo:margin-top="3.9375in" fo:margin-bottom="3.9375in"/><style:text-properties')
with ZipFile(args.output/'spacing limit.odt', 'w', ZIP_DEFLATED) as z:
    z.writestr('mimetype', 'application/vnd.oasis.opendocument.text', compress_type=ZIP_STORED)
    z.writestr('content.xml', limit_content)
    z.writestr('META-INF/manifest.xml', manifest)

named_styles = '''<?xml version="1.0" encoding="UTF-8"?>
<office:document-styles xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0" xmlns:style="urn:oasis:names:tc:opendocument:xmlns:style:1.0" xmlns:fo="urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0" office:version="1.3"><office:styles>
<style:style style:name="LMBodyA" style:family="paragraph" style:parent-style-name="Standard"><style:text-properties fo:font-size="12pt"/></style:style>
<style:style style:name="LMBodyB" style:family="paragraph" style:parent-style-name="Standard"><style:text-properties fo:font-size="18pt"/></style:style>
</office:styles></office:document-styles>'''
named_content = format_content.replace('text:style-name="Uniform"', 'text:style-name="LMBodyA"').replace('text:style-name="Other"', 'text:style-name="LMBodyB"')
scroll_styles = named_styles.replace('</office:styles>', ''.join(
    f'<style:style style:name="SampleStyle{i:02}" style:family="paragraph" style:parent-style-name="Standard"/>'
    for i in range(1, 41)) + '</office:styles>')
scroll_style_content = named_content.replace('text:style-name="LMBodyA"', 'text:style-name="SampleStyle40"').replace(
    'text:style-name="LMBodyB"', 'text:style-name="SampleStyle01"')
for name, style_document_content, style_document_styles, readonly in [
    ('styles validation.odt', named_content, named_styles, False),
    ('readonly styles.odt', named_content, named_styles, True),
    ('sidebar styles validation.odt', scroll_style_content, scroll_styles, False),
]:
    with ZipFile(args.output/name, 'w', ZIP_DEFLATED) as z:
        z.writestr('mimetype', 'application/vnd.oasis.opendocument.text', compress_type=ZIP_STORED)
        z.writestr('content.xml', style_document_content)
        z.writestr('styles.xml', style_document_styles)
        if readonly: z.writestr('settings.xml', settings)
        extra = '<manifest:file-entry manifest:full-path="styles.xml" manifest:media-type="text/xml"/>'
        if readonly: extra += '<manifest:file-entry manifest:full-path="settings.xml" manifest:media-type="text/xml"/>'
        z.writestr('META-INF/manifest.xml', manifest.replace('</manifest:manifest>', extra + '</manifest:manifest>'))

# Update Style by Example v1 starts with a direct 18.5 pt override on the
# first LMBodyA paragraph.  The second paragraph shares LMBodyA at 12 pt, so
# propagation, Undo/Redo and saved ODF semantics are independently observable.
style_update_content = named_content.replace(
    '</office:automatic-styles>',
    '<style:style style:name="LMBodyADirect" style:family="paragraph" '
    'style:parent-style-name="LMBodyA"><style:text-properties '
    'fo:font-size="18.5pt"/></style:style></office:automatic-styles>')
style_update_content = style_update_content.replace(
    '<text:p text:style-name="LMBodyB"',
    '<text:p text:style-name="LMBodyA"', 1)
style_update_content = style_update_content.replace(
    '<text:p text:style-name="LMBodyA"',
    '<text:p text:style-name="LMBodyADirect"', 1)
for name, readonly in [('style update validation.odt', False),
                       ('readonly style update.odt', True)]:
    with ZipFile(args.output/name, 'w', ZIP_DEFLATED) as z:
        z.writestr('mimetype', 'application/vnd.oasis.opendocument.text',
                   compress_type=ZIP_STORED)
        z.writestr('content.xml', style_update_content)
        z.writestr('styles.xml', named_styles)
        if readonly:
            z.writestr('settings.xml', settings)
        extra = '<manifest:file-entry manifest:full-path="styles.xml" manifest:media-type="text/xml"/>'
        if readonly:
            extra += '<manifest:file-entry manifest:full-path="settings.xml" manifest:media-type="text/xml"/>'
        z.writestr('META-INF/manifest.xml', manifest.replace(
            '</manifest:manifest>', extra + '</manifest:manifest>'))

# ResetAttributes must retain named styles, language and hyperlink semantics.
reset_content = named_content.replace('office:version="1.3"', 'xmlns:xlink="http://www.w3.org/1999/xlink" office:version="1.3"')
reset_content = reset_content.replace('</office:automatic-styles>', '<style:style style:name="LMResetFrench" style:family="text"><style:text-properties fo:language="fr" fo:country="FR"/></style:style></office:automatic-styles>')
reset_content = reset_content.replace('Alpha formatting sample.', '<text:span text:style-name="LMResetFrench">Alpha <text:a xlink:type="simple" xlink:href="https://example.invalid/controlled">formatting</text:a> sample.</text:span>')
reset_content = reset_content.replace('Beta formatting sample.', '<text:span text:style-name="LMResetFrench">Beta formatting sample.</text:span>')
for name, readonly in [('reset validation.odt', False), ('readonly reset.odt', True)]:
    with ZipFile(args.output/name, 'w', ZIP_DEFLATED) as z:
        z.writestr('mimetype', 'application/vnd.oasis.opendocument.text', compress_type=ZIP_STORED)
        z.writestr('content.xml', reset_content)
        z.writestr('styles.xml', named_styles)
        if readonly: z.writestr('settings.xml', settings)
        extra = '<manifest:file-entry manifest:full-path="styles.xml" manifest:media-type="text/xml"/>'
        if readonly: extra += '<manifest:file-entry manifest:full-path="settings.xml" manifest:media-type="text/xml"/>'
        z.writestr('META-INF/manifest.xml', manifest.replace('</manifest:manifest>', extra + '</manifest:manifest>'))

# Different inherited Western/Asian sizes exercise mixed-script selection,
# not a catalogue-derived guess of the current font or glyph fallback.
cjk_styles = named_styles.replace('fo:font-size="12pt"', 'fo:font-size="12pt" style:font-size-asian="20pt"').replace('fo:font-size="18pt"', 'fo:font-size="18pt" style:font-size-asian="24pt"')
cjk_content = reset_content.replace('<text:span text:style-name="LMResetFrench">Alpha ', 'Alpha 中文样例。 <text:span text:style-name="LMResetFrench">Alpha ').replace('<text:span text:style-name="LMResetFrench">Beta formatting sample.</text:span>', 'Beta 字体测试。')
for name, readonly in [('mixed script formatting.odt', False), ('readonly mixed script.odt', True)]:
    with ZipFile(args.output/name, 'w', ZIP_DEFLATED) as z:
        z.writestr('mimetype', 'application/vnd.oasis.opendocument.text', compress_type=ZIP_STORED)
        z.writestr('content.xml', cjk_content)
        z.writestr('styles.xml', cjk_styles)
        if readonly: z.writestr('settings.xml', settings)
        extra = '<manifest:file-entry manifest:full-path="styles.xml" manifest:media-type="text/xml"/>'
        if readonly: extra += '<manifest:file-entry manifest:full-path="settings.xml" manifest:media-type="text/xml"/>'
        z.writestr('META-INF/manifest.xml', manifest.replace('</manifest:manifest>', extra + '</manifest:manifest>'))

# Text-case conversion must preserve unrelated text, links and character
# formatting while transforming a selected mixed-script range or current word.
case_content = format_content.replace(
    'office:version="1.3"',
    'xmlns:xlink="http://www.w3.org/1999/xlink" office:version="1.3"')
case_content = case_content.replace(
    '</office:automatic-styles>',
    '<style:style style:name="LMCaseBold" style:family="text"><style:text-properties fo:font-weight="bold"/></style:style>'
    '<style:style style:name="LMCaseItalic" style:family="text"><style:text-properties fo:font-style="italic"/></style:style>'
    '</office:automatic-styles>')
case_content = case_content.replace(
    '<text:p text:style-name="Uniform">Alpha formatting sample.</text:p><text:p text:style-name="Other">Beta formatting sample.</text:p>',
    '<text:p text:style-name="Uniform"><text:span text:style-name="LMCaseBold">MiXeD</text:span> 中文 <text:a xlink:type="simple" xlink:href="https://example.invalid/case"><text:span text:style-name="LMCaseItalic">LinkText</text:span></text:a> SUF</text:p>'
    '<text:p text:style-name="Other">Second PaRaGraph.</text:p>')
for name, readonly in [('text case validation.odt', False),
                       ('readonly text case.odt', True)]:
    with ZipFile(args.output/name, 'w', ZIP_DEFLATED) as z:
        z.writestr('mimetype', 'application/vnd.oasis.opendocument.text',
                   compress_type=ZIP_STORED)
        z.writestr('content.xml', case_content)
        if readonly:
            z.writestr('settings.xml', settings)
        extra = '<manifest:file-entry manifest:full-path="settings.xml" manifest:media-type="text/xml"/>' if readonly else ''
        z.writestr('META-INF/manifest.xml', manifest.replace(
            '</manifest:manifest>', extra + '</manifest:manifest>'))

# A bounded Latin/CJK language-selection fixture.  The Latin tokens do not
# carry direct language formatting, so Writer's pinned en-US profile provides
# an observable baseline while Paragraph_ and Default_ can still mutate the
# surrounding text through the real LanguageStatus contract.
language_content = format_content[:format_content.index('<office:body>')] + '''<office:body><office:text>
<text:p text:style-name="Uniform">MiXeD 中文 LinkText SUF</text:p>
<text:p text:style-name="Other">UNSELECTED SECOND 中文</text:p>
</office:text></office:body></office:document-content>'''
for name, readonly in [('language selection.odt', False),
                       ('readonly language selection.odt', True)]:
    with ZipFile(args.output/name, 'w', ZIP_DEFLATED) as z:
        z.writestr('mimetype', 'application/vnd.oasis.opendocument.text',
                   compress_type=ZIP_STORED)
        z.writestr('content.xml', language_content)
        if readonly:
            z.writestr('settings.xml', settings)
        extra = '<manifest:file-entry manifest:full-path="settings.xml" manifest:media-type="text/xml"/>' if readonly else ''
        z.writestr('META-INF/manifest.xml', manifest.replace(
            '</manifest:manifest>', extra + '</manifest:manifest>'))

# Automatic spellcheck needs an explicit English document language and a
# controlled misspelling. The dictionary itself is supplied separately from a
# pinned LibreOffice dictionaries build; this fixture carries no user text.
spelling_content = format_content.replace(
    '</office:automatic-styles>',
    '<style:style style:name="LMSpellEnglish" style:family="paragraph">'
    '<style:text-properties fo:language="en" fo:country="US"/>'
    '</style:style></office:automatic-styles>')
spelling_content = spelling_content.replace(
    '<text:p text:style-name="Uniform">Alpha formatting sample.</text:p>'
    '<text:p text:style-name="Other">Beta formatting sample.</text:p>',
    '<text:p text:style-name="LMSpellEnglish">qqqspellerror is intentionally misspelled. This sentence contains valid English words.</text:p>'
    '<text:p text:style-name="LMSpellEnglish">A second controlled English paragraph.</text:p>')
for name, readonly in [('spelling validation.odt', False),
                       ('readonly spelling validation.odt', True)]:
    with ZipFile(args.output/name, 'w', ZIP_DEFLATED) as z:
        z.writestr('mimetype', 'application/vnd.oasis.opendocument.text',
                   compress_type=ZIP_STORED)
        z.writestr('content.xml', spelling_content)
        if readonly:
            z.writestr('settings.xml', settings)
        extra = '<manifest:file-entry manifest:full-path="settings.xml" manifest:media-type="text/xml"/>' if readonly else ''
        z.writestr('META-INF/manifest.xml', manifest.replace(
            '</manifest:manifest>', extra + '</manifest:manifest>'))

# "teh" has a stable multi-candidate list in the pinned en-US dictionary.
# This fixture proves that the UI and typed native action select an explicit
# candidate instead of silently replaying the first suggestion.
spelling_suggestions_content = spelling_content.replace(
    'qqqspellerror', 'teh')
with ZipFile(args.output/'spelling suggestions validation.odt', 'w',
             ZIP_DEFLATED) as z:
    z.writestr('mimetype', 'application/vnd.oasis.opendocument.text',
               compress_type=ZIP_STORED)
    z.writestr('content.xml', spelling_suggestions_content)
    z.writestr('META-INF/manifest.xml', manifest)

# The bounded Thesaurus workflow starts on an ordinary en-US word with stable
# entries in the pinned LibreOffice thesaurus. Readonly uses Writer's own
# LoadReadonly setting so the test never relies on host filesystem policy.
thesaurus_content = spelling_content.replace(
    'qqqspellerror is intentionally misspelled. This sentence contains valid English words.',
    'fast')
for name, readonly in [('thesaurus validation.odt', False),
                       ('readonly thesaurus validation.odt', True)]:
    with ZipFile(args.output/name, 'w', ZIP_DEFLATED) as z:
        z.writestr('mimetype', 'application/vnd.oasis.opendocument.text',
                   compress_type=ZIP_STORED)
        z.writestr('content.xml', thesaurus_content)
        if readonly:
            z.writestr('settings.xml', settings)
        extra = '<manifest:file-entry manifest:full-path="settings.xml" manifest:media-type="text/xml"/>' if readonly else ''
        z.writestr('META-INF/manifest.xml', manifest.replace(
            '</manifest:manifest>', extra + '</manifest:manifest>'))

# A collapsed insertion paragraph followed by explicit outline headings proves
# Writer's default Table of Contents contract without relying on UI fixtures or
# user documents. text:outline-level is the ODF source of truth consumed by the
# native default TOC dialog.
toc_content = format_content[:format_content.index('<office:body>')] + '''<office:body><office:text>
<text:p>Controlled insertion point.</text:p>
<text:h text:outline-level="1">Chapter Alpha</text:h>
<text:p>Alpha body.</text:p>
<text:h text:outline-level="2">Section Beta</text:h>
<text:p>Beta body.</text:p>
<text:h text:outline-level="1">Chapter Gamma 中文</text:h>
<text:p>Gamma body.</text:p>
</office:text></office:body></office:document-content>'''
for name, readonly in [('table of contents validation.odt', False),
                       ('readonly table of contents.odt', True)]:
    with ZipFile(args.output/name, 'w', ZIP_DEFLATED) as z:
        z.writestr('mimetype', 'application/vnd.oasis.opendocument.text',
                   compress_type=ZIP_STORED)
        z.writestr('content.xml', toc_content)
        if readonly:
            z.writestr('settings.xml', settings)
        extra = '<manifest:file-entry manifest:full-path="settings.xml" manifest:media-type="text/xml"/>' if readonly else ''
        z.writestr('META-INF/manifest.xml', manifest.replace(
            '</manifest:manifest>', extra + '</manifest:manifest>'))

# A range bookmark and deliberately stale cached text cross-reference provide
# a deterministic field-update contract. Writer preserves the cached reference
# on load; its argument-free .uno:UpdateFields refreshes it from the source.
field_update_content = format_content[:format_content.index('<office:body>')] + '''<office:body><office:text>
<text:p><text:bookmark-start text:name="LM_FieldTarget"/>NewTarget<text:bookmark-end text:name="LM_FieldTarget"/></text:p>
<text:p>Ref: <text:bookmark-ref text:reference-format="text" text:ref-name="LM_FieldTarget">Old target</text:bookmark-ref></text:p>
</office:text></office:body></office:document-content>'''
for name, readonly in [('field update validation.odt', False),
                       ('readonly field update.odt', True)]:
    with ZipFile(args.output/name, 'w', ZIP_DEFLATED) as z:
        z.writestr('mimetype', 'application/vnd.oasis.opendocument.text',
                   compress_type=ZIP_STORED)
        z.writestr('content.xml', field_update_content)
        if readonly:
            z.writestr('settings.xml', settings)
        extra = ('<manifest:file-entry manifest:full-path="settings.xml" '
                 'manifest:media-type="text/xml"/>') if readonly else ''
        z.writestr('META-INF/manifest.xml', manifest.replace(
            '</manifest:manifest>', extra + '</manifest:manifest>'))

import struct
import zlib
def png_chunk(kind, data):
    return struct.pack('!I', len(data)) + kind + data + struct.pack('!I', zlib.crc32(kind + data) & 0xffffffff)
image = b'\x89PNG\r\n\x1a\n' + png_chunk(b'IHDR', struct.pack('!IIBBBBB', 40, 40, 8, 2, 0, 0, 0)) + png_chunk(b'IDAT', zlib.compress((b'\0' + b'\x30\x80\xb0'*40)*40)) + png_chunk(b'IEND', b'')
header = content[:content.index('<office:body>')].replace('office:version="1.3"', 'xmlns:draw="urn:oasis:names:tc:opendocument:xmlns:drawing:1.0" xmlns:svg="urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0" xmlns:xlink="http://www.w3.org/1999/xlink" xmlns:table="urn:oasis:names:tc:opendocument:xmlns:table:1.0" office:version="1.3"')
body = '<text:p>Owned image and table regression fixture.</text:p><text:p><draw:frame draw:name="EvidenceImage" text:anchor-type="as-char" svg:width="2cm" svg:height="2cm"><draw:image xlink:href="Pictures/evidence.png" xlink:type="simple" xlink:show="embed" xlink:actuate="onLoad"/></draw:frame></text:p><table:table table:name="EvidenceTable">' + ''.join('<table:table-row><table:table-cell office:value-type="string"><text:p>Cell A</text:p></table:table-cell><table:table-cell office:value-type="string"><text:p>Cell B</text:p></table:table-cell></table:table-row>' for _ in range(3)) + '</table:table>' + ''.join('<text:p>Table/image positioning and page reflow sample.</text:p>' for _ in range(100))
with ZipFile(args.output/'layout validation.odt', 'w', ZIP_DEFLATED) as z:
    z.writestr('mimetype', 'application/vnd.oasis.opendocument.text', compress_type=ZIP_STORED)
    z.writestr('content.xml', header + '<office:body><office:text>' + body + '</office:text></office:body></office:document-content>')
    z.writestr('Pictures/evidence.png', image)
    z.writestr('META-INF/manifest.xml', manifest.replace('</manifest:manifest>', '<manifest:file-entry manifest:full-path="Pictures/evidence.png" manifest:media-type="image/png"/></manifest:manifest>'))

# Nonuniform RGB fixture for the PDF image-compression oracle.
width, height = 192, 128
pixels = b''.join(
    b'\0' + bytes(component for x in range(width) for component in
                   ((x * 11 + y * 3) % 256, (x * 5 + y * 17) % 256,
                    ((x // 4) ^ (y * 13)) % 256))
    for y in range(height)
)
pdf_image = (b'\x89PNG\r\n\x1a\n'
             + png_chunk(b'IHDR', struct.pack('!IIBBBBB', width, height, 8, 2, 0, 0, 0))
             + png_chunk(b'IDAT', zlib.compress(pixels)) + png_chunk(b'IEND', b''))
for readonly in (False, True):
    target = args.output / ('readonly PDF images.odt' if readonly else 'PDF images.odt')
    with ZipFile(args.output/'layout validation.odt') as source, ZipFile(target, 'w', ZIP_DEFLATED) as out:
        for item in source.infolist():
            contents = source.read(item)
            if item.filename == 'Pictures/evidence.png':
                contents = pdf_image
            elif item.filename == 'META-INF/manifest.xml' and readonly:
                contents = contents.replace(b'</manifest:manifest>',
                    b'<manifest:file-entry manifest:full-path="settings.xml" '
                    b'manifest:media-type="text/xml"/></manifest:manifest>')
            out.writestr(item, contents)
        if readonly:
            out.writestr('settings.xml', settings)

# Controlled 4x2 bordered/styled table fixture for Table > Split Table...
# Row 0 uses named paragraph style Table_20_Heading (display "Table Heading")
# and #dbe5f1 fill without <table:table-header-rows> so tests prove both
# IsInHeadline() row-0 blocking and Type=1..4 split/style/header behavior.
split_table_styles = '''<?xml version="1.0" encoding="UTF-8"?>
<office:document-styles xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0" xmlns:style="urn:oasis:names:tc:opendocument:xmlns:style:1.0" xmlns:fo="urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0" office:version="1.3">
<office:styles>
<style:style style:name="Standard" style:family="paragraph" style:class="text"/>
<style:style style:name="Table_20_Contents" style:display-name="Table Contents" style:family="paragraph" style:parent-style-name="Standard" style:class="extra"/>
<style:style style:name="Table_20_Heading" style:display-name="Table Heading" style:family="paragraph" style:parent-style-name="Table_20_Contents" style:class="extra"><style:text-properties fo:font-weight="bold"/></style:style>
</office:styles>
<office:automatic-styles>
<style:page-layout style:name="Normal"><style:page-layout-properties fo:page-width="21cm" fo:page-height="29.7cm" fo:margin="2cm"/></style:page-layout>
</office:automatic-styles>
<office:master-styles>
<style:master-page style:name="Standard" style:page-layout-name="Normal"/>
</office:master-styles>
</office:document-styles>'''

split_table_content = '''<?xml version="1.0" encoding="UTF-8"?>
<office:document-content xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0" xmlns:text="urn:oasis:names:tc:opendocument:xmlns:text:1.0" xmlns:table="urn:oasis:names:tc:opendocument:xmlns:table:1.0" xmlns:style="urn:oasis:names:tc:opendocument:xmlns:style:1.0" xmlns:fo="urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0" office:version="1.3">
<office:automatic-styles>
<style:style style:name="Table1" style:family="table"><style:table-properties style:width="17cm" table:align="margins"/></style:style>
<style:style style:name="Table1.A" style:family="table-column"><style:table-column-properties style:column-width="8.5cm"/></style:style>
<style:style style:name="Table1.H" style:family="table-cell"><style:table-cell-properties fo:background-color="#dbe5f1" fo:padding="0.097cm" fo:border="0.5pt solid #000000"/></style:style>
<style:style style:name="Table1.B" style:family="table-cell"><style:table-cell-properties fo:background-color="transparent" fo:padding="0.097cm" fo:border="0.5pt solid #000000"/></style:style>
</office:automatic-styles>
<office:body><office:text>
<text:p>Table split outside paragraph.</text:p>
<table:table table:name="Table1" table:style-name="Table1">
<table:table-column table:style-name="Table1.A" table:number-columns-repeated="2"/>
<table:table-row>
<table:table-cell table:style-name="Table1.H" office:value-type="string"><text:p text:style-name="Table_20_Heading">H1</text:p></table:table-cell>
<table:table-cell table:style-name="Table1.H" office:value-type="string"><text:p text:style-name="Table_20_Heading">H2</text:p></table:table-cell>
</table:table-row>
<table:table-row>
<table:table-cell table:style-name="Table1.B" office:value-type="string"><text:p text:style-name="Table_20_Contents">R1C1</text:p></table:table-cell>
<table:table-cell table:style-name="Table1.B" office:value-type="string"><text:p text:style-name="Table_20_Contents">R1C2</text:p></table:table-cell>
</table:table-row>
<table:table-row>
<table:table-cell table:style-name="Table1.B" office:value-type="string"><text:p text:style-name="Table_20_Contents">R2C1 中文</text:p></table:table-cell>
<table:table-cell table:style-name="Table1.B" office:value-type="string"><text:p text:style-name="Table_20_Contents">R2C2</text:p></table:table-cell>
</table:table-row>
<table:table-row>
<table:table-cell table:style-name="Table1.B" office:value-type="string"><text:p text:style-name="Table_20_Contents">R3C1</text:p></table:table-cell>
<table:table-cell table:style-name="Table1.B" office:value-type="string"><text:p text:style-name="Table_20_Contents">R3C2</text:p></table:table-cell>
</table:table-row>
</table:table>
<text:p>Trailing body paragraph.</text:p>
</office:text></office:body></office:document-content>'''

for name, readonly in [('table split validation.odt', False),
                       ('readonly table split.odt', True)]:
    with ZipFile(args.output/name, 'w', ZIP_DEFLATED) as z:
        z.writestr('mimetype', 'application/vnd.oasis.opendocument.text',
                   compress_type=ZIP_STORED)
        z.writestr('content.xml', split_table_content)
        z.writestr('styles.xml', split_table_styles)
        if readonly:
            z.writestr('settings.xml', settings)
        extra = '<manifest:file-entry manifest:full-path="styles.xml" manifest:media-type="text/xml"/>'
        if readonly:
            extra += '<manifest:file-entry manifest:full-path="settings.xml" manifest:media-type="text/xml"/>'
        z.writestr('META-INF/manifest.xml', manifest.replace(
            '</manifest:manifest>', extra + '</manifest:manifest>'))

# Controlled multi-type tracked-changes fixtures for Reject but Track (.uno:ReinstateTrackedChange).
# Includes Insert (ct1), Delete (ct2), Format (ct3), and clean baseline text, plus LoadReadonly
# and change-record-protected variants.
import base64
import hashlib

tracked_protection_key = base64.b64encode(hashlib.sha1(b'lm-tracked-protect').digest()).decode('ascii')

protected_settings = f'''<?xml version="1.0"?><office:document-settings xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0" xmlns:config="urn:oasis:names:tc:opendocument:xmlns:config:1.0" xmlns:ooo="http://openoffice.org/2004/office" office:version="1.3"><office:settings><config:config-item-set config:name="ooo:configuration-settings"><config:config-item config:name="RedlineProtectionKey" config:type="base64Binary">{tracked_protection_key}</config:config-item></config:config-item-set></office:settings></office:document-settings>'''

def tracked_changes_content(track_changes=False):
    attrs = f'text:track-changes="{"true" if track_changes else "false"}"'
    return f'''<?xml version="1.0" encoding="UTF-8"?>
<office:document-content xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0" xmlns:text="urn:oasis:names:tc:opendocument:xmlns:text:1.0" xmlns:style="urn:oasis:names:tc:opendocument:xmlns:style:1.0" xmlns:fo="urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0" xmlns:dc="http://purl.org/dc/elements/1.1/" office:version="1.3">
<office:automatic-styles>
<style:style style:name="T1" style:family="text"><style:text-properties fo:font-weight="bold" style:font-weight-asian="bold" style:font-weight-complex="bold"/></style:style>
</office:automatic-styles>
<office:body><office:text>
<text:tracked-changes {attrs}>
<text:changed-region xml:id="ct1" text:id="ct1"><text:insertion><office:change-info><dc:creator>LM Reviewer</dc:creator><dc:date>2026-11-27T09:00:00</dc:date></office:change-info></text:insertion></text:changed-region>
<text:changed-region xml:id="ct2" text:id="ct2"><text:deletion><office:change-info><dc:creator>LM Reviewer</dc:creator><dc:date>2026-11-27T09:01:00</dc:date></office:change-info><text:p>LM_REINSTATE_DELETE_4C9E</text:p></text:deletion></text:changed-region>
<text:changed-region xml:id="ct3" text:id="ct3"><text:format-change><office:change-info><dc:creator>LM Reviewer</dc:creator><dc:date>2026-11-27T09:02:00</dc:date></office:change-info></text:format-change></text:changed-region>
</text:tracked-changes>
<text:p>First <text:change-start text:change-id="ct1"/>LM_REINSTATE_INSERT_8A1F 中文<text:change-end text:change-id="ct1"/> paragraph.</text:p>
<text:p>Before <text:change text:change-id="ct2"/> After.</text:p>
<text:p><text:change-start text:change-id="ct3"/><text:span text:style-name="T1">LM_REINSTATE_FORMAT_2B7D</text:span><text:change-end text:change-id="ct3"/></text:p>
<text:p>Plain baseline paragraph.</text:p>
</office:text></office:body></office:document-content>'''

for name, fixture_settings, track_changes in [
    ('tracked changes.odt', None, False),
    ('readonly tracked changes.odt', settings, False),
    ('protected tracked changes.odt', protected_settings, True),
]:
    with ZipFile(args.output/name, 'w', ZIP_DEFLATED) as z:
        z.writestr('mimetype', 'application/vnd.oasis.opendocument.text',
                   compress_type=ZIP_STORED)
        z.writestr('content.xml', tracked_changes_content(track_changes))
        if fixture_settings:
            z.writestr('settings.xml', fixture_settings)
        extra = ('<manifest:file-entry manifest:full-path="settings.xml" '
                 'manifest:media-type="text/xml"/>') if fixture_settings else ''
        z.writestr('META-INF/manifest.xml', manifest.replace(
            '</manifest:manifest>', extra + '</manifest:manifest>'))

# Overlapping paragraph-anchored image fixtures for Selected-Image Arrange
# (.uno:BringToFront, .uno:ObjectForwardOne, .uno:ObjectBackOne, .uno:SendToBack).
def solid_png(width, height, r, g, b):
    row = b'\0' + bytes([r, g, b]) * width
    return (b'\x89PNG\r\n\x1a\n'
            + png_chunk(b'IHDR', struct.pack('!IIBBBBB', width, height, 8, 2, 0, 0, 0))
            + png_chunk(b'IDAT', zlib.compress(row * height))
            + png_chunk(b'IEND', b''))

arrange_red = solid_png(48, 48, 220, 40, 40)
arrange_green = solid_png(48, 48, 40, 180, 70)
arrange_blue = solid_png(48, 48, 40, 80, 220)

arrange_styles = '''<?xml version="1.0" encoding="UTF-8"?>
<office:document-styles xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0" xmlns:style="urn:oasis:names:tc:opendocument:xmlns:style:1.0" xmlns:fo="urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0" office:version="1.3">
<office:styles>
<style:style style:name="Graphics" style:family="graphic"/>
</office:styles>
</office:document-styles>'''

arrange_header = '''<?xml version="1.0" encoding="UTF-8"?>
<office:document-content xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0" xmlns:text="urn:oasis:names:tc:opendocument:xmlns:text:1.0" xmlns:style="urn:oasis:names:tc:opendocument:xmlns:style:1.0" xmlns:fo="urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0" xmlns:draw="urn:oasis:names:tc:opendocument:xmlns:drawing:1.0" xmlns:svg="urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0" xmlns:xlink="http://www.w3.org/1999/xlink" office:version="1.3">
<office:automatic-styles>
<style:style style:name="fr1" style:family="graphic" style:parent-style-name="Graphics">
<style:graphic-properties style:horizontal-pos="from-left" style:horizontal-rel="paragraph" style:vertical-pos="from-top" style:vertical-rel="paragraph" style:wrap="run-through"/>
</style:style>
</office:automatic-styles><office:body><office:text>'''

arrange_two_content = (
    arrange_header
    + '<text:p>Image arrange overlapping paragraph fixture.</text:p>'
    + '<text:p>'
    + '<draw:frame draw:style-name="fr1" draw:name="ImageA" text:anchor-type="paragraph" svg:x="1cm" svg:y="1cm" svg:width="4cm" svg:height="4cm" draw:z-index="0">'
    + '<draw:image xlink:href="Pictures/red.png" xlink:type="simple" xlink:show="embed" xlink:actuate="onLoad"/></draw:frame>'
    + '<draw:frame draw:style-name="fr1" draw:name="ImageB" text:anchor-type="paragraph" svg:x="3cm" svg:y="1cm" svg:width="4cm" svg:height="4cm" draw:z-index="1">'
    + '<draw:image xlink:href="Pictures/blue.png" xlink:type="simple" xlink:show="embed" xlink:actuate="onLoad"/></draw:frame>'
    + '</text:p>'
    + '<text:p>Trailing arrange paragraph.</text:p>'
    + '</office:text></office:body></office:document-content>'
)

for name, readonly in [('image arrange.odt', False),
                       ('readonly image arrange.odt', True)]:
    with ZipFile(args.output/name, 'w', ZIP_DEFLATED) as z:
        z.writestr('mimetype', 'application/vnd.oasis.opendocument.text',
                   compress_type=ZIP_STORED)
        z.writestr('content.xml', arrange_two_content)
        z.writestr('styles.xml', arrange_styles)
        z.writestr('Pictures/red.png', arrange_red)
        z.writestr('Pictures/blue.png', arrange_blue)
        if readonly:
            z.writestr('settings.xml', settings)
        extra = ('<manifest:file-entry manifest:full-path="styles.xml" manifest:media-type="text/xml"/>'
                 '<manifest:file-entry manifest:full-path="Pictures/red.png" manifest:media-type="image/png"/>'
                 '<manifest:file-entry manifest:full-path="Pictures/blue.png" manifest:media-type="image/png"/>')
        if readonly:
            extra += '<manifest:file-entry manifest:full-path="settings.xml" manifest:media-type="text/xml"/>'
        z.writestr('META-INF/manifest.xml', manifest.replace(
            '</manifest:manifest>', extra + '</manifest:manifest>'))

arrange_three_content = (
    arrange_header
    + '<text:p>Image arrange three-layer paragraph fixture.</text:p>'
    + '<text:p>'
    + '<draw:frame draw:style-name="fr1" draw:name="ImageA" text:anchor-type="paragraph" svg:x="1cm" svg:y="1cm" svg:width="4cm" svg:height="4cm" draw:z-index="0">'
    + '<draw:image xlink:href="Pictures/red.png" xlink:type="simple" xlink:show="embed" xlink:actuate="onLoad"/></draw:frame>'
    + '<draw:frame draw:style-name="fr1" draw:name="ImageB" text:anchor-type="paragraph" svg:x="2.5cm" svg:y="2cm" svg:width="4cm" svg:height="4cm" draw:z-index="1">'
    + '<draw:image xlink:href="Pictures/green.png" xlink:type="simple" xlink:show="embed" xlink:actuate="onLoad"/></draw:frame>'
    + '<draw:frame draw:style-name="fr1" draw:name="ImageC" text:anchor-type="paragraph" svg:x="4cm" svg:y="1cm" svg:width="4cm" svg:height="4cm" draw:z-index="2">'
    + '<draw:image xlink:href="Pictures/blue.png" xlink:type="simple" xlink:show="embed" xlink:actuate="onLoad"/></draw:frame>'
    + '</text:p>'
    + '<text:p>Trailing three-layer paragraph.</text:p>'
    + '</office:text></office:body></office:document-content>'
)

with ZipFile(args.output/'image arrange three.odt', 'w', ZIP_DEFLATED) as z:
    z.writestr('mimetype', 'application/vnd.oasis.opendocument.text',
               compress_type=ZIP_STORED)
    z.writestr('content.xml', arrange_three_content)
    z.writestr('styles.xml', arrange_styles)
    z.writestr('Pictures/red.png', arrange_red)
    z.writestr('Pictures/green.png', arrange_green)
    z.writestr('Pictures/blue.png', arrange_blue)
    extra = ('<manifest:file-entry manifest:full-path="styles.xml" manifest:media-type="text/xml"/>'
             '<manifest:file-entry manifest:full-path="Pictures/red.png" manifest:media-type="image/png"/>'
             '<manifest:file-entry manifest:full-path="Pictures/green.png" manifest:media-type="image/png"/>'
             '<manifest:file-entry manifest:full-path="Pictures/blue.png" manifest:media-type="image/png"/>')
    z.writestr('META-INF/manifest.xml', manifest.replace(
        '</manifest:manifest>', extra + '</manifest:manifest>'))

# Controlled paragraph-anchored and As-Character fixtures for Selected-Image
# Align Objects (.uno:ObjectAlignLeft, .uno:AlignCenter, .uno:ObjectAlignRight,
# .uno:AlignUp, .uno:AlignMiddle, .uno:AlignDown).
align_aschar_header = '''<?xml version="1.0" encoding="UTF-8"?>
<office:document-content xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0" xmlns:text="urn:oasis:names:tc:opendocument:xmlns:text:1.0" xmlns:style="urn:oasis:names:tc:opendocument:xmlns:style:1.0" xmlns:fo="urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0" xmlns:draw="urn:oasis:names:tc:opendocument:xmlns:drawing:1.0" xmlns:svg="urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0" xmlns:xlink="http://www.w3.org/1999/xlink" office:version="1.3">
<office:automatic-styles>
<style:style style:name="fr_align_aschar" style:family="graphic" style:parent-style-name="Graphics">
<style:graphic-properties style:vertical-pos="top" style:vertical-rel="baseline"/>
</style:style>
</office:automatic-styles><office:body><office:text>'''

align_para_content = (
    arrange_header
    + '<text:p>Image align paragraph fixture.</text:p>'
    + '<text:p>'
    + '<draw:frame draw:style-name="fr1" draw:name="ImageA" text:anchor-type="paragraph" svg:x="2cm" svg:y="2cm" svg:width="3cm" svg:height="3cm" draw:z-index="0">'
    + '<draw:image xlink:href="Pictures/red.png" xlink:type="simple" xlink:show="embed" xlink:actuate="onLoad"/></draw:frame>'
    + '</text:p>'
    + '<text:p>Trailing align paragraph.</text:p>'
    + '</office:text></office:body></office:document-content>'
)

for name, readonly in [('image align.odt', False),
                       ('readonly image align.odt', True)]:
    with ZipFile(args.output/name, 'w', ZIP_DEFLATED) as z:
        z.writestr('mimetype', 'application/vnd.oasis.opendocument.text',
                   compress_type=ZIP_STORED)
        z.writestr('content.xml', align_para_content)
        z.writestr('styles.xml', arrange_styles)
        z.writestr('Pictures/red.png', arrange_red)
        if readonly:
            z.writestr('settings.xml', settings)
        extra = ('<manifest:file-entry manifest:full-path="styles.xml" manifest:media-type="text/xml"/>'
                 '<manifest:file-entry manifest:full-path="Pictures/red.png" manifest:media-type="image/png"/>')
        if readonly:
            extra += '<manifest:file-entry manifest:full-path="settings.xml" manifest:media-type="text/xml"/>'
        z.writestr('META-INF/manifest.xml', manifest.replace(
            '</manifest:manifest>', extra + '</manifest:manifest>'))

align_aschar_content = (
    align_aschar_header
    + '<text:p>Image align as-char fixture.</text:p>'
    + '<text:p>Prefix '
    + '<draw:frame draw:style-name="fr_align_aschar" draw:name="ImageAsChar" text:anchor-type="as-char" svg:width="3cm" svg:height="3cm" draw:z-index="0">'
    + '<draw:image xlink:href="Pictures/blue.png" xlink:type="simple" xlink:show="embed" xlink:actuate="onLoad"/></draw:frame>'
    + ' Suffix.</text:p>'
    + '<text:p>Trailing as-char align paragraph.</text:p>'
    + '</office:text></office:body></office:document-content>'
)

with ZipFile(args.output/'image align aschar.odt', 'w', ZIP_DEFLATED) as z:
    z.writestr('mimetype', 'application/vnd.oasis.opendocument.text',
               compress_type=ZIP_STORED)
    z.writestr('content.xml', align_aschar_content)
    z.writestr('styles.xml', arrange_styles)
    z.writestr('Pictures/blue.png', arrange_blue)
    extra = ('<manifest:file-entry manifest:full-path="styles.xml" manifest:media-type="text/xml"/>'
             '<manifest:file-entry manifest:full-path="Pictures/blue.png" manifest:media-type="image/png"/>')
    z.writestr('META-INF/manifest.xml', manifest.replace(
        '</manifest:manifest>', extra + '</manifest:manifest>'))

# Controlled ODF 1.3 fixtures for Table > Size > Distribute Rows Evenly (.uno:DistributeRows):
# 1) natural asymmetric multi-line 3x2 table (no explicit min-row-height),
# 2) explicit style:min-row-height 3x2 table (2.4cm / 0.6cm / 0.6cm),
# 3) 1x3 single-row table (proves rows < 2 rejection),
# 4) LoadReadonly=true copy of #1,
# 5) protected-cell (R2C1 table:protected="true") copy of #1.
def distribute_rows_3x2_content(explicit_heights=False, protect_r2c1=False):
    row_styles = ''
    r1_attr = r2_attr = r3_attr = ''
    if explicit_heights:
        row_styles = (
            '<style:style style:name="Table1.1" style:family="table-row">'
            '<style:table-row-properties style:min-row-height="2.4cm"/></style:style>'
            '<style:style style:name="Table1.2" style:family="table-row">'
            '<style:table-row-properties style:min-row-height="0.6cm"/></style:style>'
        )
        r1_attr = ' table:style-name="Table1.1"'
        r2_attr = ' table:style-name="Table1.2"'
        r3_attr = ' table:style-name="Table1.2"'
    prot_attr = ' table:protected="true"' if protect_r2c1 else ''
    return f'''<?xml version="1.0" encoding="UTF-8"?>
<office:document-content xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0" xmlns:text="urn:oasis:names:tc:opendocument:xmlns:text:1.0" xmlns:table="urn:oasis:names:tc:opendocument:xmlns:table:1.0" xmlns:style="urn:oasis:names:tc:opendocument:xmlns:style:1.0" xmlns:fo="urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0" office:version="1.3">
<office:automatic-styles>
<style:style style:name="Table1" style:family="table"><style:table-properties style:width="17cm" table:align="margins"/></style:style>
<style:style style:name="Table1.A" style:family="table-column"><style:table-column-properties style:column-width="8.5cm"/></style:style>
{row_styles}<style:style style:name="Table1.C" style:family="table-cell"><style:table-cell-properties fo:padding="0.097cm" fo:border="0.5pt solid #000000"/></style:style>
</office:automatic-styles>
<office:body><office:text>
<text:p>Outside before rows.</text:p>
<table:table table:name="Table1" table:style-name="Table1">
<table:table-column table:style-name="Table1.A" table:number-columns-repeated="2"/>
<table:table-row{r1_attr}>
<table:table-cell table:style-name="Table1.C" office:value-type="string"><text:p>R1C1 line 1</text:p><text:p>R1C1 line 2</text:p><text:p>R1C1 line 3</text:p><text:p>R1C1 line 4</text:p></table:table-cell>
<table:table-cell table:style-name="Table1.C" office:value-type="string"><text:p>R1C2</text:p></table:table-cell>
</table:table-row>
<table:table-row{r2_attr}>
<table:table-cell table:style-name="Table1.C"{prot_attr} office:value-type="string"><text:p>R2C1 中文</text:p></table:table-cell>
<table:table-cell table:style-name="Table1.C" office:value-type="string"><text:p>R2C2</text:p></table:table-cell>
</table:table-row>
<table:table-row{r3_attr}>
<table:table-cell table:style-name="Table1.C" office:value-type="string"><text:p>R3C1</text:p></table:table-cell>
<table:table-cell table:style-name="Table1.C" office:value-type="string"><text:p>R3C2</text:p></table:table-cell>
</table:table-row>
</table:table>
<text:p>Outside after rows.</text:p>
<text:p>Table row height distribution keeps paragraph content, borders, and column widths unchanged across Undo, Redo, and reopen.</text:p>
<text:p>Reference paragraph two for Classic menu viewport rendering verification.</text:p>
<text:p>Reference paragraph three for dark theme and high-DPI visual evidence checks.</text:p>
<text:p>Reference paragraph four — 中文混排段落用于 Classic 菜单叠加渲染检查。</text:p>
</office:text></office:body></office:document-content>'''

distribute_rows_one_row_content = '''<?xml version="1.0" encoding="UTF-8"?>
<office:document-content xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0" xmlns:text="urn:oasis:names:tc:opendocument:xmlns:text:1.0" xmlns:table="urn:oasis:names:tc:opendocument:xmlns:table:1.0" xmlns:style="urn:oasis:names:tc:opendocument:xmlns:style:1.0" xmlns:fo="urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0" office:version="1.3">
<office:automatic-styles>
<style:style style:name="Table1" style:family="table"><style:table-properties style:width="17cm" table:align="margins"/></style:style>
<style:style style:name="Table1.A" style:family="table-column"><style:table-column-properties style:column-width="5.667cm"/></style:style>
<style:style style:name="Table1.C" style:family="table-cell"><style:table-cell-properties fo:padding="0.097cm" fo:border="0.5pt solid #000000"/></style:style>
</office:automatic-styles>
<office:body><office:text>
<text:p>Outside before single row.</text:p>
<table:table table:name="Table1" table:style-name="Table1">
<table:table-column table:style-name="Table1.A" table:number-columns-repeated="3"/>
<table:table-row>
<table:table-cell table:style-name="Table1.C" office:value-type="string"><text:p>O1C1</text:p></table:table-cell>
<table:table-cell table:style-name="Table1.C" office:value-type="string"><text:p>O1C2 中文</text:p></table:table-cell>
<table:table-cell table:style-name="Table1.C" office:value-type="string"><text:p>O1C3</text:p></table:table-cell>
</table:table-row>
</table:table>
<text:p>Outside after single row.</text:p>
</office:text></office:body></office:document-content>'''

for name, content_xml, readonly in [
    ('table distribute rows.odt', distribute_rows_3x2_content(), False),
    ('table distribute rows explicit.odt', distribute_rows_3x2_content(explicit_heights=True), False),
    ('table distribute rows one-row.odt', distribute_rows_one_row_content, False),
    ('readonly table distribute rows.odt', distribute_rows_3x2_content(), True),
    ('protected table distribute rows.odt', distribute_rows_3x2_content(protect_r2c1=True), False),
]:
    with ZipFile(args.output/name, 'w', ZIP_DEFLATED) as z:
        z.writestr('mimetype', 'application/vnd.oasis.opendocument.text',
                   compress_type=ZIP_STORED)
        z.writestr('content.xml', content_xml)
        z.writestr('styles.xml', split_table_styles)
        if readonly:
            z.writestr('settings.xml', settings)
        extra = '<manifest:file-entry manifest:full-path="styles.xml" manifest:media-type="text/xml"/>'
        if readonly:
            extra += '<manifest:file-entry manifest:full-path="settings.xml" manifest:media-type="text/xml"/>'
        z.writestr('META-INF/manifest.xml', manifest.replace(
            '</manifest:manifest>', extra + '</manifest:manifest>'))
