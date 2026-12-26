$ErrorActionPreference = 'Stop'
$cc = (Resolve-Path .\build\cppcompiler.exe).Path
$dir = Join-Path (Resolve-Path build).Path ("native test " + [guid]::NewGuid())
New-Item -ItemType Directory -Path $dir | Out-Null
$oldPath = $env:Path
try {
    Copy-Item tests\hello.cpp,tests\invalid.cpp,tests\native.cpp $dir
    Push-Location $dir
    try {
        $env:Path = ''
        & $cc hello.cpp
        if ($LASTEXITCODE -ne 0) { throw 'Windows default compilation failed' }
        $answer = & .\hello.exe
        if ($LASTEXITCODE -ne 0 -or $answer -cne 'Answer: 42') { throw 'hello failed' }
        & $cc --target windows native.cpp -o 'test program.exe'
        if ($LASTEXITCODE -ne 0) { throw 'PE compilation failed' }
        $answer = & '.\test program.exe'
        if ($LASTEXITCODE -ne 23 -or $answer -cne '120 -7 A1') { throw 'native test failed' }
        & $cc --target linux hello.cpp -o hello.elf
        if ($LASTEXITCODE -ne 0) { throw 'ELF compilation failed' }
        $bytes = [IO.File]::ReadAllBytes((Resolve-Path hello.elf).Path)
        if (($bytes[0..3] -join ',') -ne '127,69,76,70') { throw 'invalid ELF' }
        & $cc invalid.cpp -o hello.exe
        if ($LASTEXITCODE -eq 0) { throw 'accepted invalid code' }
        if ((& .\hello.exe) -cne 'Answer: 42') { throw 'overwrote previous output' }
    } finally { Pop-Location }
} finally {
    $env:Path = $oldPath
    Remove-Item -LiteralPath $dir -Recurse -Force
}
Write-Host 'Windows native checks passed'
exit 0
