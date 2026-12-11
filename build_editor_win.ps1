# Packages the mesh editor as one self-contained Windows executable.
# The editor is a local HTTP app, so the exe serves itself and opens the browser.
[CmdletBinding()]
param(
    [string]$Python,
    [switch]$SkipInstall
)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$spec = Join-Path $root 'services/editor/editor_exe.spec'
$out = Join-Path $root 'build/win11-amd64'
$work = Join-Path $root '.artifacts/build/editor'

if (!$Python) {
    $Python = (Get-Command python -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1).Source
    if (!$Python) { throw 'Python 3 is required to build the editor; pass -Python <path>.' }
}

# PyInstaller reports progress on stderr, which PowerShell 5.1 turns into a
# terminating NativeCommandError under 'Stop'. Only exit codes should decide.
function Invoke-Python {
    $ErrorActionPreference = 'Continue'
    & $Python @args 2>&1 | ForEach-Object { Write-Host $_ }
    return $LASTEXITCODE
}

$probeCode = Invoke-Python -c 'import PyInstaller'
if ($probeCode -ne 0) {
    if ($SkipInstall) { throw 'Install PyInstaller (python -m pip install pyinstaller) or drop -SkipInstall.' }
    if ((Invoke-Python -m pip install --quiet pyinstaller) -ne 0) { throw 'Could not install PyInstaller.' }
}

$tool = Join-Path $out 'tools/plugin_tool.exe'
if (!(Test-Path $tool)) { throw "Build the game first: $tool is missing (needed to validate packs)." }

$code = Invoke-Python -m PyInstaller --noconfirm --clean --distpath (Join-Path $root '.artifacts/dist/editor') --workpath $work $spec
if ($code -ne 0) { throw 'PyInstaller failed.' }
$exe = Join-Path $root '.artifacts/dist/editor/CatsWok-Editor.exe'
Copy-Item $exe (Join-Path $out 'CatsWok-Editor.exe') -Force
Write-Host ('Wrote ' + (Join-Path $out 'CatsWok-Editor.exe'))
