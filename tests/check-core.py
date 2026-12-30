"""Check both module graphs without contacting a module proxy."""
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]
for base in (root, root / 'linux'):
    if base != root and not base.exists():
        print('Separate Linux tree not included')
        continue
    core = base / 'core'
    manifest = (core / 'go.mod').read_text(encoding='utf-8')
    assert manifest.startswith('module NoctWadePCCore\n'), base
    pins = dict(re.findall(r'^replace (\S+) => (.+)$', manifest, re.M))
    assert 'github.com/sagernet/sing-box' in pins
    for module, replacement in pins.items():
        path = (core / replacement).resolve()
        assert path.is_relative_to(base / '3rdparty/go'), replacement
        assert (path / 'LICENSE').is_file(), path
        assert (path / 'go.mod').read_text().split()[:2] == ['module', module], module
    print(base.name, len(pins), 'local replacements: OK')
