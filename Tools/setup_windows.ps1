# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#
# Installs the Windows build tools via winget. Run once before `uv run Tools/setup.py`:
#   powershell -ExecutionPolicy Bypass -File Tools\setup_windows.ps1
# Safe to re-run: installed packages are skipped.
$ErrorActionPreference = 'Stop'

if (-not (Get-Command winget -ErrorAction SilentlyContinue)) {
    Write-Error "winget is missing. Install 'App Installer' from the Microsoft Store and re-run."
}

# LLVM provides clang-format and the clang-cl that the windows-clang-* presets expect
# in C:/Program Files/LLVM.
$packages = @(
    'Git.Git',
    'Kitware.CMake',
    'Ninja-build.Ninja',
    'astral-sh.uv',
    'Ccache.Ccache',
    'LLVM.LLVM'
)

function Install-WingetPackage([string]$id, [string[]]$extraArgs = @()) {
    winget list --id $id --exact --accept-source-agreements | Out-Null
    if ($LASTEXITCODE -eq 0) {
        Write-Host "$id already installed"
        return
    }
    Write-Host "Installing $id..."
    winget install --id $id --exact --silent --accept-source-agreements --accept-package-agreements @extraArgs
    if ($LASTEXITCODE -ne 0) {
        Write-Error "winget failed to install $id (exit code $LASTEXITCODE)"
    }
}

foreach ($id in $packages) {
    Install-WingetPackage $id
}

# Tools/util.py only looks for the Community edition's vcvars64.bat (2022 or 18).
$vsEditions = @(
    'C:\Program Files\Microsoft Visual Studio\2022\Community',
    'C:\Program Files\Microsoft Visual Studio\18\Community'
)
$hasVs = $vsEditions | Where-Object { Test-Path "$_\VC\Auxiliary\Build\vcvars64.bat" }
if ($hasVs) {
    Write-Host "Visual Studio found: $($hasVs[0])"
} else {
    Install-WingetPackage 'Microsoft.VisualStudio.Community' @(
        '--override',
        '--wait --passive --add Microsoft.VisualStudio.Workload.NativeDesktop --includeRecommended'
    )
}

Write-Host "Done. Open a new terminal so PATH picks up the new tools, then: uv run Tools/setup.py"
