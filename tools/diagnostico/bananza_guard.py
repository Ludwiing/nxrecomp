"""Copia de diagnóstico con guardas de página en la cabecera de las reservas."""
import argparse, subprocess, tempfile
from pathlib import Path
p = argparse.ArgumentParser()
p.add_argument('carpeta', type=Path)
p.add_argument('salida', type=Path)
a = p.parse_args()
c = a.carpeta.resolve()
aqui = Path(__file__).resolve().parent
reserva = 'void f_893fef0(Ctx *c) {'
liberar = 'void f_8940110(Ctx *c) {'
if a.salida.exists(): p.error('la salida debe ser nueva')
with tempfile.TemporaryDirectory(dir=a.salida.resolve().parent) as tmp:
    t = Path(tmp)
    for f in sorted(c.glob('funciones_*.c')):
        s = f.read_text()
        if reserva in s: break
    else: p.error('no está f_893fef0')
    assert s.count(reserva) == 1 and s.count(liberar) == 1
    (t / f.name).write_text(s.replace(reserva, '#include "bananza_guard.h"\nstatic void real_reserva(Ctx *c) {')
                             .replace(liberar, liberar + '\n    guard_antes_liberar(c);'))
    obj = t / 'guard.o'
    subprocess.run(['clang','-O1','-march=x86-64-v3','-w','-I', aqui.parent.parent/'runtime',
                    '-I', aqui, '-I', c, '-c', str(t/f.name), '-o', str(obj)], check=True)
    objs = sorted((c/'obj').glob('*.o'))
    objs.remove(c/'obj'/(f.name+'.o'))
    exe = t/'juego'
    subprocess.run(['clang','-fuse-ld=lld', *map(str,objs), str(obj), '-lm','-lpthread','-lSDL3',
                    '-lEGL','-lOpenGL','-lopus','-lvpx','-lvulkan','-lstdc++','-o', str(exe)], check=True)
    a.salida.hardlink_to(exe)
