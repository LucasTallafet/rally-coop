<#
.SYNOPSIS
Pruebas de congelar.ps1 con un ejecutable ficticio, datos y JUnit sintético.
No se ejecuta rally.exe ni se usa el repositorio de trabajo como destino.
#>
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version 3.0
$script:casos = 0
$script:fallos = 0
$ci = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\..\tools\ci\congelar.ps1')).Path
$padre = (Resolve-Path -LiteralPath ([IO.Path]::GetTempPath())).Path.TrimEnd('\')
$nombreBase = 'rcf-' + [Guid]::NewGuid().ToString('N').Substring(0, 12)
$base = Join-Path $padre $nombreBase
$repo = Join-Path $base 'Prueba á'
$utf8 = New-Object Text.UTF8Encoding $false

function Esperar([string]$nombre, [bool]$ok, [string]$detalle = '') {
    $script:casos++
    if ($ok) { Write-Host "ok   $nombre" } else { Write-Host "FALLO $nombre $detalle"; $script:fallos++ }
}

function GitOk {
    $salida = & git --no-optional-locks -C $script:repo @args
    if ($LASTEXITCODE -ne 0) { throw "git $($args -join ' ') ha fallado" }
    $salida
}

function Escribir([string]$relativa, [string]$texto) {
    $archivo = Join-Path $repo $relativa
    [IO.Directory]::CreateDirectory((Split-Path -Parent $archivo)) | Out-Null
    [IO.File]::WriteAllText($archivo, $texto, $utf8)
}

function Lanzar([string]$nombre, [int]$lote = 0) {
    $opciones = @('-Nombre', $nombre, '-Repositorio', $repo)
    if ($lote) { $opciones += @('-Lote', [string]$lote) }
    $antes = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try {
        $salida = (& powershell -NoProfile -ExecutionPolicy Bypass -File $ci @opciones 2>&1 | Out-String)
        $codigo = $LASTEXITCODE
    } finally { $ErrorActionPreference = $antes }
    [pscustomobject]@{ Codigo = $codigo; Salida = $salida }
}

function Estado-Git {
    $archivos = @(Get-ChildItem -LiteralPath (Join-Path $repo '.git') -File -Recurse -Force |
        Sort-Object FullName | ForEach-Object {
            # También funciona con el entorno mínimo que hereda Windows PowerShell de CTest.
            $algoritmo = [Security.Cryptography.SHA256]::Create()
            try { $suma = [BitConverter]::ToString($algoritmo.ComputeHash([IO.File]::ReadAllBytes($_.FullName))) }
            finally { $algoritmo.Dispose() }
            "$($_.FullName) $($_.LastWriteTimeUtc.Ticks) $suma"
        })
    $archivos -join '|'
}

function Rechazar([string]$motivo, [string]$patron) {
    $r = Lanzar 'rechazo' 11
    Esperar $motivo ($r.Codigo -eq 1 -and $r.Salida -match $patron -and
        -not (Test-Path -LiteralPath (Join-Path $repo 'pruebas\rechazo'))) $r.Salida
}

# El límite queda por debajo de cualquier repositorio antecesor, también en CI.
foreach ($clave in @('GIT_DIR','GIT_WORK_TREE','GIT_INDEX_FILE','GIT_COMMON_DIR','GIT_OBJECT_DIRECTORY')) {
    Remove-Item -LiteralPath "Env:$clave" -ErrorAction SilentlyContinue
}
$env:GIT_CEILING_DIRECTORIES = $base
New-Item -ItemType Directory -Path $base | Out-Null
try {
    New-Item -ItemType Directory -Path $repo | Out-Null
    GitOk init -q -b integracion
    if (-not (Test-Path -LiteralPath (Join-Path $repo '.git\config'))) { throw 'init fuera de la prueba' }
    Escribir '.gitignore' "build/`nmensajes/`n"
    Escribir 'data\cars\señal [1].car' 'contenido á'
    Escribir 'data\stages\vacío.stage' ''
    Escribir 'data\game\.prueba' 'oculto'
    GitOk add -A
    GitOk -c user.name=t -c user.email=t@t commit -q -m 'base'
    $commit = GitOk rev-parse HEAD
    $release = 'build\windows-release'
    $xml = "$release\comprobar-ctest.xml"
    $exe = "$release\src\Release\rally.exe"
    $archivo = Join-Path $repo $exe
    $junit = @'
<testsuite name="(empty)" tests="4" failures="0" skipped="0" disabled="0">
<testcase name="sim_world: state fingerprint" status="run"><system-out>RALLY_SUMMARY huella=0x0123456789abcdef
RALLY_SUMMARY sim_version=9</system-out></testcase>
<testcase name="telemetry: same CSV" status="run"><system-out>RALLY_SUMMARY telemetria=0x123456789abcdef0</system-out></testcase>
<testcase name="replay.info_stage_v8" status="run"><system-out>hash del suelo:      0xabcdef0123456789</system-out></testcase>
<testcase name="replay.run_stage_changed" status="run"><system-out>hash del suelo:      0x9999999999999999</system-out></testcase>
</testsuite>
'@
    Rechazar 'falta el ejecutable' 'falta rally'
    Escribir $exe 'exe ficticio'
    [IO.File]::SetLastWriteTimeUtc($archivo, [DateTime]::UtcNow.AddDays(-2))
    Rechazar 'ejecutable anterior al commit' 'rally.exe es anterior'
    Escribir $exe 'exe ficticio'
    Rechazar 'sin resultado de Release' 'JUnit'
    Escribir $xml $junit
    [IO.File]::SetLastWriteTimeUtc((Join-Path $repo $xml), [DateTime]::UtcNow.AddDays(-1))
    Rechazar 'resultado anterior al ejecutable' 'JUnit'
    Escribir $xml ($junit.Replace('failures="0"', 'failures="1"'))
    Rechazar 'resultado fallido' 'failures'
    Escribir $xml ($junit.Replace('status="run"', 'status="notrun"'))
    Rechazar 'prueba omitida' 'omitidas'
    Escribir $xml ($junit.Replace('hash del suelo:', 'texto:'))
    Rechazar 'falta suelo' 'suelo'
    Escribir $xml ($junit.Replace('RALLY_SUMMARY sim_version=9', 'RALLY_SUMMARY huella=0x9999999999999999'))
    Rechazar 'dos huellas diferentes' 'huella'
    Escribir $xml $junit
    Escribir 'pendiente.txt' 'ajeno'
    Rechazar 'archivo sin seguimiento' 'con cambios'
    Remove-Item -LiteralPath (Join-Path $repo 'pendiente.txt')
    Escribir 'data\game\.prueba' 'cambio'
    Rechazar 'cambios sin preparar' 'con cambios'
    GitOk add -- 'data/game/.prueba'
    Rechazar 'cambios en el índice' 'con cambios'
    Escribir 'data\game\.prueba' 'oculto'
    GitOk add -- 'data/game/.prueba'
    foreach ($invalido in @('..\fuera', 'C:\fuera', 'NUL.txt', 'x.', 'a:b', 'a/b')) {
        $r = Lanzar $invalido 11
        Esperar "nombre rechazado $invalido" ($r.Codigo -eq 1 -and $r.Salida -match 'nombre de prueba') $r.Salida
    }
    Escribir 'mensajes\lote-11\prueba.md' 'preguntas'
    Escribir 'mensajes\lote-11\perfiles\01.txt' 'perfil'
    Escribir 'mensajes\lote-11\perfiles\sub\02.txt' 'otro'
    Escribir 'mensajes\lote-11\estado.md' 'no copiar'
    Escribir 'mensajes\lote-10\prueba.md' 'otro lote'
    Escribir "$release\src\Release\ajustes.txt" 'no incluir ajustes'
    $antes = Estado-Git
    $r = Lanzar 'lote-11'
    Esperar 'congelar sin -Lote infiere el número' ($r.Codigo -eq 0) $r.Salida
    if ($r.Codigo -ne 0) { throw 'no se pudo inspeccionar la copia' }
    Esperar 'no se escribe en Git, incluido el índice' ((Estado-Git) -ceq $antes)
    $dest = Join-Path $repo 'pruebas\lote-11'
    $manifiesto = Join-Path $dest 'manifiesto.txt'
    $lineas = [IO.File]::ReadAllLines($manifiesto)
    Esperar 'rama, commit y fecha ISO' ($lineas -contains 'rama=integracion' -and
        $lineas -contains "commit=$commit" -and @($lineas -match '^fecha=\d{4}-\d\d-\d\dT').Count -eq 1)
    Esperar 'tres hashes y el suelo correcto' ($lineas -contains 'huella=0x0123456789abcdef' -and
        $lineas -contains 'telemetria=0x123456789abcdef0' -and $lineas -contains 'suelo=0xabcdef0123456789')
    $archivos = @('rally.exe', 'data/cars/señal [1].car', 'data/stages/vacío.stage', 'data/game/.prueba',
        'mensajes/lote-11/prueba.md', 'mensajes/lote-11/perfiles/01.txt', 'mensajes/lote-11/perfiles/sub/02.txt')
    $lista = @(Get-ChildItem -LiteralPath $dest -Force -Recurse -File)
    Esperar 'solo lo pedido, sin ajustes ni otros lotes' ($lista.Count -eq $archivos.Count + 1 -and
        @($lineas -match '^[a-f0-9]{64}  ').Count -eq $archivos.Count)
    foreach ($ruta in $archivos) {
        $src = if ($ruta -eq 'rally.exe') { $archivo } else { Join-Path $repo $ruta }
        $copia = Join-Path $dest $ruta
        $sha = [Security.Cryptography.SHA256]::Create()
        try {
            $hash = [BitConverter]::ToString($sha.ComputeHash([IO.File]::ReadAllBytes($src))).Replace('-', '').ToLowerInvariant()
            $copiado = [BitConverter]::ToString($sha.ComputeHash([IO.File]::ReadAllBytes($copia))).Replace('-', '').ToLowerInvariant()
        } finally { $sha.Dispose() }
        Esperar "bytes y SHA-256 de $ruta" ($copiado -eq $hash -and $lineas -ccontains "$hash  $ruta")
    }
    $r = Lanzar 'lote-11'
    Esperar 'impide sobreescritura' ($r.Codigo -eq 1 -and $r.Salida -match 'ya existe' -and
        [IO.File]::ReadAllText((Join-Path $dest 'rally.exe')) -eq 'exe ficticio') $r.Salida
    # El director decide si quiere el parche separado de .gitignore.
    Escribir '.git\info\exclude' "/pruebas/`n"
    $r = Lanzar 'sin perfiles á' 17
    Esperar 'nombre libre, sin archivos de prueba' ($r.Codigo -eq 0 -and
        -not (Test-Path -LiteralPath (Join-Path $repo 'pruebas\sin perfiles á\mensajes'))) $r.Salida
    Escribir 'mensajes\lote-16\prueba.md' 'solo texto'
    $r = Lanzar 'lote-16'
    Esperar 'prueba sin perfiles' ($r.Codigo -eq 0 -and
        (Test-Path -LiteralPath (Join-Path $repo 'pruebas\lote-16\mensajes\lote-16\prueba.md'))) $r.Salida
    Escribir 'mensajes\lote-15\perfiles\uno.txt' 'perfil'
    $r = Lanzar 'lote-15'
    Esperar 'perfiles sin prueba' ($r.Codigo -eq 0 -and
        (Test-Path -LiteralPath (Join-Path $repo 'pruebas\lote-15\mensajes\lote-15\perfiles\uno.txt'))) $r.Salida
    Escribir 'mensajes\lote-14\perfiles' 'no es carpeta'
    $r = Lanzar 'lote-14'
    Esperar 'fallo a mitad sin publicar ni dejar residuos' ($r.Codigo -eq 1 -and
        -not (Test-Path -LiteralPath (Join-Path $repo 'pruebas\lote-14')) -and
        @(Get-ChildItem -LiteralPath (Join-Path $repo 'pruebas') -Filter '.preparando-*' -Force).Count -eq 0) $r.Salida
} finally {
    $dir = (Resolve-Path -LiteralPath $base).Path
    if ($dir -ne (Join-Path $padre $nombreBase) -or
        ((Get-Item -LiteralPath $dir -Force).Attributes -band [IO.FileAttributes]::ReparsePoint)) {
        throw 'temporal inesperado'
    }
    Remove-Item -Recurse -Force -LiteralPath $dir
}
Write-Host "$script:casos casos, $script:fallos fallos"
if ($script:fallos -gt 0 -or $script:casos -eq 0) { exit 1 }
exit 0
