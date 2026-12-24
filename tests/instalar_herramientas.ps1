<#
Instala en build/herramientas (no toca el sistema ni el PATH) lo que usan los
perfiles full y nightly en Windows: llvm-mingw (ASan, UBSan y libFuzzer).
CMake, Ninja, GCC, Go y cppcheck se instalan aparte: ver docs/testing/TESTING_DEPENDENCIES.md
    pwsh tests/instalar_herramientas.ps1
#>
$ErrorActionPreference = 'Stop'
$version = '20261215'
$sha256 = '3a8a99a53ba23f48e8f9c41214e3170a97aeb1b0b7d9dd2eb4e2c514669a2797'
$nombre = "llvm-mingw-$version-ucrt-x86_64"
$destino = Join-Path $PSScriptRoot '..' 'build' 'herramientas'
New-Item -ItemType Directory -Force $destino | Out-Null

if (-not (Test-Path (Join-Path $destino 'llvm-mingw' 'bin' 'clang.exe'))) {
    $zip = Join-Path $destino "$nombre.zip"
    Invoke-WebRequest "https://github.com/mstorsjo/llvm-mingw/releases/download/$version/$nombre.zip" -OutFile $zip
    if ((Get-FileHash $zip -Algorithm SHA256).Hash -ne $sha256) {
        Remove-Item $zip
        throw 'La suma SHA-256 de llvm-mingw no coincide: no se instala.'
    }
    Expand-Archive $zip $destino
    Rename-Item (Join-Path $destino $nombre) 'llvm-mingw'
    Remove-Item $zip
}


go run -C (Join-Path $PSScriptRoot 'qa') . herramientas
