"""Lector mínimo de tipos de un PDB (MSF 7.0, flujo TPI) sin dependencias.
Uso: python -I pdb_types.py <archivo.pdb> <Clase> [<Clase> ...]   → miembros con desplazamiento absoluto (bases aplanadas)
     python -I pdb_types.py <archivo.pdb> --buscar <texto>          → nombres de clases que contienen el texto
     python -I pdb_types.py <archivo.pdb> --enum <texto>            → valores de las enumeraciones cuyo nombre lo contiene
Solo lee: no guarda nada del juego. Pensado para recuperar las estructuras que Ghidra dejó como _padding_."""
import struct, sys

def msf_streams(d):
    assert d[:24] == b'Microsoft C/C++ MSF 7.00', 'no es un PDB MSF 7.0'
    bs, _, _, ndir, _, bmap = struct.unpack_from('<6I', d, 32)
    nb = (ndir + bs - 1) // bs
    dirblocks = struct.unpack_from('<%dI' % nb, d, bmap * bs)
    dr = b''.join(d[b * bs:(b + 1) * bs] for b in dirblocks)[:ndir]
    n, = struct.unpack_from('<I', dr, 0)
    sizes = struct.unpack_from('<%dI' % n, dr, 4)
    p = 4 + 4 * n
    def stream(i):
        sz = sizes[i]; p0 = 4 + 4 * n + 4 * sum((s + bs - 1) // bs for s in sizes[:i] if s != 0xFFFFFFFF)
        k = (sz + bs - 1) // bs
        blocks = struct.unpack_from('<%dI' % k, dr, p0)
        return b''.join(d[b * bs:(b + 1) * bs] for b in blocks)[:sz]
    return stream

def numeric(b, p):
    v, = struct.unpack_from('<H', b, p)
    if v < 0x8000: return v, p + 2
    fmt = {0x8000: 'b', 0x8001: 'h', 0x8002: 'H', 0x8003: 'i', 0x8004: 'I', 0x8009: 'q', 0x800a: 'Q'}[v]
    x, = struct.unpack_from('<' + fmt, b, p + 2)
    return x, p + 2 + struct.calcsize(fmt)

def cstr(b, p):
    e = b.index(b'\0', p)
    return b[p:e].decode('utf-8', 'replace'), e + 1

BASIC = {0x03: 'void', 0x10: 'char', 0x20: 'uint8', 0x68: 'int8', 0x69: 'uint8', 0x70: 'char', 0x11: 'int16', 0x21: 'uint16',
         0x12: 'int32', 0x22: 'uint32', 0x74: 'int', 0x75: 'uint', 0x13: 'int64', 0x23: 'uint64', 0x76: 'int64', 0x77: 'uint64',
         0x40: 'float', 0x41: 'double', 0x30: 'bool', 0x71: 'wchar', 0x7a: 'char16', 0x7b: 'char32', 0x72: 'int16', 0x73: 'uint16'}

class Types:
    def __init__(self, path):
        d = open(path, 'rb').read()
        tpi = msf_streams(d)(2)
        hdrsz, self.first, last = struct.unpack_from('<III', tpi, 4)
        self.rec = {}
        p, ti = hdrsz, self.first
        while p < len(tpi) and ti < last:
            ln, kind = struct.unpack_from('<HH', tpi, p)
            self.rec[ti] = (kind, tpi[p + 4:p + 2 + ln]); p += 2 + ln; ti += 1
        self.byname = {}
        for ti, (k, b) in self.rec.items():
            if k in (0x1504, 0x1505, 0x1506):
                s = self.struct(ti)
                if not s['fwd']: self.byname.setdefault(s['name'], ti)

    def struct(self, ti):
        k, b = self.rec[ti]
        if k == 0x1506:  # unión
            cnt, prop, fl = struct.unpack_from('<HHI', b, 0); size, p = numeric(b, 8)
        else:
            cnt, prop, fl, der, vsh = struct.unpack_from('<HHIII', b, 0); size, p = numeric(b, 16)
        name, _ = cstr(b, p)
        return dict(name=name, fwd=bool(prop & 0x80), fields=fl, size=size, union=k == 0x1506)

    def tname(self, ti):
        if ti < 0x1000:
            base = BASIC.get(ti & 0xff, 'basic%02x' % (ti & 0xff))
            return base + ('*' if ti & 0x0700 else '')
        k, b = self.rec.get(ti, (0, b''))
        if k == 0x1002: return self.tname(struct.unpack_from('<I', b, 0)[0]) + '*'
        if k == 0x1001: return self.tname(struct.unpack_from('<I', b, 0)[0])
        if k == 0x1503:
            el, ix = struct.unpack_from('<II', b, 0); size, _ = numeric(b, 8)
            esz = self.tsize(el)
            return '%s[%d]' % (self.tname(el), size // esz if esz else 0)
        if k == 0x1205:
            t, ln, pos = struct.unpack_from('<IBB', b, 0)
            return '%s:%d@%d' % (self.tname(t), ln, pos)
        if k in (0x1504, 0x1505, 0x1506): return self.struct(ti)['name']
        if k == 0x1507:
            cnt, prop, ut, fl = struct.unpack_from('<HHII', b, 0); return 'enum ' + cstr(b, 12)[0]
        if k in (0x1008, 0x1009): return 'func'
        return 'tipo%04x' % k

    def tsize(self, ti):
        if ti < 0x1000:
            if ti & 0x0700: return 4
            return {0x03: 0, 0x10: 1, 0x20: 1, 0x68: 1, 0x69: 1, 0x70: 1, 0x30: 1, 0x11: 2, 0x21: 2, 0x72: 2, 0x73: 2, 0x71: 2,
                    0x7a: 2, 0x13: 8, 0x23: 8, 0x76: 8, 0x77: 8, 0x41: 8}.get(ti & 0xff, 4)
        k, b = self.rec.get(ti, (0, b''))
        if k == 0x1002: return 4
        if k == 0x1001: return self.tsize(struct.unpack_from('<I', b, 0)[0])
        if k == 0x1503: return numeric(b, 8)[0]
        if k == 0x1205: return self.tsize(struct.unpack_from('<I', b, 0)[0])
        if k in (0x1504, 0x1505, 0x1506):
            s = self.struct(ti)
            if s['fwd'] and s['name'] in self.byname: return self.struct(self.byname[s['name']])['size']
            return s['size']
        if k == 0x1507: return self.tsize(struct.unpack_from('<I', b, 4)[0])
        return 4

    def fieldlist(self, fl):
        out = []
        while fl:
            k, b = self.rec[fl]; fl = 0
            p = 0
            while p < len(b):
                if b[p] >= 0xF0: p += b[p] & 0x0F; continue
                kind, = struct.unpack_from('<H', b, p); p += 2
                if kind == 0x150d:  # miembro
                    attr, t = struct.unpack_from('<HI', b, p); off, p = numeric(b, p + 6); name, p = cstr(b, p)
                    out.append(('m', name, t, off))
                elif kind == 0x1400:  # clase base
                    attr, t = struct.unpack_from('<HI', b, p); off, p = numeric(b, p + 6)
                    out.append(('b', None, t, off))
                elif kind in (0x1401, 0x1402):
                    p += 10; _, p = numeric(b, p); _, p = numeric(b, p)
                elif kind == 0x1409: p += 6; out.append(('v', '__vftable', 0, 0))
                elif kind == 0x150e: p += 6; _, p = cstr(b, p)
                elif kind == 0x150f: p += 6; _, p = cstr(b, p)
                elif kind == 0x1511:
                    attr, = struct.unpack_from('<H', b, p); p += 6
                    if ((attr >> 2) & 7) in (4, 6): p += 4
                    _, p = cstr(b, p)
                elif kind == 0x1510: p += 6; _, p = cstr(b, p)
                elif kind == 0x1502: p += 2; _, p = numeric(b, p); _, p = cstr(b, p)
                elif kind == 0x1404: fl, = struct.unpack_from('<I', b, p + 2); p += 6
                else: raise ValueError('subregistro desconocido %04x' % kind)
        return out

    def layout(self, ti, base=0, prefix='', out=None, depth=0):
        out = [] if out is None else out
        s = self.struct(ti)
        if s['fwd'] and s['name'] in self.byname: ti = self.byname[s['name']]; s = self.struct(ti)
        for kind, name, t, off in self.fieldlist(s['fields']):
            if kind == 'b':
                bn = self.tname(t)
                out.append((base + off, 0, '[base %s]' % bn, ''))
                self.layout(t, base + off, prefix, out, depth + 1)
            elif kind == 'v':
                out.append((base, 4, prefix + '__vftable', 'void**'))
            else:
                out.append((base + off, self.tsize(t), prefix + name, self.tname(t)))
        return out

if __name__ == '__main__':
    T = Types(sys.argv[1])
    if sys.argv[2] == '--enum':
        seen = set()
        for ti, (k, b) in T.rec.items():
            if k != 0x1507: continue
            cnt, prop, ut, fl = struct.unpack_from('<HHII', b, 0); name = cstr(b, 12)[0]
            if prop & 0x80 or sys.argv[3].lower() not in name.lower() or name in seen: continue
            seen.add(name); vals = []
            while fl:
                kk, bb = T.rec[fl]; fl = 0; p = 0
                while p < len(bb):
                    if bb[p] >= 0xF0: p += bb[p] & 0x0F; continue
                    kind, = struct.unpack_from('<H', bb, p); p += 2
                    if kind == 0x1502:
                        p += 2; v, p = numeric(bb, p); n, p = cstr(bb, p); vals.append('%s=%d' % (n, v))
                    elif kind == 0x1404: fl, = struct.unpack_from('<I', bb, p + 2); p += 6
                    else: break
            print('# %s: %s' % (name, ', '.join(vals)))
        sys.exit()
    if sys.argv[2] == '--buscar':
        for n in sorted(n for n in T.byname if sys.argv[3].lower() in n.lower()): print(n, T.struct(T.byname[n])['size'])
        sys.exit()
    for cls in sys.argv[2:]:
        if cls not in T.byname: print('# %s: no está' % cls); continue
        ti = T.byname[cls]
        print('# %s (%d bytes)' % (cls, T.struct(ti)['size']))
        for off, sz, name, tn in sorted(T.layout(ti), key=lambda r: r[0]):
            print('0x%04x %4d  %-40s %s' % (off, sz, name, tn))
