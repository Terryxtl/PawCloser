# Installs, upgrades and removes PawCloser for the current user, in a new
# temporary folder. Shows the cat for a few seconds.
#   pwsh -File tests/installer.ps1 build/PawCloser-Setup-0.1.0.exe build/PawCloser.exe build/vision-pack
# Leave out the last path for an installer without hand gestures. The gesture
# check uses a blank image, never the camera.
param([Parameter(Mandatory)][string]$Setup,[Parameter(Mandatory)][string]$App,[string]$Pack)
$ErrorActionPreference='Stop'
$Setup=(Resolve-Path $Setup).Path; $App=(Resolve-Path $App).Path
if($Pack) {$Pack=(Resolve-Path $Pack).Path}
$windows='HKCU:\Software\Microsoft\Windows\CurrentVersion'
$entry="$windows\Uninstall\PawCloser"
$link=Join-Path ([Environment]::GetFolderPath('Programs')) 'PawCloser.lnk'
$settings=Join-Path $env:LOCALAPPDATA 'PawCloser\settings.toml'
function Get-Startup {(Get-ItemProperty "$windows\Run").PSObject.Properties['PawCloser']?.Value}
function Get-Print($path) {(Test-Path $path) ? (Get-FileHash $path).Hash : 'none'}
if((Test-Path $entry) -or (Test-Path $link) -or (Get-Startup)) {throw 'PawCloser is already installed or set to start with Windows. Nothing was changed.'}
$count=0
function Assert-That($ok,$what) {if(-not $ok) {throw "FAILED: $what"}; $script:count++; "ok  $what"}
# Without quotes, as NSIS wants. The folder name has a space on purpose.
function Invoke-Setup($dir) {(Start-Process $Setup "/S /D=$dir" -Wait -PassThru).ExitCode}
function Invoke-Removal($dir) {(Start-Process "$dir\Uninstall.exe" "/S _?=$dir" -Wait -PassThru).ExitCode}
function Start-Cat($path) {
    $p=Start-Process $path -PassThru
    Start-Sleep 3
    if($p.HasExited) {throw "FAILED: $path did not stay open"}
    $script:started+=$p; $p
}
$base=Join-Path ([IO.Path]::GetTempPath()) "PawCloser test $PID"
$dir="$base\app"; $started=@(); $before=Get-Print $settings
New-Item -ItemType Directory "$dir\vision","$base\other" | Out-Null
Set-Content "$dir\vision\mine.txt" 'keep'
Copy-Item $App "$base\other\PawCloser.exe"
try {
    Assert-That ((Invoke-Setup $dir) -eq 0) 'silent install'
    Assert-That ((Get-Print "$dir\PawCloser.exe") -eq (Get-Print $App)) 'installed the tested program'
    $panel=Join-Path (Split-Path $App) 'PawCloserPanel.exe'
    Assert-That ((Test-Path $panel) -and (Get-Print "$dir\PawCloserPanel.exe") -eq (Get-Print $panel)) 'installed the settings window'
    if($Pack) {
        $files=Get-ChildItem $Pack -File
        Assert-That ($files.Count -eq 11 -and -not ($files | Where-Object {(Get-Print "$dir\vision\$($_.Name)") -ne (Get-Print $_.FullName)})) 'installed the gesture files'
        & "$dir\vision\vision_worker.exe" --check --pair | Out-Null
        Assert-That ($LASTEXITCODE -eq 0) 'gesture recognition starts'
    }
    $e=Get-ItemProperty $entry
    Assert-That ($e.InstallLocation -eq $dir -and $e.UninstallString -eq "`"$dir\Uninstall.exe`"" -and $e.EstimatedSize -gt 1000) 'listed in Installed apps'
    $shortcut=(New-Object -ComObject WScript.Shell).CreateShortcut($link)
    Assert-That ($shortcut.TargetPath -eq "$dir\PawCloser.exe") 'Start menu shortcut'
    Assert-That ($shortcut.IconLocation -eq "$dir\PawCloser.ico,0" -and (Test-Path "$dir\PawCloser.ico")) 'Start menu icon'

    $cat=Start-Cat "$dir\PawCloser.exe"; $other=Start-Cat "$base\other\PawCloser.exe"
    Assert-That ((Start-Process $Setup '/S' -Wait -PassThru).ExitCode -eq 0) 'upgrade while running'
    Assert-That ($cat.WaitForExit(2000) -and $cat.ExitCode -eq 0) 'the installed copy closed cleanly'
    Assert-That (-not $other.HasExited) 'another copy kept running'
    Assert-That ((Get-ItemProperty $entry).InstallLocation -eq $dir -and (Test-Path "$dir\PawCloser.exe")) 'upgrade kept the folder'

    Set-ItemProperty "$windows\Run" PawCloser "`"$dir\PawCloser.exe`""
    $cat=Start-Cat "$dir\PawCloser.exe"
    Assert-That ((Invoke-Removal $dir) -eq 0) 'silent removal while running'
    Assert-That ($cat.WaitForExit(2000)) 'the removed copy closed'
    Assert-That (-not (Test-Path "$dir\PawCloser*.exe") -and -not (Test-Path "$dir\PawCloser.ico") -and -not (Test-Path $link) -and -not (Test-Path $entry)) 'program, shortcut and entry removed'
    Assert-That (-not (Get-Startup)) 'startup entry removed'
    Assert-That ((Get-Content "$dir\vision\mine.txt") -eq 'keep' -and @(Get-ChildItem "$dir\vision").Count -eq 1) 'files of others kept, gesture files removed'
    Assert-That ((Get-Print $settings) -eq $before) 'settings untouched'

    # A startup entry of another copy must survive.
    Assert-That ((Invoke-Setup $dir) -eq 0) 'install again'
    Set-ItemProperty "$windows\Run" PawCloser "`"$base\other\PawCloser.exe`""
    Assert-That ((Invoke-Removal $dir) -eq 0 -and (Get-Startup)) 'startup entry of another copy kept'
    "installer: $count checks passed"
} finally {
    $started | Where-Object {-not $_.HasExited} | Stop-Process -Force
    if(Test-Path "$dir\Uninstall.exe") {Invoke-Removal $dir | Out-Null}
    if((Get-Startup) -like "*$base*") {Remove-ItemProperty "$windows\Run" PawCloser}
    Start-Sleep -Milliseconds 500
    Remove-Item -Recurse -Force $base
}
