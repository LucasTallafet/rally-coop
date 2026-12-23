<#
.SYNOPSIS
Congela una prueba jugable a partir del último Release verificado de la copia principal.

.DESCRIPTION
Desde la raíz, powershell -NoProfile -ExecutionPolicy Bypass -File tools/ci/congelar.ps1 lote-11 -Lote 11
Crea pruebas\<nombre>\ con rally.exe, data\, los archivos de prueba disponibles y manifiesto.txt.
No compila, no ejecuta el juego y no escribe en Git. La carpeta se publica de una sola vez.
Sale con 0 si se publica y con 1 si falta alguna garantía.
#>
param(
    [Parameter(Mandatory = $true, Position = 0)][string]$Nombre,
    [ValidateRange(1, 999999)][int]$Lote,
    [string]$Repositorio = ''
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version 3.0
if (-not $Repositorio) { $Repositorio = Join-Path $PSScriptRoot '..\..' }

function Leer-Git {
    $salida = & git --no-optional-locks -C $script:raiz @args
    if ($LASTEXITCODE -ne 0) { throw "falló git $($args -join ' ')" }
    $salida
}

function Comprobar-Limpia([string]$excluir = '') {
    $opciones = @('status', '--porcelain=v1', '--untracked-files=all', '--ignore-submodules=none', '--', '.')
    if ($excluir) { $opciones += ":(exclude,top,literal)pruebas/$excluir" }
    $cambios = @(Leer-Git @opciones)
    if ($cambios.Count -gt 0) { throw "copia principal con cambios ($($cambios[0]))" }
}

# Comprueba también cada ancestro, incluso si un archivo opcional no existe.
function Ruta-Segura([string]$relativa) {
    $ruta = $script:raiz
    foreach ($parte in ($relativa -split '[\\/]')) {
        if (-not $parte -or $parte -in @('.', '..')) { throw 'ruta no válida' }
        $ruta = Join-Path $ruta $parte
        if (Test-Path -LiteralPath $ruta) {
            $info = Get-Item -Force -LiteralPath $ruta
            if ($info.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "enlace no permitido en $ruta" }
        }
    }
    $ruta
}

function Hash-Archivo([string]$ruta) {
    # Get-FileHash de algunas versiones de PowerShell 5 no trata bien un archivo vacío.
    $entrada = [IO.File]::OpenRead($ruta)
    $sha = [Security.Cryptography.SHA256]::Create()
    try { [BitConverter]::ToString($sha.ComputeHash($entrada)).Replace('-', '').ToLowerInvariant() }
    finally { $sha.Dispose(); $entrada.Dispose() }
}

# Los tests negativos también imprimen otros hashes. Solo se admiten las salidas
# de los casos de referencia y exactamente un valor distinto por magnitud.
function Leer-Huella($casos, [string]$caso, [string]$patron, [string]$clave) {
    $valores = @(
        foreach ($t in $casos) {
            if ($t.GetAttribute('name') -notmatch $caso) { continue }
            foreach ($salida in $t.SelectNodes('system-out')) {
                foreach ($m in [regex]::Matches($salida.InnerText, $patron)) {
                    $m.Groups[1].Value.ToLowerInvariant()
                }
            }
        }
    )
    $unicos = @($valores | Sort-Object -Unique)
    if ($unicos.Count -ne 1) { throw "hash ausente o contradictorio de $clave" }
    $unicos[0]
}

function Leer-Pruebas([string]$ruta) {
    $xml = New-Object Xml.XmlDocument
    $xml.XmlResolver = $null
    $opciones = New-Object Xml.XmlReaderSettings
    $opciones.DtdProcessing = [Xml.DtdProcessing]::Prohibit
    $lector = [Xml.XmlReader]::Create($ruta, $opciones)
    try { $xml.Load($lector) } finally { $lector.Dispose() }
    $suite = $xml.DocumentElement
    $casos = @($suite.SelectNodes('testcase'))
    if ($suite.get_Name() -ne 'testsuite' -or $casos.Count -lt 1 -or
        $suite.GetAttribute('tests') -ne [string]$casos.Count) { throw 'JUnit incompleto' }
    foreach ($clave in @('failures', 'errors', 'disabled', 'skipped')) {
        if ($suite.HasAttribute($clave) -and $suite.GetAttribute($clave) -ne '0') { throw "JUnit con $clave" }
    }
    foreach ($t in $casos) {
        if ($t.GetAttribute('status') -ne 'run' -or $t.SelectSingleNode('failure|error|skipped')) {
            throw 'JUnit con pruebas fallidas u omitidas'
        }
    }
    $hex = '(0x[0-9a-fA-F]{16})(?![0-9a-zA-Z])'
    $huella = Leer-Huella $casos '^sim_world:' ("(?m)^RALLY_SUMMARY huella=" + $hex) 'huella'
    $telemetria = Leer-Huella $casos '^telemetry:' ("(?m)^RALLY_SUMMARY telemetria=" + $hex) 'telemetría'
    $suelo = Leer-Huella $casos '^replay\.info_stage_v8$' ("(?m)^\s*hash del suelo:\s*" + $hex) 'suelo'
    "pruebas=$($casos.Count)"
    "huella=$huella"
    "telemetria=$telemetria"
    "suelo=$suelo"
    'origen_suelo=replay.info_stage_v8'
}

function Copiar-Fichero([string]$origen, [string]$relativa) {
    $destino = Join-Path $script:temporal $relativa
    [IO.Directory]::CreateDirectory((Split-Path -Parent $destino)) | Out-Null
    $hash = Hash-Archivo $origen
    [IO.File]::Copy($origen, $destino, $false)
    if ((Hash-Archivo $destino) -ne $hash -or (Hash-Archivo $origen) -ne $hash) {
        throw "cambió durante la copia $relativa"
    }
    $script:ficheros.Add([pscustomobject]@{ Origen = $origen; Relativa = $relativa.Replace('\','/'); Hash = $hash })
}

function Copiar-Arbol([string]$relativa) {
    $origen = Ruta-Segura $relativa
    if (-not [IO.Directory]::Exists($origen)) { throw "falta la carpeta $relativa" }
    [IO.Directory]::CreateDirectory((Join-Path $script:temporal $relativa)) | Out-Null
    foreach ($item in (Get-ChildItem -LiteralPath $origen -Force | Sort-Object Name)) {
        if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "enlace en $relativa" }
        $ruta = Join-Path $relativa $item.Name
        if ($item.PSIsContainer) { Copiar-Arbol $ruta }
        else { Copiar-Fichero $item.FullName $ruta }
    }
}

$temporal = ''
$propia = $false
try {
    if ($Nombre -notmatch '\A[\p{L}\p{N}_-][\p{L}\p{N}_. -]{0,78}\z' -or
        $Nombre -match '[. ]\z|^(?:con|nul|prn|aux|com[0-9¹²³]|lpt[0-9¹²³]) *(?:\.|$)') {
        throw 'nombre de prueba no válido'
    }
    if (-not $Lote) {
        if ($Nombre -notmatch '^lote-(\d{1,6})(?:$|[-_ ])' -or [int]$Matches[1] -lt 1) {
            throw 'indica -Lote N o usa el nombre lote-N'
        }
        $Lote = [int]$Matches[1]
    }
    foreach ($var in @('GIT_DIR','GIT_WORK_TREE','GIT_INDEX_FILE','GIT_COMMON_DIR','GIT_OBJECT_DIRECTORY')) {
        if (Test-Path -LiteralPath "Env:$var") { throw "entorno heredado $var" }
    }
    $script:raiz = (Resolve-Path -LiteralPath $Repositorio).Path
    $gitDir = Ruta-Segura '.git'
    if (-not [IO.Directory]::Exists($gitDir) -or
        (Leer-Git rev-parse --is-bare-repository) -ne 'false' -or
        (Leer-Git rev-parse --show-toplevel).Replace('/','\') -ne $raiz) {
        throw 'se requiere la copia principal de trabajo'
    }
    $pruebas = Ruta-Segura 'pruebas'
    $final = Join-Path $pruebas $Nombre
    if (Test-Path -LiteralPath $final) { throw 'ya existe la carpeta de destino' }
    $commit = Leer-Git rev-parse --verify HEAD
    $rama = Leer-Git symbolic-ref --quiet --short HEAD
    Comprobar-Limpia
    $fechaCommit = [DateTimeOffset]::FromUnixTimeSeconds([long](Leer-Git show -s --format=%ct HEAD))
    $exe = Ruta-Segura 'build\windows-release\src\Release\rally.exe'
    $junit = Ruta-Segura 'build\windows-release\comprobar-ctest.xml'
    if (-not [IO.File]::Exists($exe) -or (Get-Item -LiteralPath $exe).Length -eq 0) { throw 'falta rally.exe de Release' }
    $fechaExe = [IO.File]::GetLastWriteTimeUtc($exe)
    if ($fechaExe -lt $fechaCommit.UtcDateTime) { throw 'rally.exe es anterior al último commit' }
    if (-not [IO.File]::Exists($junit) -or [IO.File]::GetLastWriteTimeUtc($junit) -lt $fechaExe) {
        throw 'falta el JUnit de Release o es anterior al ejecutable'
    }
    $xmlHash = Hash-Archivo $junit
    $resumen = @(Leer-Pruebas $junit)
    $carpeta = "mensajes\lote-$Lote"
    $perfiles = Ruta-Segura "$carpeta\perfiles"
    $prueba = Ruta-Segura "$carpeta\prueba.md"
    $borrador = '.preparando-' + [Guid]::NewGuid().ToString('N')
    $temporal = Join-Path $pruebas $borrador
    [IO.Directory]::CreateDirectory($pruebas) | Out-Null
    New-Item -ItemType Directory -Path $temporal | Out-Null
    $propia = $true
    $script:ficheros = New-Object 'System.Collections.Generic.List[object]'
    Copiar-Fichero $exe 'rally.exe'
    Copiar-Arbol 'data'
    if ($ficheros.Count -le 1) { throw 'data no contiene archivos' }
    if (Test-Path -LiteralPath $perfiles) { Copiar-Arbol "$carpeta\perfiles" }
    if (Test-Path -LiteralPath $prueba) { Copiar-Fichero $prueba "$carpeta\prueba.md" }
    $lineas = @("nombre=$Nombre", "lote=$Lote", "fecha=$([DateTimeOffset]::Now.ToString('o'))",
        "commit=$commit", "rama=$rama", "sha256_junit=$xmlHash") + $resumen + @('', '[sha256]')
    foreach ($f in ($ficheros | Sort-Object Relativa)) {
        if ((Hash-Archivo $f.Origen) -ne $f.Hash) { throw "cambió el origen $($f.Relativa)" }
        $lineas += "$($f.Hash)  $($f.Relativa)"
    }
    [IO.File]::WriteAllLines((Join-Path $temporal 'manifiesto.txt'), [string[]]$lineas, (New-Object Text.UTF8Encoding $false))
    Comprobar-Limpia $borrador
    if ((Leer-Git rev-parse --verify HEAD) -ne $commit -or (Leer-Git symbolic-ref --quiet --short HEAD) -cne $rama -or
        (Hash-Archivo $junit) -ne $xmlHash -or [IO.File]::GetLastWriteTimeUtc($exe) -ne $fechaExe) {
        throw 'cambiaron la rama, el commit o el Release durante la copia'
    }
    # Move de Directory no reemplaza ni anida el resultado si otra sesión ganó la carrera.
    if ((Ruta-Segura "pruebas\$borrador") -ne $temporal -or (Split-Path -Parent $final) -ne $pruebas) {
        throw 'destino inesperado'
    }
    [IO.Directory]::Move($temporal, $final)
    $propia = $false
    Write-Host "congelar: $($ficheros.Count) archivos verificados en $final"
} catch {
    Write-Host "congelar: $($_.Exception.Message)"
    exit 1
} finally {
    if ($propia -and [IO.Directory]::Exists($temporal)) {
        $ruta = (Resolve-Path -LiteralPath $temporal).Path
        if ($ruta -eq (Join-Path $pruebas $borrador) -and (Ruta-Segura "pruebas\$borrador") -eq $ruta) {
            Remove-Item -LiteralPath $ruta -Recurse -Force
        }
    }
}
exit 0
