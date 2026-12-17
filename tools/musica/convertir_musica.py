"""Pasa la música OGG del data.vra del usuario a AAC (ADTS, LC, 44,1 kHz estéreo) para el decodificador por hardware.
Uso: python -I convertir_musica.py <data.raw> <ffmpeg.exe> <carpeta_salida>   (uso personal: los .aac no se reparten)"""
import os, subprocess, sys, tempfile
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', 'vra'))
import vra_list
raw, ff, out = sys.argv[1], sys.argv[2], sys.argv[3]
d = open(raw, 'rb').read()
os.makedirs(out, exist_ok=True)
tot_in = tot_out = 0
with tempfile.TemporaryDirectory() as tmp:
    for name, p, sz in vra_list.entries(d):
        if not name or not name.endswith('.ogg'): continue
        src = os.path.join(tmp, 'm.ogg'); open(src, 'wb').write(d[p:p+sz])
        dst = os.path.join(out, name.replace('/', '__')[:-4] + '.aac')
        subprocess.run([ff, '-v', 'error', '-y', '-i', src, '-ac', '2', '-ar', '44100', '-c:a', 'aac',
                        '-profile:a', 'aac_low', '-b:a', '128k', '-f', 'adts', dst], check=True)
        tot_in += sz; tot_out += os.path.getsize(dst)
        print(f'{name}: {sz/1024:.0f} KB -> {os.path.getsize(dst)/1024:.0f} KB')
print(f'total OGG {tot_in/2**20:.1f} MiB -> AAC {tot_out/2**20:.1f} MiB')
