#requires -Version 7.0
# Run in a VS 2022 x64 developer shell, or pass -DevShell.
# Prepare a clean Microsoft ONNX Runtime v1.24.4 checkout in build/ort-pair/ort.
# Optional: cache archives using the paths and SHA1s from cmake/deps.txt in mirror/.
[CmdletBinding()]
param(
    [ValidateSet('both', 'reduced', 'full')] [string] $Kind = 'both',
    [ValidateRange(1, 12)] [int] $Jobs = 2,
    [string] $PreparedDeps,
    [string] $DevShell,
    [switch] $ConfigureOnly
)

$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath("$PSScriptRoot/../../build/ort-pair")
$config = (Resolve-Path "$PSScriptRoot/required_operators.config").Path
if ($PreparedDeps) { $PreparedDeps = (Resolve-Path -LiteralPath $PreparedDeps).Path }
$work = "$root/cpu"
$logs = "$work/logs"
$commit = '2d924974ef147392ced8409d36bd6d2e7fcc8a74'
if ($DevShell) { & $DevShell -Arch amd64 -HostArch amd64 -SkipAutomaticLocation }
if ($env:VSCMD_ARG_TGT_ARCH -ne 'x64' -or $env:VCToolsVersion -ne '14.44.35207' -or
    $env:WindowsSDKVersion.TrimEnd('\') -ne '10.0.26100.0') {
    throw 'Use VS 2022 x64, MSVC 14.44.35207 and Windows SDK 10.0.26100.0.'
}
New-Item -ItemType Directory -Force $logs, "$work/tmp" | Out-Null
$oldTemp, $oldTmp, $oldBytecode, $oldLang = $env:TEMP, $env:TMP, $env:PYTHONDONTWRITEBYTECODE, $env:VSLANG
$oldArch = $env:PROCESSOR_ARCHITECTURE
$lock = $null
Push-Location "$root/ort"
try {
    $lock = [IO.File]::Open("$work/pair.lock", 'OpenOrCreate', 'ReadWrite', 'None')
    $env:TEMP = $env:TMP = "$work/tmp"
    $env:VSLANG = '1033'
    $env:PYTHONDONTWRITEBYTECODE = '1'
    if (!$IsWindows -or [Runtime.InteropServices.RuntimeInformation]::OSArchitecture -ne 'X64') {
        throw 'Windows x64 required'
    }
    # CPUInfo uses the host architecture during CMake configuration.
    $env:PROCESSOR_ARCHITECTURE = 'AMD64'
    if ((git rev-parse HEAD) -ne $commit -or (Get-Content VERSION_NUMBER -Raw).Trim() -ne '1.24.4') {
        throw "Expected ORT v1.24.4 ($commit) in $root/ort"
    }
    git diff --quiet HEAD --ignore-submodules=none
    if ($LASTEXITCODE) { throw 'Expected clean ORT sources' }
    if ((python -c "import platform,sys; print(platform.machine(),sys.maxsize.bit_length())") -ne 'AMD64 63') {
        throw 'Use x64 Python on Windows AMD64'
    }

    $run = Get-Date -Format 'yyyyMMdd-HHmmss'
    $report = "$logs/$run-pair.log"
    "PID=$PID ORT=$commit config SHA256=$((Get-FileHash $config).Hash)" | Set-Content $report
    git --version >> $report
    python --version >> $report
    cmake --version >> $report
    ninja --version >> $report
    "MSVC=$env:VCToolsVersion SDK=$env:WindowsSDKVersion" | Add-Content $report
    # CPU builds fetch ONNX from deps.txt. No test, fuzzing or emscripten submodules needed.
    # Parallelize with Ninja only. Do not multiply /MP workers per source file.
    $common = @('--config', 'Release', '--build_shared_lib', '--parallel', '1',
        '--cmake_generator', 'Ninja', '--skip_tests', '--skip_submodule_sync',
        '--cmake_deps_mirror_dir', "$root/mirror", '--cmake_extra_defines',
        'onnxruntime_BUILD_UNIT_TESTS=OFF', 'CMAKE_MSVC_DEBUG_INFORMATION_FORMAT=Embedded')
    # Reuse the already patched dependencies from an ORT 1.24.4 configure.
    # The two variants still have distinct CMake and object directories.
    if ($PreparedDeps) {
        foreach ($dep in 'abseil_cpp','date','eigen3','flatbuffers','gsl','microsoft_wil',
                         'mp11','nlohmann_json','onnx','protobuf','pytorch_cpuinfo','re2','safeint') {
            $source = (Resolve-Path -LiteralPath "$PreparedDeps/$dep-src").Path.Replace('\','/')
            $common += "FETCHCONTENT_SOURCE_DIR_$($dep.ToUpperInvariant())=$source"
        }
    }
    $common += '--targets', 'onnxruntime'
    $kinds = if ($Kind -eq 'both') { 'reduced', 'full' } else { $Kind }
    $failed = @()
    $ready = [ordered]@{}
    foreach ($variant in $kinds) {
        $out = "$work/$variant"
        $log = "$logs/$run-$variant-configure.log"
        $options = @('--build_dir', $out) + $common
        if ($variant -eq 'reduced') { $options += '--include_ops_by_config', $config }
        "$(Get-Date -Format o) $variant python tools/ci_build/build.py $options --update" | Add-Content $report
        python tools/ci_build/build.py @options --update *> $log
        if ($LASTEXITCODE -or (Select-String -LiteralPath $log -SimpleMatch 'cpuinfo_initialize() will always fail')) {
            $failed += $variant
            "$variant configure FAILED see $log" | Add-Content $report
            continue
        }
        $reduced = if ($variant -eq 'reduced') { 'ON' } else { 'OFF' }
        $cache = Get-Content "$out/Release/CMakeCache.txt"
        foreach ($entry in @("onnxruntime_REDUCED_OPS_BUILD:BOOL=$reduced",
                'onnxruntime_BUILD_SHARED_LIB:BOOL=ON', 'onnxruntime_MINIMAL_BUILD:BOOL=OFF',
                'onnxruntime_DISABLE_CONTRIB_OPS:BOOL=OFF', 'CMAKE_BUILD_TYPE:STRING=Release',
                'CMAKE_GENERATOR:INTERNAL=Ninja')) {
            if ($entry -notin $cache) { throw "$variant missing $entry" }
        }
        "$variant configured" | Add-Content $report
        if (!$ConfigureOnly) { $ready[$variant] = "$out/Release" }
    }
    foreach ($variant in $ready.Keys) {
        $log = "$logs/$run-$variant.log"
        $dir = $ready[$variant]
        "$(Get-Date -Format o) cmake --build $dir --target onnxruntime --parallel $Jobs" | Add-Content $report
        cmake --build $dir --target onnxruntime --parallel $Jobs *> $log
        $code = $LASTEXITCODE
        $dll = "$dir/onnxruntime.dll"
        if ($code -or !(Test-Path -LiteralPath $dll -PathType Leaf)) {
            $failed += $variant
            "$(Get-Date -Format o) $variant FAILED exit=$code see $log" | Add-Content $report
            continue
        }
        "$(Get-Date -Format o) $dll bytes=$((Get-Item $dll).Length) SHA256=$((Get-FileHash $dll).Hash)" |
            Add-Content $report
    }
    Get-Content $report
    if ($failed.Count) { throw "Failed builds: $failed. See $report" }
} finally {
    if ($lock) { $lock.Dispose() }
    Pop-Location
    $env:PROCESSOR_ARCHITECTURE = $oldArch
    $env:TEMP, $env:TMP, $env:PYTHONDONTWRITEBYTECODE, $env:VSLANG = $oldTemp, $oldTmp, $oldBytecode, $oldLang
}
