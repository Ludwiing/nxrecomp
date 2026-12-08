"""Construye una copia de diagnóstico usando los objetos de Bananza ya compilados."""
import argparse
import subprocess
import tempfile
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("carpeta", type=Path, help="carpeta c del juego")
parser.add_argument("salida", type=Path, help="ejecutable nuevo")
args = parser.parse_args()
c = args.carpeta.resolve()
aqui = Path(__file__).resolve().parent
reserva = "void f_893fef0(Ctx *c) {"
liberar = "void f_8940110(Ctx *c) {"
if args.salida.exists():
    parser.error("la salida debe ser nueva")
with tempfile.TemporaryDirectory(dir=args.salida.resolve().parent) as tmp:
    trabajo = Path(tmp)
    for fuente in sorted(c.glob("funciones_*.c")):
        codigo = fuente.read_text()
        if reserva in codigo:
            break
    else:
        parser.error("falta la función de reserva de esta versión de Bananza")
    if codigo.count(reserva) != 1 or codigo.count(liberar) != 1:
        parser.error("las funciones del asignador deben estar en la misma unidad")
    fuente_diag = trabajo / fuente.name
    fuente_diag.write_text(codigo.replace(reserva, '#include "bananza_heap.h"\nstatic void bananza_reserva_real(Ctx *c) {')
                           .replace(liberar, liberar + "\n    bananza_antes_de_liberar(c);"))
    obj = trabajo / "reserva.o"
    subprocess.run(["clang", "-O1", "-march=x86-64-v3", "-w", "-I", aqui.parent.parent / "runtime",
                    "-I", aqui, "-I", c, "-c", fuente_diag, "-o", obj], check=True)
    objetos = sorted((c / "obj").glob("*.o"))
    objetos.remove(c / "obj" / (fuente.name + ".o"))
    exe = trabajo / "juego"
    subprocess.run(["clang", "-fuse-ld=lld", *objetos, obj, "-lm", "-lpthread", "-lSDL3",
                    "-lEGL", "-lOpenGL", "-lopus", "-lvpx", "-lvulkan", "-lstdc++", "-o", exe], check=True)
    args.salida.hardlink_to(exe)
