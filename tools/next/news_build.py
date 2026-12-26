"""Build the read-only gzip decoder from a verified zlib source archive."""
import hashlib
import tarfile
from urllib.request import urlopen


def prepare_news(root, build):
    base = root / ".deps"
    archive = base / "zlib-1.3.1.tar.gz"
    if not archive.exists():
        with urlopen("https://zlib.net/fossils/" + archive.name, timeout=30) as stream:
            archive.write_bytes(stream.read(3_000_000))
    if hashlib.sha256(archive.read_bytes()).hexdigest() != "9a93b2b7dfdac77ceba5a558a580e74667dd6fede4585b91eefb60f03b72df23":
        raise ValueError("Unexpected zlib source")
    dest = base / "news-zlib"
    dest.mkdir(exist_ok=True)
    sources = "adler32.c crc32.c inflate.c inffast.c inftrees.c zutil.c".split()
    headers = "zlib.h zconf.h zutil.h inftrees.h inffast.h inflate.h inffixed.h crc32.h gzguts.h LICENSE".split()
    with tarfile.open(archive, "r:gz") as z:
        for name in sources + headers:
            data = z.extractfile("zlib-1.3.1/" + name).read()
            path = dest / name
            if not path.exists() or path.read_bytes() != data:
                path.write_bytes(data)
    (build / "zlib-license.txt").write_bytes((dest / "LICENSE").read_bytes())
    return dest, [dest / name for name in sources]
