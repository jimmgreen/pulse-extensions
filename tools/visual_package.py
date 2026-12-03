"""Strict profile for official, static visual packages. No executable payloads."""
import hashlib
import json
import re
import stat
import xml.etree.ElementTree as ET
import zipfile


def require(condition, message):
    if not condition:
        raise ValueError(message)


def parse_json(raw):
    def pairs(items):
        obj = dict(items)
        require(len(obj) == len(items), 'duplicate JSON key')
        return obj
    return json.loads(raw.decode('utf-8'), object_pairs_hook=pairs)


def verify_svg(raw):
    data = raw.decode('utf-8')
    require('<!' not in data and '<?' not in data, 'SVG declarations are unsupported')
    root = ET.fromstring(data)
    ns = '{http://www.w3.org/2000/svg}'
    require(root.tag == ns + 'svg' and set(root.attrib) == {'viewBox'} and
            re.fullmatch(r'0 0 [1-9][0-9]{0,2} [1-9][0-9]{0,2}', root.attrib['viewBox']) and
            0 < len(root) <= 128 and not (root.text or '').strip(), 'unsupported SVG root')
    styles = {
        'd': r'[MLHVCSQTAZmlhvcsqtaz0-9+.,eE\s-]+', 'fill': r'none|#[a-fA-F0-9]{6}',
        'stroke': r'none|#[a-fA-F0-9]{6}', 'stroke-width': r'[0-9]+(?:\.[0-9]+)?',
        'stroke-linecap': r'butt|round|square', 'stroke-linejoin': r'miter|round|bevel',
        'fill-opacity': r'(?:0?\.[0-9]+|0|1)', 'stroke-opacity': r'(?:0?\.[0-9]+|0|1)',
    }
    for path in root:
        require(path.tag == ns + 'path' and not len(path) and 'd' in path.attrib and
                not (path.text or '').strip() and not (path.tail or '').strip() and
                all(k in styles and re.fullmatch(styles[k], v) for k, v in path.attrib.items()),
                'unsupported SVG path or paint')


def verify(archive, manifest_bytes):
    manifest = parse_json(manifest_bytes)
    require(set(manifest) <= {'apiVersion', 'id', 'name', 'showcase', 'contributes', 'resources'} and
            type(manifest['apiVersion']) is int and manifest['apiVersion'] == 1 and
            manifest.get('resources', []) == [], 'visual packages must be declarative and permission-free')
    parts = manifest['contributes']
    require(isinstance(parts, dict) and parts and set(parts) <= {'themes', 'layouts', 'iconThemes'} and
            all(isinstance(items, list) and items and all(isinstance(i, dict) for i in items)
                for items in parts.values()), 'unsupported contributions')
    require(all('wallpaper' not in theme for theme in parts.get('themes', [])), 'wallpapers not supported yet')
    wanted = set()
    for theme in parts.get('iconThemes', []):
        values = [theme[k] for k in ('defaultFolder', 'defaultFolderOpen', 'defaultFile') if k in theme]
        for k in ('fileExtensions', 'fileNames', 'folderNames'):
            mapping = theme.get(k, {})
            require(isinstance(mapping, dict), 'invalid icon theme mapping')
            values.extend(mapping.values())
        for value in values:
            require(isinstance(value, str), 'invalid icon reference')
            if re.fullmatch(r'icon:[a-z0-9._-]+', value):
                continue
            require(re.fullmatch(r'icons/[a-z0-9][a-z0-9_-]{0,63}\.svg', value), 'invalid asset path')
            wanted.add(value)
    require(len(wanted) <= 128, 'too many SVG assets')
    entries = archive.infolist()
    require(len(entries) == len(wanted) + 2 and {e.filename for e in entries} ==
            wanted | {'manifest.json', 'package.json'}, 'package members do not match the visual references')
    for item in entries:
        require(stat.S_IFMT(item.external_attr >> 16) in (0, stat.S_IFREG) and
                not item.external_attr & 0x410 and not item.flag_bits & 1 and
                item.compress_type in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED) and
                0 < item.file_size <= (128 * 1024 if item.filename in wanted else 65536),
                'invalid visual archive member')
    require(sum(e.file_size for e in entries) <= 4 * 1024 * 1024, 'visual package too large')
    assets = []
    for name in sorted(wanted):
        raw = archive.read(name)
        verify_svg(raw)
        assets.append({'path': name, 'sha256': hashlib.sha256(raw).hexdigest()})
    expected = {'format': 'pulse-extension-local', 'formatVersion': 3 if assets else 1, 'apiVersion': 1,
                'id': manifest['id'], 'manifestSha256': hashlib.sha256(manifest_bytes).hexdigest()}
    if assets:
        expected['assets'] = assets
    actual = parse_json(archive.read('package.json'))
    require(json.dumps(actual, sort_keys=True) == json.dumps(expected, sort_keys=True),
            'visual metadata differs from the verified manifest/assets')
