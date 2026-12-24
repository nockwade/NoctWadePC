"""Rebuild the offline 1:1 atlas from flag-icons 7.3.2 (MIT). Requires Pillow and resvg-py."""
from base64 import b64encode
from hashlib import sha512
from io import BytesIO
from pathlib import Path
import re
import sys
import tarfile

from PIL import Image
from resvg_py import svg_to_bytes

# https://registry.npmjs.org/flag-icons/-/flag-icons-7.3.2.tgz
package = Path(sys.argv[1]).read_bytes()
if b64encode(sha512(package).digest()).decode() != 'QkaZ6Zvai8LIjx+UNAHUJ5Dhz9OLZpBDwCRWxF6YErxIcR16jTkIFm3bFu54EkvKQy4+wicW+Gm7/0631wVQyQ==':
    raise SystemExit('Expected the published flag-icons 7.3.2 archive')
dest = Path(__file__).resolve().parents[1] / 'res' / 'noctwade'
size = 80
atlas = Image.new('RGBA', (26*size, 26*size))
count = 0
with tarfile.open(fileobj=BytesIO(package)) as archive:
    for name in sorted(archive.getnames()):
        match = re.fullmatch('package/flags/1x1/([a-z]{2})[.]svg', name)
        if not match or match[1] == 'xx':
            continue
        y, x = [ord(c)-97 for c in match[1]]
        svg = archive.extractfile(name).read().decode()
        png = svg_to_bytes(svg_string=svg, width=size*3, height=size*3, skip_system_fonts=True)
        image = Image.open(BytesIO(png)).convert('RGBA').resize((size, size), Image.Resampling.LANCZOS)
        atlas.paste(image, (x*size, y*size))
        count += 1
    (dest / 'flag-icons-LICENSE.txt').write_bytes(archive.extractfile('package/LICENSE').read())
atlas.save(dest / 'flags.png', optimize=True)
print(count, 'flags')
