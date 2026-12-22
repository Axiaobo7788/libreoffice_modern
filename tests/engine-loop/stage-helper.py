"""Assemble an ignored, single-pair Modern differential. No product build option."""
import argparse
import hashlib
import io
import json
from pathlib import Path
import re
import runpy
import shutil
import subprocess
import tarfile
from xml.etree import ElementTree as ET

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
MODERN = '8aea6811f74a9c3451a689ef7e6a87c20a5c1d46'
KEYWORDS = '5e4dbc2337fb26ae24430c7546624830e0e1ecab'
PARAGRAPH_TEST = '1d6668271dd9a330945f71ee659695bb3c13f2a4'
RESTART_TEST = '789a9e9820600b4db0775a0cca07fbb604ca1fc7'
ADAPTER = '3faa1a8c4057b8809344ec7639169b7936656d57'
PAIR = runpy.run_path(str(HERE / 'check-kit-pair.py'))
STAGE = runpy.run_path(str(HERE / 'stage-kit-pair.py'))
OFFICE = 'program/libsofficeapp.so'
WRITER = 'program/libswlo.so'
XMLSEC = 'program/libxsec_xmlsec.so'
ENGINE_CONTRACT_ID = 'org.libreoffice-modern.engine'
ENGINE_CONTRACT_VERSION = '0.1'
ENGINE_CONTRACT_ABI = 'lok26-unstable-tail-v2'
CURRENT_FIELD_CONTRACT_ABI = 'lok26-unstable-tail-v3'
CURRENT_FIELD_UPDATE_CONTRACT_ABI = 'lok26-unstable-tail-v4'
VISIBLE_PAGE_GEOMETRY_CONTRACT_ABI = 'lok26-unstable-tail-v5'


def extract(dst, commit, *paths):
    blob = subprocess.check_output(['git', 'archive', commit, '--', *paths], cwd=ROOT)
    with tarfile.open(fileobj=io.BytesIO(blob)) as archive:
        archive.extractall(dst, filter='data')


def writer_exports(build, runtime, files, meta, digest):
    """Pin both export filters and Writer HTML's Forms dependency together."""
    libraries = ('libpdffilterlo.so', 'libwpftwriterlo.so',
                 'libwriterperfectlo.so', 'libwpg-0.3-lo.so.3', 'libfrmlo.so')
    components = ('filter/source/pdf/pdffilter.component',
                  'writerperfect/source/writer/wpftwriter.component', 'forms/util/frm.component')
    paths = ['instdir/program/' + name for name in libraries]
    paths += ['workdir/ComponentTarget/' + name for name in components]
    assert all((build / path).resolve(strict=True).is_relative_to(build) for path in paths)
    extra = {path: PAIR['sha'](build / path) for path in paths}
    assert hashlib.sha256(json.dumps(extra, sort_keys=True).encode()).hexdigest() == digest
    for name in libraries:
        rel = 'program/' + name
        assert rel not in files
        shutil.copyfile(build / 'instdir' / rel, runtime / rel)
        files[rel] = extra['instdir/' + rel]

    # Preserve the original registry in the new stage, outside its runtime.
    registry = 'program/services/services.rdb'
    assert PAIR['sha'](runtime / registry) == meta['candidate'][registry]
    (runtime / registry).rename(runtime.parent / 'before-exports.rdb')
    expected = meta['components'] | {
        k: v for k, v in extra.items() if k.endswith('.component')}
    packed = STAGE['services'](
        build, runtime / 'program', runtime.parent, expected.keys())
    assert packed == expected
    files[registry] = PAIR['sha'](runtime / registry)
    required = {'com.sun.star.comp.PDF.PDFFilter', 'com.sun.star.comp.Writer.EPUBExportFilter'}
    tree = ET.parse(runtime / registry)
    assert required <= {item.attrib['name'] for item in tree.iterfind('.//{*}implementation')}
    assert tree.find('.//{*}service[@name="com.sun.star.form.Forms"]') is not None
    return dict(inputs=digest, registry=files[registry])


def model_layer(args, meta):
    pristine, build, digest = args.model_build
    build = Path(build).resolve(strict=True)
    sha = PAIR['sha']
    library = build / 'instdir' / OFFICE
    assert sha(build / 'config_host.mk') == meta['config']
    assert library.resolve(strict=True).is_relative_to(build)
    assert sha(library) == digest != meta['candidate'][OFFICE]
    STAGE['verify_sources'](Path(pristine).resolve(strict=True), build, model=True,
                            counts=bool(args.count_library), history=args.history_result,
                            selected_tab=args.selected_tab, savepoint=args.typing_savepoint,
                            annotation=bool(args.annotation_vcl), properties=args.properties,
                            height=args.font_height, alignment=args.physical_alignment,
                            legacy_direction=bool(args.legacy_direction),
                            page_style=bool(args.page_style_status),
                            character_state=args.character_state,
                            script_character_state=args.script_character_state,
                            character_transaction=args.character_transaction,
                            character_state_getter=args.character_state_getter,
                            character_history_receipt=args.character_history_receipt,
                            current_field_identity=args.current_field_identity,
                            current_field_update=args.current_field_update,
                            visible_page_geometry=args.visible_page_geometry)
    patch = ROOT / 'engine/patches/26.8.3.1/0002-kit-model-readonly.patch'
    assert sha(patch) == 'd83bda10fa8fb6415ab38314867ce47ed60cdbd2d948a4a5db50afe743155998'
    return library, dict(patch=sha(patch),
                         source=STAGE['MODEL_VISIBLE_PAGE_GEOMETRY_PATCHED'
                                      if args.visible_page_geometry else
                                      'MODEL_CURRENT_FIELD_UPDATE_PATCHED' if args.current_field_update else
                                      'MODEL_CURRENT_FIELD_IDENTITY_PATCHED'
                                      if args.current_field_identity else
                                      'MODEL_CHARACTER_STATE_GETTER_PATCHED'
                                      if args.character_state_getter else
                                      'MODEL_CHARACTER_TRANSACTION_PATCHED'
                                      if args.character_transaction else 'MODEL_PATCHED'],
                         library=digest,
                         overlay=sha(HERE / 'model-access.patch'), reader=sha(HERE / 'KitModelAccess.h'))


def count_labels(pristine, dest):
    """Extract stock English UI resources only from the reviewed 26.8.3.1 input."""
    base = Path(pristine).resolve(strict=True)
    ui = base / 'sw/uiconfig/swriter/ui/wordcount.ui'
    digest = PAIR['sha'](ui)
    assert digest == '8e6ab36af4a24b6c90a97654e4619ce8b4d9a2752e04e438782cd8796cf2c952'
    tree = ET.parse(ui)
    ids = {'title': 'WordCountDialog', 'selectionLabel': 'label9', 'documentLabel': 'label10',
           'wordsLabel': 'label1', 'charactersIncludingSpacesLabel': 'label2',
           'charactersExcludingSpacesLabel': 'label3', 'cjkLabel': 'cjkcharsft',
           'standardizedPagesLabel': 'standardizedpages', 'commentsLabel': 'lbComments',
           'closeLabel': 'close'}
    with dest.open('x') as out:
        print('#pragma once\n#include <QVariantMap>\nnamespace lm {', file=out)
        print('inline QVariantMap kitCountLabels() { return {', file=out)
        for key, item in ids.items():
            prop = 'title' if key == 'title' else 'label'
            path = f'.//object[@id="{item}"]/property[@name="{prop}"]'
            label = tree.findtext(path)
            assert label and label.isascii() and len(label) <= 512
            value = label.removeprefix('_') if item == 'close' else label
            print('    {"' + key + '", QStringLiteral(' + json.dumps(value) + ')},', file=out)
        print('}; }\n}', file=out)
    return {'ui': digest, 'labels': PAIR['sha'](dest)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('pair', type=Path)
    parser.add_argument('sha256', help='Reviewed pair digest from the document gate')
    parser.add_argument('out', type=Path)
    parser.add_argument('--model-build', nargs=3, metavar=('PRISTINE', 'GBUILD', 'LIB_SHA256'),
                        help='Add only the independently built model snapshot to the verified pair')
    parser.add_argument('--restart-profile', action='store_true',
                        help='Keep a session-owned installation URL across a confirmed helper crash')
    parser.add_argument('--count-library', metavar='LIBSW_SHA256',
                        help='Add the reviewed Writer count snapshot to the model build')
    parser.add_argument('--history-result', action='store_true',
                        help='Verify that the same Writer library includes the single-step result')
    parser.add_argument('--selected-tab', action='store_true',
                        help='Verify the single text selection keyboard navigation patch')
    parser.add_argument('--typing-savepoint', action='store_true',
                        help='Verify the bounded Writer typing group change')
    parser.add_argument('--history-input', action='store_true',
                        help='Bind history responses to dispatched text input in the single-owner stage')
    parser.add_argument('--count-consumer', action='store_true',
                        help='Read pinned Writer statistics without a JSDialog')
    parser.add_argument('--annotation-vcl', metavar='VCL_SHA256',
                        help='Use the reviewed tiled comment coordinate fix in the count stage')
    parser.add_argument('--properties', action='store_true',
                        help='Use the bounded live Writer properties stage after 0007')
    parser.add_argument('--writer-exports', metavar='EXPORT_INPUTS_SHA256',
                        help='Add the pinned PDF, EPUB and HTML dependencies and tested keyword editor')
    parser.add_argument('--font-height', action='store_true',
                        help='Recheck the current Writer font size on text context changes')
    parser.add_argument('--physical-alignment', action='store_true',
                        help='Report the displayed side for logical Writer alignment in Kit')
    parser.add_argument('--legacy-direction', metavar='XO_SHA256',
                        help='Preserve Writer 25.8 direction on import in the pinned experimental Kit')
    parser.add_argument('--clean-restart', action='store_true',
                        help='Retain a crashed helper namespace only for clean recovery')
    parser.add_argument('--command-context', action='store_true',
                        help='Publish the post-dispatch Writer selection and text on the same turn')
    parser.add_argument('--page-style-status', metavar='SFX_SHA256',
                        help='Subscribe to native Writer page style status in the pinned Kit')
    parser.add_argument('--character-state', action='store_true',
                        help='Read merged Writer character state without opening a dialog')
    parser.add_argument('--script-character-state', action='store_true',
                        help='Resolve Writer character state through the official script-aware slots')
    parser.add_argument('--character-consumer', action='store_true',
                        help='Stage the typed Modern Writer character-state consumer')
    parser.add_argument('--character-transaction', action='store_true',
                        help='Use the bounded atomic Writer character-format transaction')
    parser.add_argument('--character-transaction-consumer', action='store_true',
                        help='Stage the Modern basic Character dialog transaction consumer')
    parser.add_argument('--character-state-getter', action='store_true',
                        help='Use the dedicated manifest-bound Writer character-state getter')
    parser.add_argument('--character-history-receipt', action='store_true',
                        help='Use transaction-local authoritative Writer history counts')
    parser.add_argument('--current-field-identity', action='store_true',
                        help='Expose the authoritative current Writer field identity snapshot')
    parser.add_argument('--current-field-update', action='store_true',
                        help='Use the identity-correlated current Writer field semantic operation')
    parser.add_argument('--visible-page-geometry', action='store_true',
                        help='Expose the atomic Writer visible-page geometry snapshot')
    parser.add_argument('--engine-contract', action='store_true',
                        help='Require the manifest-bound Engine RFC 0.1 capability contract')
    parser.add_argument('--xmlsec-library', metavar='XSEC_SHA256',
                        help='Use the same-source XML security relink for the current system ABI')
    args = parser.parse_args()
    if args.xmlsec_library and not args.character_state:
        parser.error('The bounded XML security relink is only admitted by the character-state stage')
    if args.script_character_state and not args.character_state:
        parser.error('Script-aware character state requires the character-state stage')
    if args.character_transaction and not args.script_character_state:
        parser.error('Character transaction requires script-aware character state')
    if args.character_transaction_consumer and not (
            args.character_transaction and args.character_consumer):
        parser.error('Character transaction consumer requires the typed state consumer and Core transaction')
    if args.character_state_getter and not (
            args.character_transaction_consumer and args.engine_contract):
        parser.error('Character-state getter requires the complete manifest-bound transaction stage')
    if args.engine_contract and not args.character_state_getter:
        parser.error('Engine contract requires the dedicated Writer character-state getter')
    if args.character_history_receipt and not (
            args.character_state_getter and args.engine_contract):
        parser.error('Character history receipt requires the complete Engine contract stage')
    if args.current_field_identity and not (
            args.character_history_receipt and args.engine_contract):
        parser.error('Current-field identity requires the history-receipt Engine stage')
    if args.current_field_update and not (
            args.current_field_identity and args.engine_contract):
        parser.error('Current-field update requires the manifest-bound identity stage')
    if args.visible_page_geometry and not (
            args.current_field_update and args.engine_contract):
        parser.error('Visible-page geometry requires the complete current-field Engine stage')
    if args.character_consumer and not (
            args.script_character_state and args.command_context and
            args.clean_restart and args.restart_profile and args.count_consumer and
            args.font_height):
        parser.error('Character consumer requires the complete guarded character stage')
    if args.character_state and (not args.page_style_status or not args.count_library):
        parser.error('Character state requires the complete page-style Writer stage')
    if args.page_style_status is not None and (
            not args.page_style_status or not args.legacy_direction or not args.command_context):
        parser.error('Page style status requires a digest and the command-context/legacy-direction stage')
    if args.command_context and not args.clean_restart:
        parser.error('Command context requires the pinned clean restart stage')
    if args.clean_restart and not (args.restart_profile and args.font_height):
        parser.error('Clean recovery requires the owned profile and pinned formatting client')
    if args.legacy_direction is not None and (not args.legacy_direction or not args.physical_alignment):
        parser.error('Legacy direction requires the physical alignment stage and an XO digest')
    if args.physical_alignment and not args.font_height:
        parser.error('Physical alignment requires the pinned Writer height stage')
    if args.font_height and not args.writer_exports:
        parser.error('Font height requires the pinned Writer export stage')
    if args.writer_exports is not None and (not args.properties or not args.writer_exports):
        parser.error('Writer exports requires the properties stage and a digest')
    if args.properties and not args.annotation_vcl:
        parser.error('Properties requires the annotation stage')
    if args.annotation_vcl is not None and (not args.annotation_vcl or not args.count_consumer):
        parser.error('Annotation rendering requires the count stage and a VCL digest')
    if args.count_consumer and not args.history_input:
        parser.error('Count consumer requires the reviewed history client')
    if args.history_input and not args.typing_savepoint:
        parser.error('History input requires the pinned single-owner typing stage')
    if args.restart_profile and not args.model_build:
        parser.error('Restart differential requires the model veto')
    if args.count_library and not args.model_build:
        parser.error('Count differential requires the model build')
    if args.history_result and not args.count_library:
        parser.error('History differential requires the Writer count stage')
    if args.selected_tab and not args.history_result:
        parser.error('Selected Tab differential requires the history stage')
    if args.typing_savepoint and not args.selected_tab:
        parser.error('Typing differential requires the selected Tab stage')
    out = args.out.resolve()
    local = ROOT / '.local'
    if (not __debug__ or local.is_symlink() or not out.is_relative_to(local)
            or out.exists() or args.out.is_symlink()):
        parser.error('Use active assertions and a fresh private directory below .local')
    pair = args.pair.resolve(strict=True)
    meta = PAIR['check_pair'](pair, args.sha256)
    PAIR['require_writer'](pair / 'candidate', docx=True)
    assert (meta['tree'] == STAGE['REVIEWED_PAIR_TREE'] and
            meta['entry'] == STAGE['PATCHED'])
    if args.model_build:
        library, layer = model_layer(args, meta)
    if args.annotation_vcl:
        build = Path(args.model_build[1]).resolve(strict=True)
        vcl = build / 'instdir' / PAIR['VCL']
        patch = ROOT / 'engine/patches/26.8.3.1/0007-kit-tiled-annotation-units.patch'
        assert PAIR['sha'](patch) == '969cfb292dd976a2fd1dc085c6a92e5af25500bc8fc61d0ef9dd7c18657ec319'
        assert vcl.resolve(strict=True).is_relative_to(build)
        assert PAIR['sha'](vcl) == args.annotation_vcl != meta['candidate'][PAIR['VCL']]
        annotation = dict(library=args.annotation_vcl, patch=PAIR['sha'](patch),
                          source=STAGE['ANNOTATION'][2])
    if args.count_library:
        build = Path(args.model_build[1]).resolve(strict=True)
        writer = build / 'instdir' / WRITER
        assert writer.resolve(strict=True).is_relative_to(build)
        assert PAIR['sha'](writer) == args.count_library != meta['candidate'][WRITER]
        patch = ROOT / 'engine/patches/26.8.3.1/0003-writer-count-snapshot.patch'
        assert PAIR['sha'](patch) == 'e8de9e15e982deb4a6fd82d5004ae0d4c0cf6a15d84877c18d15f45484c2e93b'
        counts = dict(source=STAGE['VISIBLE_PAGE_GEOMETRY_PATCHED'
                                   if args.visible_page_geometry else
                                   'CURRENT_FIELD_UPDATE_PATCHED' if args.current_field_update else
                                   'CURRENT_FIELD_IDENTITY_PATCHED'
                                   if args.current_field_identity else
                                   'CHARACTER_HISTORY_RECEIPT_PATCHED'
                                   if args.character_history_receipt else
                                   'SCRIPT_CHARACTER_STATE_PATCHED'
                                   if args.script_character_state and not args.character_transaction else
                                   'CHARACTER_STATE_GETTER_PATCHED'
                                   if args.character_state_getter else
                                   'CHARACTER_TRANSACTION_PATCHED'
                                   if args.character_transaction else
                                   'CHARACTER_STATE_PATCHED' if args.character_state else
                                   'HEIGHT_PATCHED' if args.font_height else
                                   'PROPERTIES_PATCHED' if args.properties else 'COUNTS_PATCHED'],
                      library=args.count_library,
                      patch=PAIR['sha'](patch))
        if args.history_result:
            history = ROOT / 'engine/patches/26.8.3.1/0004-writer-history-result.patch'
            assert PAIR['sha'](history) == '4b94cf47eadbb2279fc7ab5fdeff408950b482e966bb82d20218a005b44117b5'
            counts['history'] = dict(patch=PAIR['sha'](history),
                                     sources={str(f): digest for f, _, digest in STAGE['HISTORY']})
    if args.selected_tab:
        patch = ROOT / 'engine/patches/26.8.3.1/0005-writer-selected-tab.patch'
        assert PAIR['sha'](patch) == '7703eeb3af6f6d69bad0bb803a2c26d9c2f75fc2c8a984e94f8307f20e25e958'
        selection = dict(patch=PAIR['sha'](patch), source=STAGE['SELECTED_TAB'][2])
    if args.typing_savepoint:
        patch = ROOT / 'engine/patches/26.8.3.1/0006-writer-typing-savepoint.patch'
        assert PAIR['sha'](patch) == '69cce32a7d6091b302600d605b6f89f8a4b7ab1c100c71782c774bc4b77a8691'
        typing = dict(patch=PAIR['sha'](patch),
                      sources={str(f): digest for f, _, digest in STAGE['SAVEPOINT']})
    if args.character_state:
        patch = ROOT / 'engine/patches/26.8.3.1/0013-writer-character-state.patch'
        assert PAIR['sha'](patch) == '1d52f418da47f14c0591e13049806f95a45bf2a69d2622d91f7bfd5ce69d2d1f'
        character_state = dict(core=PAIR['sha'](patch),
                               source=STAGE['VISIBLE_PAGE_GEOMETRY_PATCHED'
                                            if args.visible_page_geometry else
                                            'CURRENT_FIELD_UPDATE_PATCHED' if args.current_field_update else
                                            'CURRENT_FIELD_IDENTITY_PATCHED'
                                            if args.current_field_identity else
                                            'CHARACTER_HISTORY_RECEIPT_PATCHED'
                                            if args.character_history_receipt else
                                            'CHARACTER_STATE_GETTER_PATCHED'
                                            if args.character_state_getter else
                                            'CHARACTER_TRANSACTION_PATCHED'
                                            if args.character_transaction else
                                            'SCRIPT_CHARACTER_STATE_PATCHED'
                                            if args.script_character_state else
                                            'CHARACTER_STATE_PATCHED'],
                               library=args.count_library)
        if args.script_character_state:
            script_patch = (ROOT / 'engine/patches/26.8.3.1'
                             / '0014-writer-script-character-state.patch')
            assert PAIR['sha'](script_patch) == 'c1cc22bf1015695728fe42344911f17199c257db5752477da6f7dbe26fd943f4'
            character_state['scriptCore'] = PAIR['sha'](script_patch)
    if args.character_transaction:
        patch = ROOT / 'engine/patches/26.8.3.1/0015-writer-character-format-transaction.patch'
        assert PAIR['sha'](patch) == '9fb3a528e4b89b5893dc1fe622995f2aa941fb935d609b02a4df4ba92ff8bf32'
        character_transaction = dict(
            core=PAIR['sha'](patch),
            source=STAGE['VISIBLE_PAGE_GEOMETRY_PATCHED'
                         if args.visible_page_geometry else
                         'CURRENT_FIELD_UPDATE_PATCHED' if args.current_field_update else
                         'CURRENT_FIELD_IDENTITY_PATCHED'
                         if args.current_field_identity else
                         'CHARACTER_HISTORY_RECEIPT_PATCHED'
                         if args.character_history_receipt else
                         'CHARACTER_STATE_GETTER_PATCHED' if args.character_state_getter else
                         'CHARACTER_TRANSACTION_PATCHED'],
            header=('251198cfc783427deb2dcd26f962ef3880cdeb9474e77c5050ac4ded5546b822'
                    if args.visible_page_geometry else
                    '7ffba51945161905b6f815bd76e0f2a82a0009de9046dfac48ea6bf4e5525761'
                    if args.current_field_update else
                    '0854790df5293f216388ccf0aa43efb8da073ec49bc2f44a6e83af399924fb3b'
                    if args.current_field_identity else
                    '4944bcf25cd220eceae04fdb1f982cdd05357aefd10c5f387733ccd00a561be4'
                    if args.character_state_getter else
                    '6e28268efd0ac0239c2572f1a2011f2de20f51781cd99f3b6b7e5cdb2d241f0c'),
            libraries=dict(office=args.model_build[2], writer=args.count_library,
                           vcl=args.annotation_vcl, sfx=args.page_style_status))
        if args.character_history_receipt:
            receipt_patch = (ROOT / 'engine/patches/26.8.3.1'
                             / '0017-writer-character-history-receipt.patch')
            assert PAIR['sha'](receipt_patch) == \
                '9c8e06c18365d8c013d4b42037d0f0bcd999165533aa8cce23ff02e44427c876'
            character_transaction['receiptCore'] = PAIR['sha'](receipt_patch)
    if args.character_state_getter:
        patch = ROOT / 'engine/patches/26.8.3.1/0016-writer-character-state-getter.patch'
        assert PAIR['sha'](patch) == 'e32a6b2ad1189b44297560162a937bd2a598f5a3a6662ade2b06ed5bd8ab1238'
        character_state_getter = dict(
            core=PAIR['sha'](patch),
            source=STAGE['VISIBLE_PAGE_GEOMETRY_PATCHED'
                         if args.visible_page_geometry else
                         'CURRENT_FIELD_UPDATE_PATCHED' if args.current_field_update else
                         'CURRENT_FIELD_IDENTITY_PATCHED'
                         if args.current_field_identity else
                         'CHARACTER_HISTORY_RECEIPT_PATCHED'
                         if args.character_history_receipt else
                         'CHARACTER_STATE_GETTER_PATCHED'],
            header=character_transaction['header'],
            libraries=dict(office=args.model_build[2], writer=args.count_library,
                           vcl=args.annotation_vcl))
    if args.current_field_identity:
        patch = ROOT / 'engine/patches/26.8.3.1/0018-writer-current-field-identity.patch'
        assert PAIR['sha'](patch) == 'ae612d966924f24fbeb1f9ba2ff40c6e6d8fb2f6ed1ca24457eedf0d32b4f413'
        current_field_identity = dict(
            core=PAIR['sha'](patch),
            source=STAGE['VISIBLE_PAGE_GEOMETRY_PATCHED'
                         if args.visible_page_geometry else
                         'CURRENT_FIELD_UPDATE_PATCHED' if args.current_field_update else
                         'CURRENT_FIELD_IDENTITY_PATCHED'],
            header=character_transaction['header'],
            libraries=dict(office=args.model_build[2], writer=args.count_library,
                           vcl=args.annotation_vcl))
    if args.current_field_update:
        patch = ROOT / 'engine/patches/26.8.3.1/0019-writer-current-field-update.patch'
        assert PAIR['sha'](patch) == \
            'af220c09ba902762f444942ab6eba7d06cd44ba81a27544e94ee38932a607520'
        current_field_update = dict(
            core=PAIR['sha'](patch),
            source=STAGE['VISIBLE_PAGE_GEOMETRY_PATCHED'
                         if args.visible_page_geometry else 'CURRENT_FIELD_UPDATE_PATCHED'],
            header=character_transaction['header'],
            identityCore=current_field_identity['core'],
            identityHeader=current_field_identity['header'],
            libraries=dict(office=args.model_build[2], writer=args.count_library,
                           vcl=args.annotation_vcl))
    if args.visible_page_geometry:
        patch = ROOT / 'engine/patches/26.8.3.1/0020-writer-visible-page-geometry.patch'
        ruler_patch = ROOT / 'engine/patches/26.8.3.1/0021-writer-visible-page-print-bounds.patch'
        assert PAIR['sha'](patch) == \
            '01f9c8a1d9a2496194cc962175d1ef875dcdb574f059142acb008b8825b5c2c9'
        assert PAIR['sha'](ruler_patch) == \
            'b208712b6edb44620911b90d9955485b236897911bbc9fd0446d6958cd7f0585'
        visible_geometry_reader = HERE / 'KitVisiblePageGeometry.h'
        visible_geometry_consumer = HERE / 'visible-page-geometry-consumer.patch'
        visible_geometry_tests = HERE / 'visible-page-geometry-tests.patch'
        assert PAIR['sha'](visible_geometry_reader) == \
            '190575d316f4bda5505ea0a54db940323f87f76ea6370ad2a381ca1eaf76845b'
        assert PAIR['sha'](visible_geometry_consumer) == \
            '767e1e958e847d9e47492f5090408cc7292bc897c930e45c7847c750bb8948ba'
        assert PAIR['sha'](visible_geometry_tests) == \
            '5ce9bf73fe26fe35be495eed40f41c7fc85128d180c6dc00cdfca6ab7babeeef'
        visible_page_geometry = dict(
            core=PAIR['sha'](patch),
            rulerCore=PAIR['sha'](ruler_patch),
            source=STAGE['VISIBLE_PAGE_GEOMETRY_PATCHED'],
            header=character_transaction['header'],
            reader=PAIR['sha'](visible_geometry_reader),
            consumer=PAIR['sha'](visible_geometry_consumer),
            tests=PAIR['sha'](visible_geometry_tests),
            libraries=dict(office=args.model_build[2], writer=args.count_library,
                           vcl=args.annotation_vcl))
    out.mkdir(mode=0o700)
    src, runtime = out / 'src', out / 'runtime'
    extract(src, MODERN)
    if args.clean_restart:
        extract(src, RESTART_TEST, 'tests/writer/WriterCharacterStylesTests.cpp')
    if args.physical_alignment:
        patch = ROOT / 'engine/patches/26.8.3.1/0010-writer-kit-alignment.patch'
        assert PAIR['sha'](patch) == '9b9490353a0a3db705f3c4e6c74b7898d603e3d2a1493789f6a9fddcdf2d2878'
        alignment = dict(core=PAIR['sha'](patch), source=STAGE['ALIGNMENT'][2])
        extract(src, PARAGRAPH_TEST, 'tests/ui/ClassicParagraphListsUiTests.cpp')
    if args.writer_exports:
        extract(src, KEYWORDS, 'qml/Main.qml', 'tests/ui/ClassicExportMetadataUiTests.cpp')
    # Reuse the quarantined ABI checks and unsupported-dialog refusals. Keep
    # Modern RuntimeConfig (unipoll). Recovery policy stays on the client side.
    extract(src, ADAPTER, 'CMakeLists.txt', 'engine/lok26', 'engine/LokAdapter.h',
            'engine/LibreOfficeWorker.cpp', 'engine/LibreOfficeWorker.h',
            'tests/writer/WriterTableStructureTests.cpp')
    overlay = HERE / 'helper-overlay.patch'
    overlays = [overlay]
    if args.engine_contract:
        overlays.extend((HERE / 'engine-contract.patch',
                         HERE / 'engine-contract-admission.patch'))
        if args.current_field_identity:
            field_contract = HERE / 'current-field-contract.patch'
            assert PAIR['sha'](field_contract) == \
                'df87bd1ed59744efad96308b2ac189760ef84b08167e6094d19abce19108f3d0'
            overlays.append(field_contract)
        if args.current_field_update:
            field_update_contract = HERE / 'current-field-update-contract.patch'
            overlays.append(field_update_contract)
        if args.visible_page_geometry:
            visible_geometry_contract = HERE / 'visible-page-geometry-contract.patch'
            assert PAIR['sha'](visible_geometry_contract) == \
                '0f746651f61f6a39948b3c4fca058e5aec15ab8f393f4eebfd97c323a6568135'
            overlays.append(visible_geometry_contract)
    if args.model_build:
        overlays.append(HERE / 'model-access.patch')
        shutil.copyfile(HERE / 'KitModelAccess.h', src / 'engine/KitModelAccess.h')
    if args.restart_profile:
        engine = src / 'engine/LibreOfficeEngine.cpp'
        assert PAIR['sha'](engine) == '1d685dd63a67ff1d1cd566d423a054ec9d3589526d907be160b493ff67eadd08'
        profile = HERE / 'owned-profile.patch'
        assert PAIR['sha'](profile) == 'efbe68a58b154cf36c054dfed5f0204e092815851cd8857fd4569c73e5205a4d'
        overlays.append(profile)
    for patch in overlays:
        subprocess.run(['patch', '--batch', '--fuzz=0', '-p1', '-i', patch], cwd=src, check=True)
    if args.restart_profile:
        assert PAIR['sha'](engine) == 'f940359155687f805f9ba65c6d558bacc74becc366ed72622d48a62f316b8aee'
    if args.history_input:
        menu = HERE / 'history-input.patch'
        assert PAIR['sha'](menu) == '5eaaa4c3cc7bf2dbf75069177c123d095652e511d8b153de898624d9ecd6eae4'
        subprocess.run(['patch', '--batch', '--fuzz=0', '-p1', '-i', menu], cwd=src, check=True)
        assert PAIR['sha'](engine) == '727e6639b42bf11babcdf7021a506e8409410dfe1a83175d60c7dea9e739bf7e'
    if args.count_consumer:
        counts_patch = HERE / 'count-consumer.patch'
        reader = HERE / 'KitWordCount.h'
        assert PAIR['sha'](counts_patch) == '322cb49584a2651e854164eb65b499f322e6649fbcb64d93e20a7689978f507e'
        assert PAIR['sha'](reader) == 'eb45197919af403c09a06fdd9a044564357c9024b97ba7b36da87435b81a0a56'
        view = count_labels(args.model_build[0], src / 'engine/KitCountLabels.h')
        view.update(patch=PAIR['sha'](counts_patch), reader=PAIR['sha'](reader))
        annotations = HERE / 'count-annotations.patch'
        assert PAIR['sha'](annotations) == '93813d896bd7d969380609cfedcd7848bbf2962d891fc1822618de86e5e28ecb'
        view['annotationTest'] = PAIR['sha'](annotations)
        subprocess.run(['patch', '--batch', '--fuzz=0', '-p1', '-i', annotations], cwd=src, check=True)
        shutil.copyfile(reader, src / 'engine/KitWordCount.h')
        subprocess.run(['patch', '--batch', '--fuzz=0', '-p1', '-i', counts_patch], cwd=src, check=True)
    if args.properties:
        core = ROOT / 'engine/patches/26.8.3.1/0008-writer-properties-snapshot.patch'
        header = HERE / 'KitDocumentProperties.h'
        client = HERE / 'properties-consumer.patch'
        properties = dict(core=PAIR['sha'](core), reader=PAIR['sha'](header), client=PAIR['sha'](client))
        assert properties == dict(
            core='caaecc20757f823a5ae5090c431a9790b4e5f31da6655664d312caf97abe8312',
            reader='3929e70839896f2a90349fe5431e857e541340e0ee0ab12c2cee3a476c52340c',
            client='87c8e2e59520260f824330fe2d4070b804b652e2f9618ecc34af45502503ba8b')
        shutil.copyfile(header, src / 'engine/KitDocumentProperties.h')
        subprocess.run(['patch', '--batch', '--fuzz=0', '-p1', '-i', client], cwd=src, check=True)
    if args.font_height:
        core = ROOT / 'engine/patches/26.8.3.1/0009-writer-font-height.patch'
        client = HERE / 'height-consumer.patch'
        height = dict(core=PAIR['sha'](core), client=PAIR['sha'](client))
        assert height == dict(
            core='d08bf1776cf25b31439f0ef50669c453e332b57509aaa1b6fa8b3a80bc0d3f4a',
            client='62a7bcc2804b5039b3e9824219f333b1c57888a6561924f87c11988f77c7b671')
        subprocess.run(['patch', '--batch', '--fuzz=0', '-p1', '-i', client], cwd=src, check=True)
    if args.clean_restart:
        restart = HERE / 'clean-restart.patch'
        assert PAIR['sha'](restart) == 'fa8f7edc5bd5c1853062b95d2f62618b3c3692ba0243ba8aae9d735ad5f2c9d5'
        subprocess.run(['patch', '--batch', '--fuzz=0', '-p1', '-i', restart], cwd=src, check=True)
        assert PAIR['sha'](src / 'engine/LibreOfficeEngine.h') == '57709167dfd49abb164f4b87168afd05ba0843e2419f93e8a272bf2e1425eb23'
        assert PAIR['sha'](engine) == 'eea8a63412e33b1e439ae10b6ded5580713498df13edb9d6f7bbda83f4242008'
        assert PAIR['sha'](src / 'document/DocumentSession.cpp') == '3f71df9afe0dc32ff67b5bfc349545a6688396bdc634d809758cc5e81958c144'
        assert PAIR['sha'](src / 'tests/writer/WriterCharacterStylesTests.cpp') == '344ea814068c9b8102c21db37d7b66863484f0409c3e9121b1c69eaeb11cf430'
    if args.command_context:
        context = HERE / 'command-context.patch'
        worker = src / 'engine/LibreOfficeWorker.cpp'
        assert PAIR['sha'](context) == '0770922ddb30fc87f1dacc22a37aca8844cd37a48b4361d53a37f1b137435deb'
        assert PAIR['sha'](worker) == '3746fac74683b973405605b929872dd19929f39d36c8b25223d66bb85daa6f60'
        subprocess.run(['patch', '--batch', '--fuzz=0', '-p1', '-i', context], cwd=src, check=True)
        assert PAIR['sha'](worker) == 'd8ccf60fcf51afbf71df7b9a10866c37c2f283690b6ad3238ca8f89bda013e66'
        check = HERE / 'command-context-test.patch'
        test_source = src / 'tests/core/SessionLifecycleTests.cpp'
        assert PAIR['sha'](check) == '53c01c15329fa284ffcdcc3ccbeb888c83c4e7723d3d5ffb611dd2ff7b9835d2'
        assert PAIR['sha'](test_source) == '33e10f6e0c27527a9d08efdd76b3b8f12beb49253fcf5ce4059a96438b4fa5e7'
        subprocess.run(['patch', '--batch', '--fuzz=0', '-p1', '-i', check], cwd=src, check=True)
        assert PAIR['sha'](test_source) == '9c3f85c5e75c89316f404e3816a134c8c90467c3eb61895c01cb4308024d4d38'
    if args.character_consumer:
        reader = HERE / 'KitCharacterState.h'
        client = HERE / 'character-consumer.patch'
        character_consumer = dict(reader=PAIR['sha'](reader), client=PAIR['sha'](client))
        assert character_consumer == dict(
            reader='b635719c07a1f6206e9ae4bff21100601326929ebc1f3bde36cfb5425cfc458c',
            client='e07b4a3ab9d7ce7e83580f54874f06a6e53285905ad50ee731f975f24315b8f2')
        shutil.copyfile(reader, src / 'engine/KitCharacterState.h')
        subprocess.run(['patch', '--batch', '--fuzz=0', '-p1', '-i', client],
                       cwd=src, check=True)
    if args.character_transaction_consumer:
        reader = HERE / 'KitCharacterTransaction.h'
        client = HERE / 'character-transaction-consumer.patch'
        character_transaction_consumer = dict(
            reader=PAIR['sha'](reader), client=PAIR['sha'](client))
        assert character_transaction_consumer == dict(
            reader='9707478ed3005c35688e9df3bca0724ab89f54579e75fd1f934e3d62d7ad3c76',
            client='bf72ea50f997dcb6ff942f45225b3b75df61d7aac13ca5478f11906cfb30981b')
        shutil.copyfile(reader, src / 'engine/KitCharacterTransaction.h')
        subprocess.run(['patch', '--batch', '--fuzz=0', '-p1', '-i', client],
                       cwd=src, check=True)
        tests = HERE / 'character-transaction-tests.patch'
        assert PAIR['sha'](tests) == \
            '5112e1d11c3f7a16ee22c0b33cc100cf1d2707d7c4093cf55b516cb3a2030df0'
        subprocess.run(['patch', '--batch', '--fuzz=0', '-p1', '-i', tests],
                       cwd=src, check=True)
        character_transaction_consumer['tests'] = PAIR['sha'](tests)
    if args.character_state_getter:
        client = HERE / 'character-state-getter-consumer.patch'
        assert PAIR['sha'](client) == \
            '59db5539c22b2a53bf34f3662355071c4e7e00d4b73881f11169742090273809'
        subprocess.run(['patch', '--batch', '--fuzz=0', '-p1', '-i', client],
                       cwd=src, check=True)
        character_state_getter['consumer'] = PAIR['sha'](client)
    if args.current_field_identity:
        field_consumer = HERE / 'current-field-consumer.patch'
        assert PAIR['sha'](field_consumer) == \
            '15f09d1a66d8760fc787c9cc9536b4b31db744403de9f9137550cba2623b07e1'
        subprocess.run(['patch', '--batch', '--fuzz=0', '-p1', '-i', field_consumer],
                       cwd=src, check=True)
    if args.current_field_update:
        field_update_consumer = HERE / 'current-field-update-consumer.patch'
        field_update_reader = HERE / 'KitCurrentFieldUpdate.h'
        current_field_update['reader'] = PAIR['sha'](field_update_reader)
        current_field_update['consumer'] = PAIR['sha'](field_update_consumer)
        shutil.copyfile(field_update_reader,
                        src / 'engine/KitCurrentFieldUpdate.h')
        subprocess.run(
            ['patch', '--batch', '--fuzz=0', '-p1', '-i', field_update_consumer],
            cwd=src, check=True)
    if args.visible_page_geometry:
        shutil.copyfile(visible_geometry_reader,
                        src / 'engine/KitVisiblePageGeometry.h')
        subprocess.run(
            ['patch', '--batch', '--fuzz=0', '-p1', '-i',
             visible_geometry_consumer], cwd=src, check=True)
        subprocess.run(
            ['patch', '--batch', '--fuzz=0', '-p1', '-i',
             visible_geometry_tests], cwd=src, check=True)
    lok = src / 'engine/lok26'
    headers = json.loads((lok / 'headers.json').read_bytes())
    assert headers['sourceCommit'] == meta['pristine']
    assert len(headers['files']) == 4
    for file in headers['files']:
        assert PAIR['sha'](lok / file['path']) == file['sha256']
    if args.character_transaction:
        core_header = (Path(args.model_build[1]) / 'include/LibreOfficeKit/LibreOfficeKit.h'
                       ).resolve(strict=True)
        assert core_header.is_relative_to(Path(args.model_build[1]).resolve(strict=True))
        assert PAIR['sha'](core_header) == character_transaction['header']
        target = lok / 'LibreOfficeKit/LibreOfficeKit.h'
        shutil.copyfile(core_header, target)
        header, = [item for item in headers['files']
                   if item['path'] == 'LibreOfficeKit/LibreOfficeKit.h']
        header['sha256'] = character_transaction['header']
        with (lok / 'headers.json').open('w') as stream:
            json.dump(headers, stream, indent=2)
            stream.write('\n')
    shutil.copytree(pair / 'candidate', runtime)
    assert PAIR['inventory'](runtime) == meta['candidate']
    files = meta['candidate'].copy()
    if args.model_build:
        shutil.copyfile(library, runtime / OFFICE)
        files[OFFICE] = layer['library']
        if args.count_library:
            shutil.copyfile(writer, runtime / WRITER)
            files[WRITER] = counts['library']
        if args.count_consumer:
            # Writer constructs SwAnnotationWin even on the headless Kit path.
            # Match UIConfig_swriter's resource path without changing the control.
            ui = Path(args.model_build[0]) / 'sw/uiconfig/swriter/ui/annotation.ui'
            rel = 'share/config/soffice.cfg/modules/swriter/ui/annotation.ui'
            digest = PAIR['sha'](ui)
            assert digest == '39d73bbff406d94bbf1f3dfab5b841749a8e448da79e99892cc9f03abe6280e5'
            assert rel not in files
            (runtime / rel).parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(ui, runtime / rel)
            files[rel] = digest
        if args.annotation_vcl:
            shutil.copyfile(vcl, runtime / PAIR['VCL'])
            files[PAIR['VCL']] = annotation['library']
        if args.writer_exports:
            exports = writer_exports(build, runtime, files, meta, args.writer_exports)
        if args.legacy_direction:
            patch = ROOT / 'engine/patches/26.8.3.1/0011-writer-legacy-direction.patch'
            assert PAIR['sha'](patch) == 'e18697d93f8f371c3b3f42e9074672d1726510498a9da0844b5401fb87079bff'
            rel = 'program/libxolo.so'
            lib = build / 'instdir' / rel
            assert lib.resolve(strict=True).is_relative_to(build)
            assert PAIR['sha'](lib) == args.legacy_direction != files[rel]
            direction = dict(core=PAIR['sha'](patch), source=STAGE['LEGACY_DIRECTION'][2],
                             library=args.legacy_direction)
            shutil.copyfile(lib, runtime / rel)
            files[rel] = direction['library']
        if args.page_style_status:
            patch = ROOT / 'engine/patches/26.8.3.1/0012-kit-page-style-status.patch'
            assert PAIR['sha'](patch) == '9905d47e67689d86461198a2006d18fd4e063b8c9c9f7871b330d42f81c6ae41'
            rel = 'program/libsfxlo.so'
            lib = build / 'instdir' / rel
            assert lib.resolve(strict=True).is_relative_to(build)
            assert PAIR['sha'](lib) == args.page_style_status != files[rel]
            status = dict(core=PAIR['sha'](patch), source=STAGE['PAGE_STYLE'][2],
                          library=args.page_style_status)
            shutil.copyfile(lib, runtime / rel)
            files[rel] = status['library']
        if args.xmlsec_library:
            lib = build / 'instdir' / XMLSEC
            assert lib.resolve(strict=True).is_relative_to(build)
            assert PAIR['sha'](lib) == args.xmlsec_library != files[XMLSEC]
            dynamic = subprocess.check_output(['readelf', '-d', lib], text=True)
            needed = sorted(re.findall(r'Shared library: \[([^]]+)\]', dynamic))
            assert len([name for name in needed if re.fullmatch(r'libxmlsec1-nss\.so\.\d+', name)]) == 1
            assert len([name for name in needed if re.fullmatch(r'libxmlsec1\.so\.\d+', name)]) == 1
            xmlsec = dict(library=args.xmlsec_library, needed=needed)
            shutil.copyfile(lib, runtime / XMLSEC)
            files[XMLSEC] = xmlsec['library']
        assert PAIR['inventory'](runtime) == files
    manifest = dict(schema=1, architecture='x86_64', sourceCommit=meta['pristine'],
                    pair=args.sha256, headers=headers, experimental=True,
                    files=[dict(path=p, sha256=d) for p, d in sorted(files.items())])
    if args.model_build:
        manifest['model'] = layer
    if args.count_library:
        manifest['counts'] = counts
    if args.selected_tab:
        manifest['selection'] = selection
    if args.typing_savepoint:
        manifest['typing'] = typing
    if args.history_input:
        manifest['historyInput'] = PAIR['sha'](menu)
    if args.count_consumer:
        manifest['countConsumer'] = view
    if args.annotation_vcl:
        manifest['annotation'] = annotation
    if args.properties:
        manifest['properties'] = properties
    if args.writer_exports:
        manifest['writerExports'] = exports
    if args.font_height:
        manifest['fontHeight'] = height
    if args.physical_alignment:
        manifest['physicalAlignment'] = alignment
    if args.legacy_direction:
        manifest['legacyDirection'] = direction
    if args.page_style_status:
        manifest['pageStyleStatus'] = status
    if args.character_state:
        manifest['characterState'] = character_state
    if args.character_consumer:
        manifest['characterConsumer'] = character_consumer
    if args.character_transaction:
        manifest['characterTransaction'] = character_transaction
    if args.character_transaction_consumer:
        manifest['characterTransactionConsumer'] = character_transaction_consumer
    if args.character_state_getter:
        manifest['characterStateGetter'] = character_state_getter
    if args.current_field_identity:
        manifest['currentFieldIdentity'] = current_field_identity
    if args.current_field_update:
        manifest['currentFieldUpdate'] = current_field_update
    if args.visible_page_geometry:
        manifest['visiblePageGeometry'] = visible_page_geometry
    if args.engine_contract:
        manifest['engineContract'] = dict(
            schema=1, id=ENGINE_CONTRACT_ID, version=ENGINE_CONTRACT_VERSION,
            abi=(VISIBLE_PAGE_GEOMETRY_CONTRACT_ABI
                 if args.visible_page_geometry else
                 CURRENT_FIELD_UPDATE_CONTRACT_ABI if args.current_field_update else
                 CURRENT_FIELD_CONTRACT_ABI if args.current_field_identity
                 else ENGINE_CONTRACT_ABI),
            baseSourceCommit=meta['pristine'],
            capabilities=[
                dict(id='writer.character-state', version=2,
                     binding='characterStateGetter'),
                dict(id='writer.character-format-transaction',
                     version=2 if args.character_history_receipt else 1,
                     binding='characterTransaction')]
            + ([dict(id='writer.current-field-identity', version=1,
                     binding='currentFieldIdentity')]
               if args.current_field_identity else [])
            + ([dict(id='writer.current-field-update', version=1,
                     binding='currentFieldUpdate')]
               if args.current_field_update else [])
            + ([dict(id='writer.visible-page-geometry', version=2,
                     binding='visiblePageGeometry')]
               if args.visible_page_geometry else []))
    if args.xmlsec_library:
        manifest['xmlSecurityRelink'] = xmlsec
    raw = json.dumps(manifest, sort_keys=True).encode()
    pin = hashlib.sha256(raw).hexdigest()
    with (runtime / 'manifest.json').open('xb') as f:
        f.write(raw)
    with (src / 'engine/KitPairPin.h').open('x') as f:
        f.write(f'inline constexpr char kitManifestPin[] = "{pin}";\n')
        if args.engine_contract:
            f.write(
                f'inline constexpr char kitEngineContractId[] = "{ENGINE_CONTRACT_ID}";\n'
                f'inline constexpr char kitEngineContractVersion[] = "{ENGINE_CONTRACT_VERSION}";\n'
                f'inline constexpr char kitEngineContractAbi[] = "{manifest["engineContract"]["abi"]}";\n'
                f'inline constexpr char kitCharacterStatePatch[] = "{character_state["core"]}";\n'
                f'inline constexpr char kitScriptCharacterStatePatch[] = "{character_state["scriptCore"]}";\n'
                f'inline constexpr char kitCharacterStateGetterPatch[] = "{character_state_getter["core"]}";\n'
                f'inline constexpr char kitCharacterStateSource[] = "{character_state["source"]}";\n'
                f'inline constexpr char kitCharacterTransactionPatch[] = "{character_transaction["core"]}";\n'
                f'inline constexpr char kitCharacterTransactionReceiptPatch[] = "{character_transaction.get("receiptCore", "")}";\n'
                f'inline constexpr char kitCharacterTransactionHeader[] = "{character_transaction["header"]}";\n')
            if args.current_field_identity:
                f.write(
                    f'inline constexpr char kitCurrentFieldIdentityPatch[] = "{current_field_identity["core"]}";\n'
                    f'inline constexpr char kitCurrentFieldIdentityHeader[] = "{current_field_identity["header"]}";\n')
            if args.current_field_update:
                f.write(
                    f'inline constexpr char kitCurrentFieldUpdatePatch[] = "{current_field_update["core"]}";\n'
                    f'inline constexpr char kitCurrentFieldUpdateHeader[] = "{current_field_update["header"]}";\n')
            if args.visible_page_geometry:
                f.write(
                    f'inline constexpr char kitVisiblePageGeometryPatch[] = "{visible_page_geometry["core"]}";\n'
                    f'inline constexpr char kitVisiblePageRulerPatch[] = "{visible_page_geometry["rulerCore"]}";\n'
                    f'inline constexpr char kitVisiblePageGeometryHeader[] = "{visible_page_geometry["header"]}";\n')
    identity = dict(modern=MODERN, adapter=ADAPTER, pair=args.sha256, manifest=pin,
                    overlay=PAIR['sha'](overlay), stage=PAIR['sha'](Path(__file__)))
    if args.model_build:
        identity['model'] = layer
    if args.restart_profile:
        identity['profileOverlay'] = PAIR['sha'](profile)
    if args.clean_restart:
        identity.update(cleanRestart=PAIR['sha'](restart), restartTest=RESTART_TEST)
    if args.count_library:
        identity['counts'] = counts
    if args.command_context:
        identity.update(commandContext=PAIR['sha'](context), worker=PAIR['sha'](worker),
                        contextTest=PAIR['sha'](check))
    if args.selected_tab:
        identity['selection'] = selection
    if args.typing_savepoint:
        identity['typing'] = typing
    if args.history_input:
        identity['historyInput'] = PAIR['sha'](menu)
    if args.count_consumer:
        identity['countConsumer'] = view
    if args.annotation_vcl:
        identity['annotation'] = annotation
    if args.properties:
        identity['properties'] = properties
    if args.writer_exports:
        identity.update(writerExports=exports, editor=KEYWORDS)
    if args.font_height:
        identity['fontHeight'] = height
    if args.physical_alignment:
        identity.update(physicalAlignment=alignment, paragraphTest=PARAGRAPH_TEST)
    if args.legacy_direction:
        identity['legacyDirection'] = direction
    if args.page_style_status:
        identity['pageStyleStatus'] = status
    if args.character_state:
        identity['characterState'] = character_state
    if args.character_consumer:
        identity['characterConsumer'] = character_consumer
    if args.character_transaction:
        identity['characterTransaction'] = character_transaction
    if args.character_transaction_consumer:
        identity['characterTransactionConsumer'] = character_transaction_consumer
    if args.character_state_getter:
        identity['characterStateGetter'] = character_state_getter
    if args.current_field_identity:
        identity['currentFieldIdentity'] = current_field_identity
        identity['currentFieldContractOverlay'] = PAIR['sha'](field_contract)
        identity['currentFieldConsumerOverlay'] = PAIR['sha'](field_consumer)
    if args.current_field_update:
        identity['currentFieldUpdate'] = current_field_update
        identity['currentFieldUpdateContractOverlay'] = PAIR['sha'](
            field_update_contract)
        identity['currentFieldUpdateConsumerOverlay'] = PAIR['sha'](
            field_update_consumer)
    if args.visible_page_geometry:
        identity['visiblePageGeometry'] = visible_page_geometry
        identity['visiblePageGeometryContractOverlay'] = PAIR['sha'](
            visible_geometry_contract)
        identity['visiblePageGeometryConsumerOverlay'] = PAIR['sha'](
            visible_geometry_consumer)
        identity['visiblePageGeometryTestOverlay'] = PAIR['sha'](
            visible_geometry_tests)
    if args.engine_contract:
        identity['engineContract'] = manifest['engineContract']
    if args.xmlsec_library:
        identity['xmlSecurityRelink'] = xmlsec
    with (out / 'identity.json').open('x') as f:
        json.dump(identity, f, indent=2)
    print(pin)


if __name__ == '__main__':
    main()
