[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidateRange(1,2147483647)][int]$RootPid,
    [ValidateRange(0,86400)][int]$WarmupSeconds = 60,
    [ValidateRange(1,86400)][int]$DurationSeconds = 600,
    [ValidateRange(1,100)][int]$Rounds = 3,
    [ValidateRange(1,3600)][int]$IntervalSeconds = 1,
    [string]$OutputPath = "vision-resources-$(Get-Date -Format yyyyMMdd-HHmmss).json"
)
$ErrorActionPreference = 'Stop'
if ($IntervalSeconds -gt $DurationSeconds) { throw 'Interval exceeds duration.' }
if (Test-Path -LiteralPath $OutputPath) { throw 'Choose a new output path.' }

function Read-Counters($Class, $Fields, $Filter) {
    $options = @{ ClassName = $Class; Property = $Fields; ErrorAction = 'Stop' }
    if ($Filter) { $options.Filter = $Filter }
    try { Get-CimInstance @options } catch { return }
}

function Get-RootBirth {
    $root = Read-Counters Win32_Process CreationDate "ProcessId=$RootPid AND Name='PawCloser.exe'"
    if (!$root.CreationDate) { throw 'Cannot verify PawCloser.exe at the specified PID.' }
    $root.CreationDate
}

function Get-TreeSample {
    $rows = @(Read-Counters Win32_Process ProcessId,ParentProcessId,CreationDate,KernelModeTime,UserModeTime)
    $tree = @{}
    foreach ($p in $rows) {
        if ($p.ProcessId -eq $RootPid -and $p.CreationDate -eq $birth) {
            $tree["$RootPid"] = $p
        }
    }
    if (!$tree.Count) { throw 'Root exited, changed identity or process snapshot failed.' }
    do {
        $before = $tree.Count
        foreach ($p in $rows) {
            $parent = $tree[[string]$p.ParentProcessId]
            if ($parent -and $p.CreationDate -ge $parent.CreationDate) {
                $tree[[string]$p.ProcessId] = $p
            }
        }
    } while ($tree.Count -gt $before)

    $time = $clock.Elapsed.TotalSeconds
    $cpu = 0.0
    $keys = foreach ($p in $tree.Values) {
        if ($null -eq $p.KernelModeTime -or $null -eq $p.UserModeTime) { $cpu = $null }
        if ($null -ne $cpu) { $cpu += [double]$p.KernelModeTime + [double]$p.UserModeTime }
        "$($p.ProcessId)-$($p.CreationDate.Ticks)"
    }

    $filter = ($tree.Keys | ForEach-Object { "IDProcess=$_" }) -join ' OR '
    $memory = @{}
    foreach ($m in (Read-Counters Win32_PerfRawData_PerfProc_Process IDProcess,WorkingSetPrivate $filter)) {
        if ($null -ne $m.WorkingSetPrivate) { $memory[[string]$m.IDProcess] = $m.WorkingSetPrivate }
    }
    $bytes = if ($memory.Count -eq $tree.Count) { ($memory.Values | Measure-Object -Sum).Sum }

    $gpu = @{}
    $filter = ($tree.Keys | ForEach-Object { "Name LIKE 'pid_$($_)_%'" }) -join ' OR '
    foreach ($g in (Read-Counters Win32_PerfFormattedData_GPUPerformanceCounters_GPUEngine Name,UtilizationPercentage $filter)) {
        if ($g.Name -match '^pid_(\d+)_(luid_0x[\da-f]+_0x[\da-f]+_phys_\d+_eng_\d+_engtype_[\w -]+)$' -and $tree.ContainsKey($Matches[1])) {
            $engine = $Matches[2]
            if ($null -eq $g.UtilizationPercentage) { $gpu = @{}; break }
            $gpu[$engine] += [double]$g.UtilizationPercentage
        }
    }
    # Reject counters attributed to a recycled PID between provider calls.
    $filter = ($tree.Keys | ForEach-Object { "ProcessId=$_" }) -join ' OR '
    $verified = 0
    foreach ($p in (Read-Counters Win32_Process ProcessId,CreationDate $filter)) {
        if ($tree[[string]$p.ProcessId].CreationDate -eq $p.CreationDate) { $verified++ }
    }
    if ($verified -ne $tree.Count) { $bytes = $null; $gpu = @{} }
    if ((Get-RootBirth) -ne $birth) { throw 'Root PID reused.' }
    [pscustomobject]@{
        Time = $time; Identity = ($keys | Sort-Object) -join ','
        Count = $tree.Count; CpuTicks = $cpu; Bytes = $bytes
        Engines = if ($gpu.Count) { $gpu }
    }
}

function Get-Summary($Values) {
    $stats = $Values | Where-Object { $null -ne $_ } | Measure-Object -Average -Maximum
    @{ valid = $stats.Count; mean = $stats.Average; peak = $stats.Maximum }
}

$birth = Get-RootBirth
$system = Read-Counters Win32_ComputerSystem NumberOfLogicalProcessors,TotalPhysicalMemory
$logical = $system.NumberOfLogicalProcessors
$hardware = @{
    processors = @((Read-Counters Win32_Processor Name).Name)
    logicalProcessors = $logical
    ramBytes = $system.TotalPhysicalMemory
    os = (Read-Counters Win32_OperatingSystem Caption,Version,BuildNumber | Select-Object Caption,Version,BuildNumber)
    adapters = @(Read-Counters Win32_VideoController Name,DriverVersion,CurrentHorizontalResolution,CurrentVerticalResolution,CurrentRefreshRate |
        Select-Object Name,DriverVersion,CurrentHorizontalResolution,CurrentVerticalResolution,CurrentRefreshRate)
}
$results = for ($round = 1; $round -le $Rounds; $round++) {
    Write-Host "Round $round/$Rounds warmup: $WarmupSeconds s"
    Start-Sleep -Seconds $WarmupSeconds
    $clock = [Diagnostics.Stopwatch]::StartNew()
    $previous = Get-TreeSample
    $start = $previous.Time
    $utc = [datetime]::UtcNow.AddSeconds($start - $clock.Elapsed.TotalSeconds).ToString('o')
    Write-Host "Round $round START $utc"
    $ticks = 0.0
    $covered = 0.0
    $samples = do {
        $elapsed = $clock.Elapsed.TotalSeconds - $start
        $next = [math]::Min([double]$DurationSeconds, ([math]::Floor($elapsed / $IntervalSeconds) + 1) * $IntervalSeconds)
        if ($next -gt $elapsed) { Start-Sleep -Milliseconds ([math]::Ceiling(1000 * ($next - $elapsed))) }
        $current = Get-TreeSample
        $dt = $current.Time - $previous.Time
        $percent = if ($logical -gt 0 -and $dt -gt 0 -and $previous.Identity -eq $current.Identity -and
            $null -ne $previous.CpuTicks -and $null -ne $current.CpuTicks -and $current.CpuTicks -ge $previous.CpuTicks) {
            $delta = $current.CpuTicks - $previous.CpuTicks
            $ticks += $delta
            $covered += $dt
            $delta / 1e5 / $dt / $logical
        }
        [pscustomobject]@{
            seconds = $current.Time - $start; processes = $current.Count
            cpuPercent = $percent; privateBytesResident = $current.Bytes; gpuPercent = $current.Engines
        }
        $previous = $current
    } while ($current.Time - $start -lt $DurationSeconds)
    Write-Host "Round $round STOP"
    $samples = @($samples)
    $engines = @{}
    foreach ($sample in $samples) {
        foreach ($key in $sample.gpuPercent.Keys) {
            if (!$engines.ContainsKey($key)) { $engines[$key] = [Collections.Generic.List[double]]::new() }
            $engines[$key].Add($sample.gpuPercent[$key])
        }
    }
    foreach ($key in @($engines.Keys)) { $engines[$key] = Get-Summary $engines[$key] }
    @{
        round = $round; startUtc = $utc; elapsedSeconds = $current.Time - $start
        cpuValidSeconds = $covered
        cpuMeanPercent = $(if ($covered) { $ticks / 1e5 / $covered / $logical })
        privateBytesResident = Get-Summary $samples.privateBytesResident
        gpuPercent = $(if ($engines.Count) { $engines })
        samples = $samples
    }
}
@{
    hardware = $hardware; warmupSeconds = $WarmupSeconds; durationSeconds = $DurationSeconds
    intervalSeconds = $IntervalSeconds; rounds = @($results)
} | ConvertTo-Json -Depth 10 | Out-File -LiteralPath $OutputPath -Encoding utf8 -NoClobber
