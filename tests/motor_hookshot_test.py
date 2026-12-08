#!/usr/bin/env python3
# Motor Hookshot de NX2Linux con un make_game.py falso, en un HOME y XDG temporales: no usa ningún juego.
import json, os, shutil, sys, tempfile

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
tmp = tempfile.mkdtemp(prefix="hookshot-falso-")
os.environ.update(HOME=tmp, XDG_CONFIG_HOME=os.path.join(tmp, ".config"),
                  XDG_DATA_HOME=os.path.join(tmp, ".local/share"),
                  FAKE_LOG=os.path.join(tmp, "llamadas.txt"), FAKE_LAUNCHED=os.path.join(tmp, "lanzado.txt"))

FALSO = r'''
import argparse, os, sys
p = argparse.ArgumentParser()
for a in ("--nup", "--romfs", "--exefs", "--out", "--language"):
    p.add_argument(a)
p.add_argument("--check", action="store_true")
a = p.parse_args()
with open(os.environ["FAKE_LOG"], "a") as f:
    f.write(" ".join(sys.argv[1:]) + "\n")
if a.check:
    print("@@check " + ("bad no es el juego" if os.environ.get("FAKE_BAD") else "ok version conocida"), flush=True)
    sys.exit(0)
print("@@progress 0.25", flush=True)
print("compilando (falso)", flush=True)
os.makedirs(a.out, exist_ok=True)
lz = os.path.join(a.out, "hookshot")
with open(lz, "w") as f:
    f.write('#!/bin/sh\necho "$PWD $*" > "$FAKE_LAUNCHED"\n')
os.chmod(lz, 0o755)
print("@@progress 1.0", flush=True)
'''


def construir(motor, j, desde=None):
    avisos = []
    c = motor.Construccion(j, lambda paso, frac, linea: avisos.append((paso, frac, linea)), desde=desde,
                           motivo="prueba sintética")
    c.empezar()
    c.hilo.join(120)
    assert not c.hilo.is_alive(), "la construcción no terminó"
    return avisos


def main():
    nx2 = os.path.join(tmp, "Projects/Hookshot-v2.1.0/nx2")   # donde el motor busca el CLI local de la 2.1.0
    os.makedirs(nx2)
    with open(os.path.join(nx2, "make_game.py"), "w") as f:
        f.write(FALSO)

    sys.path.insert(0, os.path.join(RAIZ, "app"))
    from nx2linux import motor, especiales   # después de fijar XDG_*: motor arma sus rutas al importarse

    jid = "0400486024dec000"
    carpeta = os.path.join(motor.DATA_DIR, "juegos", jid)
    os.makedirs(carpeta)
    nup = os.path.join(tmp, "falso.nup")
    with open(nup, "wb") as f:
        f.write(b"no es un juego")
    with open(os.path.join(carpeta, "juego.json"), "w") as f:
        json.dump({"nombre": "falso", "origen": {"base": nup, "update": None, "dlc": []}, "pasos": {}}, f)

    j = motor.Juego(carpeta)
    assert isinstance(motor.motor_especial(j), especiales.Hookshot), "OoT S2 no va por el motor Hookshot"
    assert especiales.Hookshot().repo() == os.path.dirname(nx2), "el registro nombraría otra carpeta de Hookshot"

    avisos = construir(motor, j)
    assert avisos[-1][0] == "fin", avisos[-6:]
    llamadas = open(os.environ["FAKE_LOG"]).read().splitlines()
    salida = os.path.join(carpeta, "hookshot")
    assert llamadas == [f"--check --nup {nup}", f"--nup {nup} --out {salida} --language es-419"], llamadas
    assert any(p == "compilar" and f is not None and 0.9 < f <= 1 for p, f, _ in avisos), "no llegó @@progress al 100 %"

    j = motor.Juego(carpeta)
    assert j.listo, j.datos["pasos"]
    assert j.nombre == "The Legend of Zelda: Ocarina of Time", j.nombre
    assert os.path.isfile(os.path.join(motor.APPS_DIR, f"nx2linux-{jid}.desktop"))

    motor.jugar(j).wait(10)
    assert open(os.environ["FAKE_LAUNCHED"]).read().strip() == salida, "no abrió el lanzador de la carpeta"

    # Con un perfil de usuario: exe + image.bin --romfs --user
    usuario = os.path.join(tmp, "perfil")
    j.datos["hookshot"]["usuario"] = usuario
    j.guardar()
    motor.jugar(motor.Juego(carpeta)).wait(10)
    assert open(os.environ["FAKE_LAUNCHED"]).read().split() == [
        salida, os.path.join(salida, "image.bin"), "--romfs", os.path.join(salida, "romfs"), "--user", usuario]

    # Pasos con fecha pero sin el ejecutable (carpeta borrada o pasos del camino genérico): Construir vuelve a compilar
    shutil.rmtree(salida)
    j = motor.Juego(carpeta)
    assert all(j.datos["pasos"].get(k) for k, _, _ in motor.PASOS) and not j.listo
    n_antes = len(open(os.environ["FAKE_LOG"]).read().splitlines())
    avisos = construir(motor, j)
    assert avisos[-1][0] == "fin", avisos[-4:]
    assert len(open(os.environ["FAKE_LOG"]).read().splitlines()) == n_antes + 1, "no volvió a llamar a Hookshot"
    assert motor.Juego(carpeta).listo, "sigue sin ejecutable tras Construir"

    # --check que dice "bad": la construcción falla con el motivo de Hookshot
    os.environ["FAKE_BAD"] = "1"
    avisos = construir(motor, motor.Juego(carpeta), desde="recompilar")
    assert avisos[-1][:2] == ("error", None) and "no es el juego" in avisos[-1][2], avisos[-3:]

    # El .nup con que se agregó ya no está y "hookshot" no guarda su ruta (como lo dejó una sesión vieja):
    # el aviso nombra ese .nup en vez de pedir una carpeta exefs/romfs que nunca hubo, y no llama a Hookshot
    del os.environ["FAKE_BAD"]
    j = motor.Juego(carpeta)
    j.datos["hookshot"] = {"usuario": usuario}
    j.guardar()
    os.remove(nup)
    n_antes = len(open(os.environ["FAKE_LOG"]).read().splitlines())
    avisos = construir(motor, motor.Juego(carpeta))
    assert avisos[-1][:2] == ("error", None) and f"ya no está {nup}" in avisos[-1][2], avisos[-3:]
    assert len(open(os.environ["FAKE_LOG"]).read().splitlines()) == n_antes, "llamó a Hookshot sin el juego"

    print("OK: motor Hookshot de NX2Linux (pasos, progreso, menú, jugar, --user, ejecutable perdido, --check bad, "
          ".nup perdido)")


try:
    main()
finally:
    shutil.rmtree(tmp, ignore_errors=True)
