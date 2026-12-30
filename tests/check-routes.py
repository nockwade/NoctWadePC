"""Check packaged presets and rule-set integrity without network access."""
import hashlib
import json
from pathlib import Path
import xml.etree.ElementTree as ET

root = Path(__file__).resolve().parents[1]
for base in (root, root / 'linux'):
    if base != root and not base.exists():
        print('Separate Linux tree not included')
        continue
    res = base / 'res'
    catalog = (base / 'include/configs/RuleCatalog.h').read_text(encoding='utf-8')
    assets = [f.text for f in ET.parse(res / 'NoctWadePC.qrc').iter('file')]
    for asset in assets:
        assert (res / asset).is_file(), asset
    presets = [res / asset for asset in assets if asset.startswith(('noctwade/Bypass_', 'noctwade/Proxy_'))]
    assert len(set(presets)) == (8 if base == root else 5)
    if base == root:
        names = {path.stem: json.loads(path.read_text(encoding='utf-8')) for path in presets}
        local = names['Bypass_Local']
        assert local['default_outbound'] == 'proxy' and local['rules'][0]['ip_is_private']
        assert all(rule['outbound'] == 'direct' for rule in local['rules'])
        for key, process in [('Proxy_Browsers', 'firefox.exe'), ('Proxy_Chat', 'Telegram.exe')]:
            profile = names[key]
            assert profile['default_outbound'] == 'direct'
            assert profile['rules'][:-1] == local['rules']
            rule = profile['rules'][-1]
            assert rule['outbound'] == 'proxy' and process in rule['process_name']
            assert all(name.endswith('.exe') for name in rule['process_name'])
    used = set()
    for path in presets:
        data = json.loads(path.read_text(encoding='utf-8'))
        assert data['kind'] == 'noctwade-route-profile' and data['v'] == 1, path
        assert data['default_outbound'] in ('direct', 'proxy') and data['rules'], path
        for rule in data['rules']:
            assert rule['action'] == 'route' and rule['outbound'] in ('direct', 'proxy'), path
            for name in rule.get('rule_set', []):
                assert f'{{"{name}", "https://' in catalog, name
                used.add(name + '.srs')
    hashes = {name: digest for digest, name in (line.split() for line in (res / 'rule-sets.sha256').read_text().splitlines())}
    assert used == hashes.keys() and len(used) == 14
    for name in used:
        raw = (res / 'rule-sets' / name).read_bytes()
        assert raw.startswith(b'SRS') and hashlib.sha256(raw).hexdigest() == hashes[name], name
    print(base.name, len(presets), 'presets;', len(used), 'checksums: OK')
