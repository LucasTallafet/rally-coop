"""Regresión de aislamiento de tests/ci. Solo Git local, dentro de un temporal propio.

Ejecutar con Python, nunca con un alias de Git. Por defecto reproduce la herencia
de GIT_DIR. Con --cinco, también exporta las otras cuatro rutas al proceso hijo.
La copia mínima del código también es desechable, incluso en el modo propiedad.
"""

import argparse
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

FUENTE = Path(__file__).resolve().parents[2]
RUTAS = ("GIT_DIR", "GIT_WORK_TREE", "GIT_INDEX_FILE", "GIT_COMMON_DIR", "GIT_OBJECT_DIRECTORY")
ARCHIVOS = (
    "tests/ci/test_rutas.py",
    "tests/ci/test_barreras.ps1",
    "tools/ci/comprobar.ps1",
    "tools/ci/propiedad.ps1",
    "tools/ci/instalar-hooks.ps1",
    "tools/ci/pre-push",
    "tools/ci/promover.ps1",
    ".claude/hooks/rutas.py",
    ".claude/hooks/propiedad.json",
)


def git(repo, entorno, *args):
    return subprocess.run(
        ["git", "--no-optional-locks", "-C", str(repo), *args],
        env=entorno, cwd=repo, capture_output=True, check=True, timeout=30
    ).stdout


def preparar(repo, entorno):
    repo.mkdir()
    git(repo, entorno, "init", "-q", "-b", "integracion")
    real = git(repo, entorno, "rev-parse", "--absolute-git-dir").decode().strip()
    if Path(real).resolve() != (repo / ".git").resolve():
        raise RuntimeError("init fuera de la carpeta de prueba")
    (repo / "README.md").write_text("referencia original\n", encoding="utf-8")
    git(repo, entorno, "add", "--", "README.md")
    git(repo, entorno, "-c", "user.name=t", "-c", "user.email=t@t", "commit", "-qm", "base")
    git(repo, entorno, "branch", "control")
    git(repo, entorno, "tag", "testigo")


def estado(repo, entorno):
    carpeta = repo / ".git"
    archivos = {}
    for ruta in ("config", "HEAD", "index", "packed-refs", "logs/HEAD"):
        f = carpeta / ruta
        archivos[ruta] = hashlib.sha256(f.read_bytes()).digest() if f.exists() else None
    archivos["refs"] = git(repo, entorno, "for-each-ref", "--format=%(refname) %(objectname)")
    archivos["copias"] = git(repo, entorno, "worktree", "list", "--porcelain")
    archivos["core.bare"] = git(repo, entorno, "config", "--local", "--get", "core.bare").strip()
    if archivos["core.bare"] != b"false":
        raise RuntimeError("core.bare cambió en el testigo")
    return archivos


def probar(base, cinco):
    # No se cambia os.environ. Ninguna ruta del padre se usa como repositorio.
    limpio = os.environ.copy()
    for nombre in (*RUTAS, "GIT_ALTERNATE_OBJECT_DIRECTORIES", "GIT_CONFIG_PARAMETERS", "GIT_NAMESPACE"):
        limpio.pop(nombre, None)
    limpio.update(GIT_CEILING_DIRECTORIES=str(base), GIT_ALLOW_PROTOCOL="file", GIT_TERMINAL_PROMPT="0",
                  PYTHONDONTWRITEBYTECODE="1")
    testigo, suite = base / "a", base / "b"
    for repo in (testigo, suite):
        preparar(repo, limpio)
    # Los temporales cuelgan de una copia desechable. Si se perdiera el
    # techo, la primera .git alcanzable seguiría siendo la de la maqueta.
    temporales = suite / "t"
    temporales.mkdir()
    limpio.update(TEMP=str(temporales), TMP=str(temporales), TMPDIR=str(temporales))
    for nombre in ARCHIVOS:
        destino = suite / nombre
        destino.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(FUENTE / nombre, destino)
    entorno = limpio.copy()
    carpeta = testigo / ".git"
    entorno["GIT_DIR"] = str(carpeta)
    if cinco:
        entorno.update(GIT_WORK_TREE=str(testigo), GIT_INDEX_FILE=str(carpeta / "index"),
                       GIT_COMMON_DIR=str(carpeta), GIT_OBJECT_DIRECTORY=str(carpeta / "objects"))
    # Control positivo, de solo lectura. Sin el saneamiento Git ve el testigo
    # aunque el directorio actual sea el segundo repositorio.
    visto = git(suite, entorno, "rev-parse", "--absolute-git-dir").decode().strip()
    if Path(visto).resolve() != carpeta.resolve():
        raise RuntimeError("el control no reprodujo la herencia de GIT_DIR")
    estados = {repo: estado(repo, limpio) for repo in (testigo, suite)}
    ci = suite / "tests" / "ci"
    pruebas = [("hook", [sys.executable, "-B", str(ci / "test_rutas.py"), "hook"])]
    for modo in ("push", "promover", "propiedad"):
        pruebas.append((modo, ["powershell.exe", "-NoProfile", "-ExecutionPolicy", "Bypass",
                               "-File", str(ci / "test_barreras.ps1"), modo]))
    for modo, orden in pruebas:
        try:
            r = subprocess.run(orden, cwd=suite, env=entorno, capture_output=True, timeout=300)
        finally:
            # Una salida 1, una excepción o un timeout tampoco pueden alterar el padre.
            for repo, original in estados.items():
                actual = estado(repo, limpio)
                cambios = [k for k in original if original[k] != actual[k]]
                if cambios:
                    raise RuntimeError(f"{modo} alteró {repo.name}: {', '.join(cambios)}")
        salida = (r.stdout + r.stderr).decode("utf-8", "replace")
        if r.returncode or "FALLO" in salida or " casos, 0 fallos" not in salida:
            raise RuntimeError(f"{modo} devolvió {r.returncode}\n{salida[-2000:]}")
        linea = next(s.strip() for s in salida.splitlines() if " casos, 0 fallos" in s)
        print(f"ok   {modo} ({linea}), config, referencias, HEAD, índice y copias intactos", flush=True)
    # comprobar.ps1 no limpia el entorno: se niega a arrancar.
    r = subprocess.run(["powershell.exe", "-NoProfile", "-ExecutionPolicy", "Bypass",
                        "-File", str(suite / "tools" / "ci" / "comprobar.ps1")],
                       cwd=suite, env=entorno, capture_output=True, timeout=120)
    salida = (r.stdout + r.stderr).decode("utf-8", "replace")
    if r.returncode != 1 or "heredadas de git GIT_DIR" not in salida:
        raise RuntimeError(f"comprobar.ps1 arrancó con GIT_DIR heredado ({r.returncode})\n{salida[-2000:]}")
    for repo, original in estados.items():
        if estado(repo, limpio) != original:
            raise RuntimeError(f"comprobar.ps1 alteró {repo.name}")
    print("ok   comprobar.ps1 se niega a arrancar con el entorno heredado", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cinco", action="store_true")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="rca-") as carpeta:
        base = Path(carpeta).resolve()
        if base.parent != Path(tempfile.gettempdir()).resolve() or not base.name.startswith("rca-"):
            raise RuntimeError("temporal ajeno")
        probar(base, args.cinco)
    print("5 casos, 0 fallos")


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    try:
        main()
    except Exception as exc:
        print(f"FALLO {exc}")
        sys.exit(1)
