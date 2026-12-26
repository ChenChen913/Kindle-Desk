"""Prepare the phone form and a pinned, MIT-licensed QR encoder for the offline build."""
import hashlib
from pathlib import Path
import urllib.request

def prepare_share(root, build):
    base = root/".deps/qr"
    base.mkdir(parents=True, exist_ok=True)
    for name, digest in (
        ("qrcodegen.c", "300eff07ee25baaa7578f20284411638154716379437391e7e689c0e6ce81403"),
        ("qrcodegen.h", "e82df4bff37d18b5863b9e7486fe6bda1b6cda8c3b9ecebfec473907265cb589"),
    ):
        path = base/name
        if not path.exists():
            url = "https://raw.githubusercontent.com/nayuki/QR-Code-generator/v1.8.0/c/"+name
            with urllib.request.urlopen(url, timeout=25) as response:
                raw = response.read()
            if hashlib.sha256(raw).hexdigest() != digest:
                raise ValueError(name)
            path.write_bytes(raw)
        if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
            raise ValueError(name)
    notice = (base/"qrcodegen.c").read_bytes().split(b"*/", 1)[0][2:]
    (build/"qr-license.txt").write_bytes(notice)
    page = Path(__file__).with_name("send_kindle.html").read_bytes()+b"<!--"+notice+b"-->"
    (build/"share_page.h").write_text("static const char share_page[]={"+",".join(map(str,page))+",0};\n",encoding="ascii")
    return base/"qrcodegen.c"
