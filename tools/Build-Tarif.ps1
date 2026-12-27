$ErrorActionPreference='Stop'
Push-Location (Split-Path $PSScriptRoot -Parent)
try {
    cmake --build build/game --target catalog_export
    if ($LASTEXITCODE) { throw 'Katalog derlenemedi.' }
    & .\build\game\app\catalog_export.exe
    if ($LASTEXITCODE) { throw 'Eşya simgeleri alınamadı.' }
    & "$env:windir\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /target:winexe /optimize+ /codepage:65001 /resource:build\icons.png,icons /resource:build\items.tsv,items /out:Tarif.exe tools\Tarif.cs
    if ($LASTEXITCODE) { throw 'Tarif aracı derlenemedi.' }
    $test = Start-Process .\Tarif.exe -ArgumentList '--test' -WindowStyle Hidden -Wait -PassThru
    if ($test.ExitCode) { throw 'Tarif aracı testi geçemedi.' }
} finally { Pop-Location }
