"""Anota el ensamblador exportado por ExportAsm.java con los nombres de campo del PDB.
Uso: python -I anotar_asm.py <pdb> <ctor.asm> [Clase ...]   (sin clases: todas las funciones del .asm)
Para cada escritura [REG + desp] dentro de un constructor dice qué campo es y, si es un inmediato, su valor
como entero y como float. Se asume que 'this' es el registro al que se copió ECX al principio (MOV reg,ECX)."""
import re, struct, sys
sys.path.insert(0, __file__.rsplit('\\', 1)[0].rsplit('/', 1)[0])
from pdb_types import Types

T = Types(sys.argv[1])
# Constantes en memoria: se leen del .exe que está junto al .pdb (secciones PE → desplazamiento en el archivo).
_exe = open(sys.argv[1][:-4] + '.exe', 'rb').read()
_pe = struct.unpack_from('<I', _exe, 0x3c)[0]
_nsec, = struct.unpack_from('<H', _exe, _pe + 6); _opt, = struct.unpack_from('<H', _exe, _pe + 20)
_base, = struct.unpack_from('<I', _exe, _pe + 24 + 28)
_secs = [struct.unpack_from('<IIII', _exe, _pe + 24 + _opt + 40 * i + 8) for i in range(_nsec)]
def memf(va):
    rva = va - _base
    for vsz, vaddr, rsz, raw in _secs:
        if vaddr <= rva < vaddr + rsz: return struct.unpack_from('<f', _exe, raw + rva - vaddr)[0]
    return None
want = set(sys.argv[3:])
funcs, cur = [], None
for ln in open(sys.argv[2], encoding='utf-8'):
    if ln.startswith('// '):
        _, addr, full = ln.split(None, 2); cur = (full.strip(), []); funcs.append(cur)
    elif cur: cur[1].append(ln.rstrip())

def fmtimm(v):
    v &= 0xffffffff
    f = struct.unpack('<f', struct.pack('<I', v))[0]
    if v and 1e-6 < abs(f) < 1e7 and v > 0x1000000: return '%d (float %g)' % (v, f)
    return '%d' % (v - (1 << 32) if v & 0x80000000 else v)

for full, lines in funcs:
    cls = full.split('::')[0]
    if want and cls not in want: continue
    if cls not in T.byname: continue
    lay = T.layout(T.byname[cls])
    fields = sorted([(o, s, n) for o, s, n, t in lay if s > 0])
    def field(off):
        best = None
        for o, s, n in fields:
            if o <= off < o + s: best = (n, off - o)
        return best
    this = {'ECX'}
    xmm = {}
    print('==== %s' % full)
    for l in lines:
        m = re.match(r'\s+(\w+)\s+(\w+)\s+(.*)', l)
        if not m: continue
        addr, op, args = m.groups()
        xm = re.match(r'(XMM\d),(.*)', args)
        if xm and op in ('MOVSS', 'MULSS', 'ADDSS', 'SUBSS', 'DIVSS', 'CVTSI2SS'):
            r, src = xm.groups()
            c = re.match(r'dword ptr \[(0x[0-9a-f]+)\]$', src)
            if c: src = '%g' % memf(int(c.group(1), 16))
            else:
                fm = re.match(r'dword ptr \[(E\w\w) \+ (0x[0-9a-f]+)\]$', src)
                if fm and fm.group(1) in this:
                    fl = field(int(fm.group(2), 16)); src = 'this.' + (fl[0] if fl else '?')
                src = xmm.get(src, src)
            sym = {'MOVSS': None, 'CVTSI2SS': None, 'MULSS': '*', 'ADDSS': '+', 'SUBSS': '-', 'DIVSS': '/'}[op]
            xmm[r] = src if sym is None else '(%s %s %s)' % (xmm.get(r, r), sym, src)
        mm = re.match(r'(E\w\w),ECX$', args)
        if op == 'MOV' and mm: this.add(mm.group(1))
        dst = re.match(r'(?:byte|word|dword|qword) ptr \[(E\w\w) \+ (0x[0-9a-f]+)\],(.*)', args)
        if not dst or dst.group(1) not in this: continue
        off, src = int(dst.group(2), 16), dst.group(3)
        fld = field(off)
        name = ('%s+%d' % fld if fld and fld[1] else fld[0]) if fld else '?'
        val = fmtimm(int(src, 16)) if re.match(r'0x[0-9a-f]+$', src) else xmm.get(src, src)
        print('  0x%04x %-34s = %s   [%s]' % (off, name, val, op))
