"""Lista (y opcionalmente extrae) el contenido de data.vra de Vagante.
Uso: python -I vra_list.py <data.vra o data.raw> [carpeta_extraer]"""
import sys, zlib, struct, os, collections
def entries(d):
    ver, n = struct.unpack_from('<IH', d, 0); p = 6
    for _ in range(n):
        ln, = struct.unpack_from('<I', d, p); p += 4
        name = d[p:p+ln].decode('utf-8', 'replace'); p += ln
        sz, = struct.unpack_from('<I', d, p); p += 4
        yield name, p, sz; p += sz
    yield None, p, 0
if __name__ == '__main__':
    raw = open(sys.argv[1], 'rb').read()
    if raw[:2] in (b'\x78\x9c', b'\x78\xda', b'\x78\x01'): raw = zlib.decompress(raw)
    ext = collections.Counter(); size = collections.Counter(); out = sys.argv[2] if len(sys.argv) > 2 else None
    for name, p, sz in entries(raw):
        if name is None: print(f'fin en {p} de {len(raw)} bytes'); break
        e = os.path.splitext(name)[1].lower(); ext[e] += 1; size[e] += sz
        if out:
            f = os.path.join(out, name.replace('/', os.sep)); os.makedirs(os.path.dirname(f), exist_ok=True)
            open(f, 'wb').write(raw[p:p+sz])
    for e, c in ext.most_common(): print(f'{e or "(sin ext)":10} {c:6} {size[e]/2**20:8.1f} MiB')
