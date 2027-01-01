"""Preflight a portable client against new and legacy test DBs, without changing system settings."""
import hashlib
import json
from pathlib import Path
import socket
import sqlite3
import subprocess
import sys
import tempfile

app = Path(sys.argv[1]).resolve(strict=True)
# The Windows core loads the official Wintun 0.14.1 amd64 DLL only from its own directory.
if sys.platform == 'win32':
    driver = app.with_name('wintun.dll')
    assert hashlib.sha256(driver.read_bytes()).hexdigest() == 'e5da8447dc2c320edc0fc52fa01885c103de8c118481f683643cacc3220dafce'
    print('Wintun amd64: OK')
origin = json.loads((Path(__file__).resolve().parents[1] / 'res/origin.json').read_text())
for name in ('noctwade.db', origin['legacyScheme'] + '.db'):
    with tempfile.TemporaryDirectory() as temp:
        folder = Path(temp) / 'config'
        folder.mkdir()
        for attempt in range(10):
            with socket.socket() as proxy, socket.socket() as dns, socket.socket(type=socket.SOCK_DGRAM) as udp:
                proxy.bind(('127.0.0.1', 0))
                udp.bind(('127.0.0.1', 0))
                try:
                    dns.bind(udp.getsockname())
                except OSError:
                    if attempt == 9:
                        raise
                    continue
                ports = (proxy.getsockname()[1], dns.getsockname()[1])
                break
        db = sqlite3.connect(folder / name)
        with db:
            db.execute('CREATE TABLE settings (key TEXT PRIMARY KEY, value TEXT NOT NULL)')
            db.executemany('INSERT INTO settings VALUES (?, ?)', zip(('inbound_socks_port', 'core_dns_in_port'), ports))
        db.close()
        result = subprocess.run([app, '--headless', '--check', '--api-listen', 'off', '--data-dir', temp],
                                cwd=temp, capture_output=True, timeout=30)
        log = result.stdout + result.stderr
        for line in log.splitlines():
            if line.startswith((b'[FAIL]', b'result:', b'[ OK ] port', b'[ OK ] TLS:', b'[ OK ] core:')):
                print(line.decode(errors='replace'))
        assert result.returncode == 0 and b'[ OK ] core:' in log and b'[ OK ] TLS:' in log
        for port in ports:
            assert f'127.0.0.1:{port}'.encode() in log
        assert [p.name for p in folder.glob('*.db')] == [name]
