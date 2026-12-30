# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kordoff @ Cars Done
# Makes the one-file Windows installer out\myEVO4Apps-Installer-<version>.exe
#   pip install -r requirements.txt
#   python make_package.py
#   powershell -ExecutionPolicy Bypass -File build.ps1
param([string]$Python = 'python')
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$out = "$PSScriptRoot\out"
if (-not (Test-Path "$out\package\package.json")) { throw 'No package yet: run make_package.py first' }
$version = (Get-Content "$out\package\package.json" -Raw | ConvertFrom-Json).version -replace '[^\w.]+', '-'
$name = "myEVO4Apps-Installer-$version"
$licences = foreach ($file in "$root\LICENSE.md", "$root\NOTICE.md", "$PSScriptRoot\LICENSE-GPL-3.0.txt", "$PSScriptRoot\THIRD-PARTY-LICENSES-INSTALLER.txt",
    "$root\car-info\fonts\UbuntuSans-licence.txt") {
    if (-not (Test-Path $file)) { throw "Missing: $file" }
    '--add-data'; "$file;licences"
}
$ErrorActionPreference = 'Continue'     # PyInstaller writes its progress to stderr
& $Python -m PyInstaller --noconfirm --clean --onefile --windowed --name $name --icon "$PSScriptRoot\assets\installer.ico" `
    --add-data "$PSScriptRoot\assets;assets" --add-data "$out\package;package" @licences `
    --exclude-module PIL --distpath $out --workpath "$out\build" --specpath "$out\build" "$PSScriptRoot\app.py"
if ($LASTEXITCODE -ne 0) { throw 'PyInstaller failed' }
Get-FileHash "$out\$name.exe" | Format-List Path, Hash
