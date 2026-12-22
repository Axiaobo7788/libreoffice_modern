"""Stage the headless experimental gbuild subset, never a product runtime."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import runpy
import shutil
import subprocess
from xml.etree import ElementTree as ET

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
ENTRY = runpy.run_path(str(HERE / 'check-entry.py'))
PAIR = runpy.run_path(str(HERE / 'check-kit-pair.py'))
sha = PAIR['sha']
# Sorted 26.8.3.1 core archive paths with file digests or verbatim symlink targets.
TREE = 'cc6ddb42975f2bebe835e5e894567daa9c63ecbeb17e49b37197d69e875f7c1a'
# The already reviewed writer-07 runtime pair records the exact temporary
# source-tree identity used when it was built. Keep that immutable pair pin
# distinct from the reproducible pristine source-tar pin above.
REVIEWED_PAIR_TREE = '2b2eb068ed3ddce0766d16665c5539405bc54553a1bf544bc574bd49b3cee6d4'
PATCHED = 'ed904b2bcd1fc7108d147dc083a6627d88cec746b9c31e0a66c927ab4c8bdaae'
MODEL = Path('desktop/source/lib/init.cxx')
MODEL_BASE = '5bc0f9eca29a4706e3cba401c94a2ba376560afbd45bdfe607714a073cb4f9e1'
MODEL_PATCHED = '08c4c2dde6747522bb467b91fe513ba5fb7d35428d832461aa0d432496543f6a'
MODEL_CHARACTER_TRANSACTION_PATCHED = '7b66722a2571e955add97f5648b459ece6e1642079daaf9f59a236be1eef7693'
MODEL_CHARACTER_STATE_GETTER_PATCHED = '7950787a62dbe08131e65ca0c9c7e5c60abc66e2f5891873a2eb9dfa83b15ee2'
MODEL_CURRENT_FIELD_IDENTITY_PATCHED = 'cf939a45a6aa4e9e6c4f0ad856f997d937b27b565c3bc10deb7eecdcc0cbb1e8'
MODEL_CURRENT_FIELD_UPDATE_PATCHED = '21e03dcbc122a3199747d63beaf1b897503e6aed61d5c5c6b79f11d9f035f678'
MODEL_VISIBLE_PAGE_GEOMETRY_PATCHED = '2866ccd0b88d5d2d6939288266cbab57a1563f47d630ed184ae034c40e99f0e2'
COUNTS = Path('sw/source/uibase/uno/loktxdoc.cxx')
COUNTS_BASE = '9229f45f50bad3ad4c3c6dbbb50acd3f4841ed6b3484845d40bfa11744dc72fd'
HEIGHT_PATCHED = 'df965de677d09139abf9b142109d2b866ab29d0f0987470f5e0627dac1785e82'
PROPERTIES_PATCHED = '97ecbe66340081a23a8daeecca7c09d6b0669eec28518fd0a52ece9ed68d5c69'
COUNTS_PATCHED = '4711ef0cbcdb87f3858412c1db54e5f1d90438701a1fa082202f2f47f25cc11d'
CHARACTER_STATE_PATCHED = '4099cec81b68efde699d75ff60962409360163b2693c81ddeb4b3076b79ddad2'
SCRIPT_CHARACTER_STATE_PATCHED = '2b235442e1cd3321ecbc9270fae83e193141a2fbb985a0b025a024bfcb45d4a6'
CHARACTER_TRANSACTION_PATCHED = '0fd42e76273eebb44957df536128ab1a5e166bf84d4d829a4c75a85863955e70'
CHARACTER_STATE_GETTER_PATCHED = 'a7401a5f7974d156fe2a134265a0998bb1c02ee54b7185380f544a4166da7a49'
CHARACTER_HISTORY_RECEIPT_PATCHED = 'eed7ac0bb61d3ffee6517708acdcc7acd4a8ec4a3d54a3021de8cbd7edcf9baf'
CURRENT_FIELD_IDENTITY_PATCHED = '8381ff15067268c09e85ce9acbce1633e7fe96a62eaac64526b10eff2a62e48b'
CURRENT_FIELD_UPDATE_PATCHED = 'fb0c4865eda736c4ecace9a8ec0e105df0defab4b76cf5d340c7638e7f1aae87'
VISIBLE_PAGE_GEOMETRY_PATCHED = '7da97e0d9464fc60fa586c0203ef053319198e4d5b291fc19e54f3acd86470b9'


CHARACTER_TRANSACTION = (
    (Path('include/LibreOfficeKit/LibreOfficeKit.h'),
     'b64561b8b1a19c7d06d91d52c821c68cf2fcbf0206d1cf0b742b4b0889c8cae4',
     '6e28268efd0ac0239c2572f1a2011f2de20f51781cd99f3b6b7e5cdb2d241f0c'),
    (Path('include/LibreOfficeKit/LibreOfficeKit.hxx'),
     '33e8b2ae6f520308d5394133d59e6f3d55711940b07ed0597ad7c8230ad306f1',
     '2100fe3886e118a8f5df2c69737da326a60efa24ab66e1fa65d2bbc6106e3f9f'),
    (Path('include/vcl/ITiledRenderable.hxx'),
     '7308df3ab5878a0a0070d1e5bd7f29f00bdca505e8eae280a8e85b55072892c0',
     '554fbe0383be3c781fa2fe5aaa40884ce180801a999b7680e7a75d18d7191db3'),
    (Path('sw/inc/unotxdoc.hxx'),
     '38a085c027557840cae9792b3b6a892abea5988afd8f0226b14d06b8c87041ff',
     '0ee1e3b715d60f245672e7cbe716337839fe954f1fd33a15f54c37777ef81f9e'),
    (Path('vcl/source/app/ITiledRenderable.cxx'),
     '7d41433dcfadeba2e8f6b6a115ffd97e886dadc27724d3ce46b146e50fad1991',
     '859e2ae79aea216267c38e78275e8c5959a13d24ceaf72a0b90d8350ca0c845f'),
)

CHARACTER_STATE_GETTER = (
    (Path('include/LibreOfficeKit/LibreOfficeKit.h'),
     'b64561b8b1a19c7d06d91d52c821c68cf2fcbf0206d1cf0b742b4b0889c8cae4',
     '4944bcf25cd220eceae04fdb1f982cdd05357aefd10c5f387733ccd00a561be4'),
    (Path('include/LibreOfficeKit/LibreOfficeKit.hxx'),
     '33e8b2ae6f520308d5394133d59e6f3d55711940b07ed0597ad7c8230ad306f1',
     'c0d2979f25cd0c97f455761acc35e5aae3c111b17924b97239dc9bef4e82a8a3'),
    (Path('include/vcl/ITiledRenderable.hxx'),
     '7308df3ab5878a0a0070d1e5bd7f29f00bdca505e8eae280a8e85b55072892c0',
     '4521b91e49da508ff10eefb7467a6df935bae889b66856237e557dd082a876d3'),
    (Path('sw/inc/unotxdoc.hxx'),
     '38a085c027557840cae9792b3b6a892abea5988afd8f0226b14d06b8c87041ff',
     '8bfd8fe1567e389f24894588f45138af8a6e7d2a1ad1c926d9bbe9e322f8df4c'),
    (Path('vcl/source/app/ITiledRenderable.cxx'),
     '7d41433dcfadeba2e8f6b6a115ffd97e886dadc27724d3ce46b146e50fad1991',
     '444976daac317b35f6d4040cac9c85136d4852786da1e9074c0e08a13329c335'),
)

CURRENT_FIELD_IDENTITY = (
    (Path('include/LibreOfficeKit/LibreOfficeKit.h'),
     'b64561b8b1a19c7d06d91d52c821c68cf2fcbf0206d1cf0b742b4b0889c8cae4',
     '0854790df5293f216388ccf0aa43efb8da073ec49bc2f44a6e83af399924fb3b'),
    (Path('include/LibreOfficeKit/LibreOfficeKit.hxx'),
     '33e8b2ae6f520308d5394133d59e6f3d55711940b07ed0597ad7c8230ad306f1',
     '08fafbd340e8447ba74e5f2df4fb947f2d0c466a9368194615162805a2dac110'),
    (Path('include/vcl/ITiledRenderable.hxx'),
     '7308df3ab5878a0a0070d1e5bd7f29f00bdca505e8eae280a8e85b55072892c0',
     '26c00b9af8e593df9f9819b5393c2fd0aec1c190ab045851ca66d3c2883bd616'),
    (Path('sw/inc/unotxdoc.hxx'),
     '38a085c027557840cae9792b3b6a892abea5988afd8f0226b14d06b8c87041ff',
     '38686e6fac42dc4ed9236e01009d25b6743036642a047fb9b757d53a31b22793'),
    (Path('sw/source/uibase/uno/unotxdoc.cxx'),
     '944677ce3ed7ec8d1f3936c113c7b8dde3f392aed9590ba77c41e95d6df48e42',
     '002026944df8d7a4783d031d1781a57a37c539d17bd100d72df0b08befc12200'),
    (Path('vcl/source/app/ITiledRenderable.cxx'),
     '7d41433dcfadeba2e8f6b6a115ffd97e886dadc27724d3ce46b146e50fad1991',
     'a02b9151330e67e8ed31e4cd468e6143a562746fdc88185c1b03bf166f32e516'),
)

CURRENT_FIELD_UPDATE = (
    (Path('include/LibreOfficeKit/LibreOfficeKit.h'),
     'b64561b8b1a19c7d06d91d52c821c68cf2fcbf0206d1cf0b742b4b0889c8cae4',
     '7ffba51945161905b6f815bd76e0f2a82a0009de9046dfac48ea6bf4e5525761'),
    (Path('include/LibreOfficeKit/LibreOfficeKit.hxx'),
     '33e8b2ae6f520308d5394133d59e6f3d55711940b07ed0597ad7c8230ad306f1',
     '6af15501ec6c9431cc9f7cd492bad5b5d2f1bdbf25ab9b6e69a81b11f8f938c3'),
    (Path('include/vcl/ITiledRenderable.hxx'),
     '7308df3ab5878a0a0070d1e5bd7f29f00bdca505e8eae280a8e85b55072892c0',
     '4c9dd9da0e518463ebfdfa2ff5c75375f2d53957bad64458b29150397e9c40f1'),
    (Path('sw/inc/unotxdoc.hxx'),
     '38a085c027557840cae9792b3b6a892abea5988afd8f0226b14d06b8c87041ff',
     '4dfa966ebf726a85cf7bdb5f98cdc4247eaf8d2d798c5279fc4befadfa49e580'),
    (Path('sw/source/uibase/uno/unotxdoc.cxx'),
     '944677ce3ed7ec8d1f3936c113c7b8dde3f392aed9590ba77c41e95d6df48e42',
     '002026944df8d7a4783d031d1781a57a37c539d17bd100d72df0b08befc12200'),
    (Path('vcl/source/app/ITiledRenderable.cxx'),
     '7d41433dcfadeba2e8f6b6a115ffd97e886dadc27724d3ce46b146e50fad1991',
     'd3d179f9a567abaed8f254763a29906eac5a4029aee09b58f2171a080e9a0655'),
    (Path('sw/source/core/doc/DocumentFieldsManager.cxx'),
     '9c9fe136bddb2014ce605f518a93f47ede3586ab9a4ccc9148850f3124adaf31',
     'b9ab578f0fef61f181928d409a28158f535f0473078816fd976f03a1455a717f'),
)

VISIBLE_PAGE_GEOMETRY = (
    (Path('include/LibreOfficeKit/LibreOfficeKit.h'),
     'b64561b8b1a19c7d06d91d52c821c68cf2fcbf0206d1cf0b742b4b0889c8cae4',
     '251198cfc783427deb2dcd26f962ef3880cdeb9474e77c5050ac4ded5546b822'),
    (Path('include/LibreOfficeKit/LibreOfficeKit.hxx'),
     '33e8b2ae6f520308d5394133d59e6f3d55711940b07ed0597ad7c8230ad306f1',
     '99fc5333cae75dec26ca726fc0492cf7c7b45dd7c93d9dbd81e18a809f023524'),
    (Path('include/vcl/ITiledRenderable.hxx'),
     '7308df3ab5878a0a0070d1e5bd7f29f00bdca505e8eae280a8e85b55072892c0',
     'e162a629ae43c3d4ef42a6ce8fc8ff34f7d9380917f0937ab1072a2ce31b35cc'),
    (Path('sw/inc/unotxdoc.hxx'),
     '38a085c027557840cae9792b3b6a892abea5988afd8f0226b14d06b8c87041ff',
     'c90e656f5470196570e5d74042e43d107342ca366024e825c8c1ffc377db3432'),
    (Path('sw/source/uibase/uno/unotxdoc.cxx'),
     '944677ce3ed7ec8d1f3936c113c7b8dde3f392aed9590ba77c41e95d6df48e42',
     '002026944df8d7a4783d031d1781a57a37c539d17bd100d72df0b08befc12200'),
    (Path('sw/inc/viewsh.hxx'),
     'a207db6911a311d2a012cb8ffa8063c7eb7fb720544e72f0de3a8843a77968dd',
     '642a281188e9dd7b3af35c74f9bc62769e9026dbfc10679f7c50b83853976e4b'),
    (Path('sw/source/core/view/viewsh.cxx'),
     'c465fcf642a0884cce5f3a39fa975ecf3e7a5c41dd0014e24898f5a361d8424d',
     'eae69c3b317b04dea46f235c054f0acf34bd76b65705fa76601366d014986d48'),
    (Path('sw/source/uibase/uiview/view2.cxx'),
     'b4ca816845c22d6cebead8822a90d10c77018897b716df36fdefeda9e9f47c28',
     '91453a19aec473f0f9be46be00d255b2ae2ed8d38fb20aea23605c6449a9db7c'),
    (Path('vcl/source/app/ITiledRenderable.cxx'),
     '7d41433dcfadeba2e8f6b6a115ffd97e886dadc27724d3ce46b146e50fad1991',
     'f091e0df3ed1fd32455fea464a288ca5bc00aaf397e13bd1926f77e3c1e580ae'),
    (Path('sw/source/core/doc/DocumentFieldsManager.cxx'),
     '9c9fe136bddb2014ce605f518a93f47ede3586ab9a4ccc9148850f3124adaf31',
     'b9ab578f0fef61f181928d409a28158f535f0473078816fd976f03a1455a717f'),
)


HISTORY = (
    (Path('sw/inc/editsh.hxx'),
     'b928e3ad82ba7a7391afacbcc32ae3a44d3fbcd6039ec05d17b18eb075429f1f',
     'c4f6a80e513eda9ac817b4835beaaab9ff3b0ca263c0a037d9cadf9b51773994'),
    (Path('sw/source/core/edit/edundo.cxx'),
     '6a23d0d8b65df1888d267e5afa6d896c71f4e24396c0f35ed714ee3614ab9b3b',
     '99c5b7b4ed9f9399449de076adbb85819872729c31090ea284238a607b1ee188'),
    (Path('sw/source/uibase/inc/wrtsh.hxx'),
     'b4d95a93df5a07fe869e8768d5e130ac86fc0fb8aa98fe123d8d568d13e858e4',
     '74f30184e85bf8c5c32582812331224c9897537283e0489615f502a18038d8f9'),
    (Path('sw/source/uibase/shells/basesh.cxx'),
     'cf1bf3c91c8c24231153dde4bedfa91750248043706b31b1b6d78d74066ebb1c',
     '3bb15207be012b0548b128c3ca22813201294425d93d06dd1754cfca7785e2dd'),
    (Path('sw/source/uibase/wrtsh/wrtundo.cxx'),
     'd5193ada38ce2c98bfdb91f11ff6562d3a8ca8bd3d222e4ce5503a13d2b1be03',
     '4a83da758b80b290ee5e296c23ffe4494e1e25847c5a404ee2f8dd4f36d71c56'),
)


SELECTED_TAB = (Path('sw/source/uibase/docvw/edtwin.cxx'),
                'f679baf21d41f78d6494bead35aebf6333eed298a6e24892452a4bb4623b7eb3',
                'bae5bb97bdd5b5b440b74d0724382a96eebb7810353487f09ce5ea0051111411')


SAVEPOINT = (
    (Path('sw/source/core/inc/UndoManager.hxx'),
     '4c929898f8ae0d33fe9ece5ea0f9d983d0ac2c4170929632af80aa78763deecb',
     '1b5a11f04e4c0f67fc4471afe811f20eafb8e70b69b8d4052dd05d09a72f2e91'),
    (Path('sw/source/core/undo/docundo.cxx'),
     '25317403b9e01736eef297c38a376c494190f86d8631c4bfaefb576d87e7967d',
     '293e91e93f3af384e113ccd1018efec91fcddec4de595fbc809b6821dfc4ddb5'),
    (Path('sw/source/core/doc/DocumentContentOperationsManager.cxx'),
     'cfbc09c7a7413e29dc3320c46eac6b4c706e9f805f0b90436ec636f9bc2bdb08',
     'ad9481f0e6cc786b44eeb0750eb0518b6bcb4128ebe77402b54b00f0fc430d70'),
)


ANNOTATION = (Path('vcl/source/app/salvtables.cxx'),
              'd1be6ca42a0db63f40cc4fcafe4d145a4606a263bf24d3dd15aaf6426d9e5d5f',
              '6bb36b92505935f28296568f40237cffdcac33a9df42b73280e0189aa4c19c24')


ALIGNMENT = (Path('sw/source/uibase/shells/txtattr.cxx'),
             'ec8c17da7f11771edeef213a666c92fff5fcc0b4ff4ffc3a4e30f852bcbf2a3b',
             'f745b224a134bd2bef5801a58a79785397976c561a06863d4ea0f7be9a3bc714')
PAGE_STYLE = (Path('sfx2/source/control/unoctitm.cxx'),
              'cd7548bbb1d535368270e0bf3be3785053624b75d136522289ec1d44dc4a789b',
              '5020cb80197964f4b087b6d5a564e29d4deb7a3e69dfd6537ef3784171d90411')
LEGACY_DIRECTION = (Path('xmloff/source/style/prstylei.cxx'),
                    '8e60edff91887d7ae1e781c428ece54026cd977f8aa1ac53ad8363a8d1627b51',
                    'a089300db2144a8b93b4003a013a5bae9155b26c9aaf0e8ff12a17687c2b57cd')


def verify_sources(base, source, *, model=False, counts=False, history=False,
                   selected_tab=False, savepoint=False, annotation=False, properties=False,
                   height=False, alignment=False, legacy_direction=False, page_style=False,
                   character_state=False, script_character_state=False,
                   character_transaction=False, character_state_getter=False,
                   character_history_receipt=False, current_field_identity=False,
                   current_field_update=False, visible_page_geometry=False):
    fingerprint = hashlib.sha256()
    changed = []
    for file in sorted(base.rglob('*')):
        rel = file.relative_to(base)
        local = source / rel
        if file.is_symlink():
            original = os.readlink(file)
            actual = os.readlink(local) if local.is_symlink() else None
        elif file.is_dir():
            continue
        else:
            assert file.is_file()
            original = sha(file)
            actual = sha(local) if local.is_file() and not local.is_symlink() else None
        fingerprint.update(f'{rel}\0{original}\n'.encode())
        if original != actual:
            changed.append((rel, original, actual))
    assert fingerprint.hexdigest() == TREE, 'Unexpected pristine archive tree'
    expected = [(ENTRY['VCL'], ENTRY['PIN'], PATCHED)]
    if model:
        expected.insert(0, (MODEL, MODEL_BASE,
                            MODEL_VISIBLE_PAGE_GEOMETRY_PATCHED
                            if visible_page_geometry else
                            MODEL_CURRENT_FIELD_UPDATE_PATCHED if current_field_update else
                            MODEL_CURRENT_FIELD_IDENTITY_PATCHED
                            if current_field_identity else
                            MODEL_CHARACTER_STATE_GETTER_PATCHED
                            if character_state_getter else
                            MODEL_CHARACTER_TRANSACTION_PATCHED
                            if character_transaction else MODEL_PATCHED))
    if height:
        assert properties
    if alignment:
        assert height
        expected.append(ALIGNMENT)
    if page_style:
        assert legacy_direction
        expected.append(PAGE_STYLE)
    if character_state:
        assert page_style
    if script_character_state:
        assert character_state
    if character_transaction:
        assert script_character_state
        expected.extend(VISIBLE_PAGE_GEOMETRY
                        if visible_page_geometry else CURRENT_FIELD_UPDATE
                        if current_field_update else CURRENT_FIELD_IDENTITY
                        if current_field_identity else CHARACTER_STATE_GETTER
                        if character_state_getter else CHARACTER_TRANSACTION)
    if character_state_getter:
        assert character_transaction
    if character_history_receipt:
        assert character_state_getter
    if current_field_identity:
        assert character_history_receipt
    if current_field_update:
        assert current_field_identity
    if visible_page_geometry:
        assert current_field_update
    if legacy_direction:
        assert alignment
        expected.append(LEGACY_DIRECTION)
    if properties:
        assert annotation
    if counts:
        assert model
        expected.insert(1, (COUNTS, COUNTS_BASE,
                            VISIBLE_PAGE_GEOMETRY_PATCHED if visible_page_geometry else
                            CURRENT_FIELD_UPDATE_PATCHED if current_field_update else
                            CURRENT_FIELD_IDENTITY_PATCHED if current_field_identity else
                            CHARACTER_HISTORY_RECEIPT_PATCHED if character_history_receipt else
                            CHARACTER_STATE_GETTER_PATCHED if character_state_getter else
                            CHARACTER_TRANSACTION_PATCHED if character_transaction else
                            SCRIPT_CHARACTER_STATE_PATCHED if script_character_state else
                            CHARACTER_STATE_PATCHED if character_state else
                            HEIGHT_PATCHED if height else
                            PROPERTIES_PATCHED if properties else COUNTS_PATCHED))
    if history:
        assert counts
        expected.extend(HISTORY)
    if selected_tab:
        assert history
        expected.append(SELECTED_TAB)
    if savepoint:
        assert selected_tab
        expected.extend(SAVEPOINT)
    if annotation:
        assert savepoint
        expected.append(ANNOTATION)
    expected = sorted(expected)
    assert changed == expected, (
        'Unexpected Core source delta\nactual=' + repr(changed)
        + '\nexpected=' + repr(expected))


def services(source, program, output, allowed=None):
    # Use the upstream Rdb.mk packer on the built office components only.
    # URE components already have their own program/services.rdb.
    tree = ET.Element('list')
    components = {}
    for file in sorted((source / 'workdir/ComponentTarget').rglob('*.component')):
        relative = str(file.relative_to(source))
        if allowed is not None and relative not in allowed:
            continue
        component, = ET.parse(file).getroot()
        uri = component.attrib.get('uri', '')
        if uri.startswith('vnd.sun.star.expand:$LO_LIB_DIR/'):
            assert (program / uri.split('/')[-1]).is_file(), file.name
            ET.SubElement(tree, 'filename').text = str(file)
            components[relative] = sha(file)
    if allowed is not None:
        assert components.keys() == allowed
    target = program / 'services/services.rdb'
    target.parent.mkdir(exist_ok=True)
    assert not target.exists(), 'Do not overlay a full registry'
    subprocess.run(['xsltproc', '--nonet', '-o', target,
                    source / 'solenv/bin/packcomponents.xslt', '-'],
                   input=ET.tostring(tree, encoding='utf-8'), cwd=output, check=True)
    assert len(ET.parse(target).getroot()) == len(components) > 0
    return components


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('pristine', type=Path)
    parser.add_argument('gbuild', type=Path)
    parser.add_argument('original_vcl', type=Path, help='Saved before applying the entry patch')
    parser.add_argument('output', type=Path, help='Fresh directory below ignored .local')
    args = parser.parse_args()
    if not __debug__:
        parser.error('Verification needs active assertions')
    out, source = args.output.resolve(), args.gbuild.resolve(strict=True)
    if out.exists() or not out.is_relative_to((ROOT / '.local').resolve()):
        parser.error('Use a new ignored directory')
    config = source / 'config_host.mk'
    assert 'export ENABLE_HEADLESS=TRUE' in config.read_text().splitlines()
    verify_sources(args.pristine.resolve(strict=True), source)
    out.mkdir(mode=0o700)
    candidate = out / 'candidate'
    for name in ('program', 'share', 'presets'):
        folder = source / 'instdir' / name
        assert folder.resolve().is_relative_to(source)
        assert all(not f.is_symlink() or f.resolve(strict=True).is_relative_to(source)
                   for f in folder.rglob('*'))
        shutil.copytree(folder, candidate / name)
    components = services(source, candidate / 'program', out)
    shutil.copytree(candidate, out / 'stock')
    shutil.copyfile(args.original_vcl, out / 'stock' / PAIR['VCL'])
    data = dict(pristine=ENTRY['BASE'], tree=TREE, entry=PATCHED,
                config=sha(config), components=components,
                candidate=PAIR['inventory'](candidate), stock=PAIR['inventory'](out / 'stock'))
    with (out / 'pair.json').open('x') as stream:
        json.dump(data, stream, indent=2)
    pin = sha(out / 'pair.json')
    PAIR['check_pair'](out, pin)
    print(f"{len(components)} components, {len(data['stock'])} files per variant, pair SHA-256 {pin}")


if __name__ == '__main__':
    main()
