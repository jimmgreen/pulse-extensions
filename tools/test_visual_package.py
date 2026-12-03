import copy
import hashlib
import io
import json
import unittest
import zipfile

import visual_package


SVG = b'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24"><path d="M2 2L4 4" stroke="#123456"/></svg>'
REF = 'icons/folder.svg'


def sample():
    return {'id': 'pulse.theme.sample', 'name': 'sample', 'apiVersion': 1,
            'contributes': {'iconThemes': [{'id': 'sample', 'defaultFolder': REF}]}}


def check(manifest, assets=None, metadata_change=None, extra=None):
    if assets is None:
        assets = {REF: SVG}
    raw = json.dumps(manifest).encode()
    meta = {'id': manifest['id'], 'format': 'pulse-extension-local', 'formatVersion': 3 if assets else 1,
            'apiVersion': 1, 'manifestSha256': hashlib.sha256(raw).hexdigest()}
    if assets:
        meta['assets'] = [{'path': k, 'sha256': hashlib.sha256(v).hexdigest()} for k, v in sorted(assets.items())]
    if metadata_change:
        meta.update(metadata_change)
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, 'w') as z:
        for k, v in {'manifest.json': raw, 'package.json': json.dumps(meta).encode(), **assets, **(extra or {})}.items():
            z.writestr(k, v)
    with zipfile.ZipFile(buf) as z:
        visual_package.verify(z, raw)


class VisualPackages(unittest.TestCase):
    def test_exact_static_packages(self):
        check(sample())
        check({'apiVersion': 1, 'id': 'pulse.layout.example', 'name': 'L',
               'contributes': {'layouts': [{'id': 'layout', 'name': 'L', 'profile': {'pulseUiProfile': 1}}]}}, {})

    def test_declared_bytes_and_member_set_must_agree(self):
        for case in ({'metadata_change': {'assets': []}}, {'metadata_change': {'apiVersion': True}},
                     {'metadata_change': {'manifestSha256': '0' * 64}}, {'assets': {}},
                     {'extra': {'extra.txt': b'not declared'}}):
            with self.subTest(case=case), self.assertRaises(ValueError):
                check(sample(), **case)

    def test_restricted_static_profile(self):
        for field, value in [('native', {}), ('resources', ['files.open']), ('activation', 'startup'),
                             ('contributes', {'commands': [{'id': 'foo'}]})]:
            with self.subTest(field=field), self.assertRaises(ValueError):
                check(dict(sample(), **{field: value}))

    def test_paths_and_paint(self):
        for bad in ['folder.svg', 'icons/FOLDER.svg', 'icons/sub/folder.svg', 'icons/folder.bmp']:
            m = copy.deepcopy(sample())
            m['contributes']['iconThemes'][0]['defaultFolder'] = bad
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                check(m, {bad: SVG})
        with self.assertRaises(ValueError):
            check(sample(), {REF: SVG.replace(b'stroke="#123456"', b'style="color:red"')})
        with self.assertRaises(ValueError):
            check(sample(), {REF: b'A' * (128 * 1024 + 1)})


if __name__ == '__main__':
    unittest.main()
