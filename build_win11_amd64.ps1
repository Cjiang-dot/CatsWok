[CmdletBinding()]
param(
    [string]$Compiler,
    [switch]$Share,
    [switch]$Test
)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$out = Join-Path $root 'build/win11-amd64'
$work = Join-Path $root ('.artifacts/build/win11-amd64/' + [Guid]::NewGuid())

# LLVM-MinGW distributions include a target-prefixed driver on all hosts.
$candidates = if ($Compiler) { @($Compiler) } else {
    @('x86_64-w64-mingw32-clang++', 'x86_64-w64-mingw32-g++', 'clang++', 'g++')
}
$driver = $null
foreach ($name in $candidates) {
    $cmd = Get-Command $name -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($cmd) {
        $target = & $cmd.Source -dumpmachine
        if ($LASTEXITCODE -eq 0 -and $target -match '^x86_64-.*(mingw32|windows-gnu)') {
            $driver = $cmd.Source
            break
        }
    }
}
if (!$driver) { throw 'Install a Windows x64 LLVM-MinGW or MinGW-w64 C++17 compiler on PATH, or supply -Compiler.' }
$testRunner = $null
if ($Test -and [Environment]::OSVersion.Platform -ne [PlatformID]::Win32NT) {
    $wine = Get-Command wine64, wine -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if (!$wine) { throw 'Install Wine to run Windows tests on this host, or run -Test on Windows.' }
    $testRunner = $wine.Source
}
function Compile([string[]]$Arguments) {
    & $driver @Arguments
    if ($LASTEXITCODE -ne 0) { throw "C++ build failed ($LASTEXITCODE)." }
}

New-Item -ItemType Directory -Force -Path $out, $work | Out-Null
try {
    $flags = @('-std=c++17', '-O2', '-I', (Join-Path $root 'src'))
    $libs = @('-static', '-lgdiplus', '-lgdi32', '-lshell32', '-lole32', '-luuid')
    $objects = foreach ($unit in @('save', 'save_location', 'session')) {
        $obj = Join-Path $work "$unit.o"
        Compile ($flags + @('-c', (Join-Path $root "src/core/$unit.cpp"), '-o', $obj))
        $obj
    }
    $gm = [int](!$Share)
    $file = if ($Share) { 'CatsWok-share.exe' } else { 'CatsWok.exe' }
    $binary = Join-Path $work $file
    Compile ($flags + @('-municode', '-mwindows', "-DCATKITCHEN_ENABLE_GM=$gm", (Join-Path $root 'src/platform/windows/main.cpp')) + $objects + $libs + @('-o', $binary))
    if ($Test) {
        $cases = @(Get-ChildItem (Join-Path $root 'test/*.cpp')) + @(Get-ChildItem (Join-Path $root 'test/windows/*.cpp'))
        Push-Location -LiteralPath $work
        $oldTemp, $oldTmp = $env:TEMP, $env:TMP
        try {
            $env:TEMP = if ($testRunner) { '.' } else { $work }
            $env:TMP = $env:TEMP
            foreach ($case in $cases) {
                $exe = Join-Path $work ($case.BaseName + '.exe')
                $gm = [int]($case.BaseName -ne 'share')
                Compile ($flags + @('-DUNICODE', "-DCATKITCHEN_ENABLE_GM=$gm", $case.FullName) + $objects + $libs + @('-o', $exe))
                if ($testRunner) { & $testRunner $exe '.' } else { & $exe '.' }
                if ($LASTEXITCODE -ne 0) { throw "$($case.BaseName) failed ($LASTEXITCODE)." }
            }
        } finally {
            $env:TEMP, $env:TMP = $oldTemp, $oldTmp
            Pop-Location
        }
    }
    Move-Item -Force -LiteralPath $binary -Destination (Join-Path $out $file)
    Write-Output (Join-Path $out $file)
} finally {
    Remove-Item -Recurse -Force -LiteralPath $work
}
