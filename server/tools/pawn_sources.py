"""Prepare Pawn sources with explicit UTF-8 bytes in each string literal.

Pawn decodes UTF-8 source to wide cells. The open.mp string natives and SA-MP
wire protocol carry bytes, so pass them as explicit escapes instead.
"""
import re
from contextlib import contextmanager
from pathlib import Path
from tempfile import TemporaryDirectory

STRING = re.compile(r'"(?:\\.|[^"\\\n])*"')

def encode_string(match):
    return ''.join(
        char if char.isascii() else ''.join(f'\\x{byte:02x};' for byte in char.encode('utf-8'))
        for char in match[0]
    )

@contextmanager
def pawn_sources(source):
    with TemporaryDirectory(prefix='zs-pawn-') as temporary:
        target = Path(temporary)
        for path in source.rglob('*'):
            if path.suffix not in ('.pwn', '.inc'):
                continue
            out = target / path.relative_to(source)
            out.parent.mkdir(parents=True, exist_ok=True)
            out.write_text(STRING.sub(encode_string, path.read_text(encoding='utf-8')), encoding='utf-8')
        yield target / 'zs.pwn'
