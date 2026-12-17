"""Comprueba `rally_replay run --car` (lote 12, replay-coche). Solo biblioteca estándar.

    python check_replay_car.py <rally_replay> <grabacion.rrec> <mismo_coche.car> <otro_coche.car> <cwd>

Cuatro pasadas, sin ninguna cifra de hash escrita aquí (se comparan entre sí):
  (a) sin --car: código 0 y «hash OK»; se guarda H0.
  (b) --car con el coche que lleva la grabación: código 0, H1 == H0, aviso «no es comparable»,
      sin «hash OK» ni «FALLO».
  (c) --car con otro coche, ruta relativa (data/cars/...) y el directorio de trabajo fuera de la
      raíz del repositorio (prueba la búsqueda hacia arriba desde la carpeta del exe): código 0,
      H2 != H0 y el mismo aviso.
  (d) --car con un archivo que no existe: código 2 y la ruta escrita en el error.
"""

import re
import subprocess
import sys

HASH = re.compile(r"hash: (0x[0-9a-f]{16})")


def run(exe, rrec, car, cwd):
    cmd = [exe, "run", rrec] + (["--car", car] if car is not None else [])
    # text=True traduce los \r\n de la consola de Windows a \n.
    out = subprocess.run(cmd, capture_output=True, check=False, text=True, encoding="utf-8",
                         errors="replace", cwd=cwd)
    return out.returncode, out.stdout, out.stderr


def fail(msg):
    sys.exit(f"replay --car: {msg}")


def hash_of(stdout, label):
    m = HASH.search(stdout)
    if m is None:
        fail(f"{label}: no sale la línea «hash: 0x...»")
    return m.group(1)


def check_warning(stdout, label):
    if "no es comparable" not in stdout:
        fail(f"{label}: falta el aviso «no es comparable»")
    if "hash OK" in stdout or "FALLO" in stdout:
        fail(f"{label}: con --car no puede salir «hash OK» ni «FALLO»")


def main(exe, rrec, same_car, other_car, cwd):
    code, out, _ = run(exe, rrec, None, cwd)
    if code != 0 or "hash OK" not in out:
        fail(f"(a) sin --car: código {code}, se esperaba 0 con «hash OK»")
    h0 = hash_of(out, "(a)")

    code, out, err = run(exe, rrec, same_car, cwd)
    if code != 0:
        fail(f"(b) código {code}: {err}")
    check_warning(out, "(b)")
    h1 = hash_of(out, "(b)")
    if h1 != h0:
        fail(f"(b) el mismo coche da otro hash ({h1} frente a {h0}): parse_car no trata igual "
             "los finales de línea; es de otro carril")

    code, out, err = run(exe, rrec, other_car, cwd)
    if code != 0:
        fail(f"(c) código {code}: {err}")
    check_warning(out, "(c)")
    h2 = hash_of(out, "(c)")
    if h2 == h0:
        fail(f"(c) otro coche da el mismo hash ({h2}): --car no se aplica")

    missing = "data/cars/no_existe_replay_car.car"
    code, out, err = run(exe, rrec, missing, cwd)
    if code != 2:
        fail(f"(d) archivo que no existe: código {code}, se esperaba 2")
    if "no_existe_replay_car.car" not in err:
        fail(f"(d) el error no dice la ruta escrita: {err!r}")
    print("replay --car correcto: mismo coche = mismo hash, otro coche = otro hash, "
          "archivo inexistente = código 2")


if __name__ == "__main__":
    if len(sys.argv) != 6:
        sys.exit(__doc__)
    main(*sys.argv[1:])
