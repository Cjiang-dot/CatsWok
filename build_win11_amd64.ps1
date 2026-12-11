[CmdletBinding(DefaultParameterSetName='Edition')]
param(
    [string]$Compiler,
    [Parameter(ParameterSetName='Edition')][ValidateSet('Both','Share','Debug')][string]$Edition = 'Both',
    [Parameter(ParameterSetName='Share')][switch]$Share,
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
$resourceCompiler = @(
    (Join-Path (Split-Path $driver) 'x86_64-w64-mingw32-windres'),
    (Join-Path (Split-Path $driver) 'windres'),
    'x86_64-w64-mingw32-windres', 'windres'
) | ForEach-Object { Get-Command $_ -CommandType Application -ErrorAction SilentlyContinue } | Select-Object -First 1
if (!$resourceCompiler) { throw 'Install the Windows resource compiler (windres) for the selected toolchain.' }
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
    $source = Join-Path $root 'src/core/compile_strings.cpp'
    $generated = Join-Path $work 'generated'
    if ([Environment]::OSVersion.Platform -eq [PlatformID]::Win32NT) {
        $generator = Join-Path $work 'compile_strings.exe'
        Compile @('-std=c++17', '-static', '-municode', $source, '-o', $generator)
    } else {
        $generator = Join-Path $work 'compile_strings'
        & c++ -std=c++17 $source -o $generator
        if ($LASTEXITCODE -ne 0) { throw 'Could not build the host catalog compiler.' }
    }
    & $generator (Join-Path $root 'strings') $generated (Join-Path $root 'arts/fonts/SourceHanSansCN-Regular.otf') (Join-Path $root 'licenses/SourceHanSans-OFL.txt')
    if ($LASTEXITCODE -ne 0) { throw 'Could not compile the language catalogs and embedded assets.' }
    $flags = @('-std=c++17', '-O2', '-I', (Join-Path $root 'src'), '-I', $generated)
    $libs = @('-static', '-lgdiplus', '-lgdi32', '-lshell32', '-lole32', '-luuid', '-lws2_32', '-ladvapi32')
    $objects = foreach ($unit in @('core/content_registry', 'core/plugin_loader', 'core/game', 'core/i18n', 'core/save', 'core/save_location', 'core/session', 'core/obs_stream', 'platform/windows/save_file')) {
        $obj = Join-Path $work ([IO.Path]::GetFileName($unit) + '.o')
        Compile ($flags + @('-c', (Join-Path $root "src/$unit.cpp"), '-o', $obj))
        $obj
    }
    $tools = Join-Path $out 'tools'
    New-Item -ItemType Directory -Force -Path $tools | Out-Null
    $tool = Join-Path $tools 'plugin_tool.exe'
    $toolSource = Join-Path $root 'src/core/plugin_tool.cpp'
    Compile ($flags + @('-municode', $toolSource) + $objects + $libs + @('-o', $tool))
    if ([Environment]::OSVersion.Platform -ne [PlatformID]::Win32NT) {
        $tool = Join-Path $work 'plugin_tool'
        $hostSources = @('core/content_registry', 'core/plugin_loader', 'core/i18n', 'platform/posix/save_file') |
            ForEach-Object { Join-Path $root "src/$_.cpp" }
        & c++ @flags $toolSource @hostSources -o $tool
        if ($LASTEXITCODE -ne 0) { throw 'Could not build the host plugin packer.' }
    }
    $packs = @(Get-ChildItem (Join-Path $root 'arts/plugins/*.catplugins'))
    foreach ($pack in $packs) {
        & $tool pack $pack.FullName (Join-Path $work $pack.Name)
        if ($LASTEXITCODE -ne 0) { throw "Plugin packaging failed for $($pack.Name)." }
    }
    $fontObject = Join-Path $work 'embedded_fonts.o'
    Compile ($flags + @('-c', (Join-Path $generated 'catswok_fonts.cpp'), '-o', $fontObject))
    $objects = @($objects) + $fontObject
    $iconObject = Join-Path $work 'app_icon.o'
    & $resourceCompiler.Source -O coff -I (Join-Path $root 'arts') (Join-Path $root 'src/platform/windows/app_icon.rc') $iconObject
    if ($LASTEXITCODE -ne 0) { throw 'Could not embed the application icon.' }
    if ($Share) { $Edition = 'Share' }
    $editions = if ($Edition -eq 'Both') { 'Share', 'Debug' } else { @($Edition) }
    $products = foreach ($mode in $editions) {
        $debugTools = [int]($mode -eq 'Debug')
        $file = if ($debugTools) { 'CatsWok-DEBUG.exe' } else { 'CatsWok.exe' }
        Compile ($flags + @('-municode', '-mwindows', "-DCATSWOK_DEBUG_TOOLS=$debugTools", (Join-Path $root 'src/platform/windows/main.cpp')) + $objects + $iconObject + $libs + @('-o', (Join-Path $work $file)))
        $file
    }
    if ($Test) {
        $cases = @(Get-ChildItem (Join-Path $root 'test/*.cpp')) + @(Get-ChildItem (Join-Path $root 'test/windows/*.cpp'))
        Push-Location -LiteralPath $work
        $oldTemp, $oldTmp = $env:TEMP, $env:TMP
        try {
            $env:TEMP = if ($testRunner) { '.' } else { $work }
            $env:TMP = $env:TEMP
            foreach ($case in $cases) {
                $modes = if ($case.BaseName -eq 'player_tools') { 0, 1 } else { @([int]($case.BaseName -ne 'share')) }
                foreach ($debugTools in $modes) {
                    $fixture = Join-Path $work ($case.BaseName + '-' + $debugTools)
                    New-Item -ItemType Directory -Path $fixture | Out-Null
                    $exe = Join-Path $work ($case.BaseName + '.exe')
                    Compile ($flags + @('-DUNICODE', "-DCATSWOK_DEBUG_TOOLS=$debugTools", $case.FullName) + $objects + $libs + @('-o', $exe))
                    if ($testRunner) { & $testRunner $exe ([IO.Path]::GetFileName($fixture)) } else { & $exe ([IO.Path]::GetFileName($fixture)) }
                    if ($LASTEXITCODE -ne 0) { throw "$($case.BaseName) failed ($LASTEXITCODE)." }
                }
            }
        } finally {
            $env:TEMP, $env:TMP = $oldTemp, $oldTmp
            Pop-Location
        }
    }
    foreach ($pack in $packs) {
        Copy-Item -LiteralPath (Join-Path $work $pack.Name) -Destination $out
    }
    $notices = Join-Path $out 'licenses'
    New-Item -ItemType Directory -Force -Path $notices | Out-Null
    Copy-Item -LiteralPath (Join-Path $root 'licenses/SourceHanSans-OFL.txt') -Destination $notices
    foreach ($file in $products) {
        Move-Item -Force -LiteralPath (Join-Path $work $file) -Destination (Join-Path $out $file)
        Write-Output (Join-Path $out $file)
    }
} finally {
    Remove-Item -Recurse -Force -LiteralPath $work
}
