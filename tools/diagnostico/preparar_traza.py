"""Copia el C de un juego e inyecta nx_trace_pc antes de cada store del código invitado.

Cada etiqueta L_<pc> cuyo cuerpo empieza con una llamada st8/st16/st32/st64/stq
recibe `nx_trace_pc(c, 0x<pc>ull);`. Con el anillo de nxrt.h se pueden volcar
las últimas escrituras ARM de todos los hilos al cerrar.
"""
import re, shutil, sys
from pathlib import Path

src, dst = Path(sys.argv[1]), Path(sys.argv[2])
if dst.exists():
    shutil.rmtree(dst)
dst.mkdir(parents=True)
for item in src.iterdir():
    if item.is_dir():
        shutil.copytree(item, dst / item.name)
    else:
        shutil.copy2(item, dst / item.name)

lab = re.compile(r'^(L_[0-9a-f]+):')
store = re.compile(r'\bst(8|16|32|64|q)\(')
n = 0
for f in sorted(dst.glob('*.c')):
    lines = f.read_text().splitlines(keepends=True)
    out = []
    for i, ln in enumerate(lines):
        out.append(ln)
        m = lab.match(ln)
        if m and i + 1 < len(lines) and store.search(lines[i + 1]):
            out.append(f'    nx_trace_pc(c, 0x{m.group(1)[2:]}ull);\n')
            n += 1
    f.write_text(''.join(out))
print('inserciones', n)
