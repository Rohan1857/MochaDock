# Installs MochaDock for the current user. Double-click Install.cmd, or run:  irm https://raw.githubusercontent.com/Rohan1857/MochaDock/main/install.ps1 | iex
#   -NoTheme    only the dock and glass, without changing colours, icons, sounds, the screen saver and the right-click menu
#   -FilesOnly  only copy the files, change and start nothing
param([string]$Folder = "$env:LOCALAPPDATA\MochaDock", [switch]$NoTheme, [switch]$FilesOnly)
$ErrorActionPreference = 'Stop'; $run = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'; $temp = $null
try { Set-ExecutionPolicy Bypass -Scope Process -Force } catch { }   # only for this run: the web way starts the other scripts too
function Stop-Install($why) { Write-Host $why -ForegroundColor Yellow; throw 'Not installed.' }
$build = [Environment]::OSVersion.Version.Build
if ($build -lt 22621 -or -not [Environment]::Is64BitOperatingSystem -or $env:PROCESSOR_ARCHITECTURE -eq 'ARM64') { Stop-Install 'MochaDock needs Windows 11 (22H2 or newer) on a normal 64-bit Intel or AMD PC.' }
if ($build -ne 26300) { Write-Host "Note: MochaDock was only tested on Windows build 26300. This PC has $build, so parts of it may not show up." -ForegroundColor Yellow }
if (-not $FilesOnly) {
    $e = $null; if ([Threading.EventWaitHandle]::TryOpenExisting('Local\MochaDockStop', [ref]$e)) { $e.Dispose(); Stop-Install 'MochaDock is already running. To update it: run Uninstall.cmd, restart the PC, then install again.' }
    if (Get-ScheduledTask -TaskName MochaDock -ErrorAction SilentlyContinue) { Stop-Install 'MochaDock is already installed. Run Uninstall.cmd and restart the PC first.' }
}
try {
    $from = $PSScriptRoot
    if (-not $from -or -not (Test-Path -LiteralPath "$from\app\MochaDock.exe")) {   # started from the web: fetch the files
        Write-Host 'Downloading...'; $temp = Join-Path ([IO.Path]::GetTempPath()) "MochaDock-$([guid]::NewGuid().ToString('N'))"; New-Item -ItemType Directory $temp | Out-Null
        [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12; $ProgressPreference = 'SilentlyContinue'
        Invoke-WebRequest 'https://github.com/Rohan1857/MochaDock/archive/refs/heads/main.zip' -OutFile "$temp\a.zip" -UseBasicParsing; Expand-Archive "$temp\a.zip" "$temp\x"; $from = (Get-ChildItem "$temp\x" -Directory | Select-Object -First 1).FullName
    }
    Write-Host "Copying files to $Folder"
    New-Item -ItemType Directory -Force $Folder | Out-Null; $Folder = (Resolve-Path -LiteralPath $Folder).Path
    Copy-Item "$from\app\*" $Folder -Recurse -Force; Copy-Item "$from\setup" $Folder -Recurse -Force; Copy-Item "$from\uninstall.ps1", "$from\Uninstall.cmd" $Folder -Force
    Get-ChildItem -LiteralPath $Folder -Recurse -File | Unblock-File
    & icacls.exe $Folder /grant '*S-1-15-2-1:(OI)(CI)(RX)' /T /Q | Out-Null; if ($LASTEXITCODE) { throw 'Could not set the read right that the notification panel needs.' }
    if ($FilesOnly) { Write-Host 'Files copied. Nothing else was changed.'; return }
    if (-not $NoTheme) { Write-Host 'Setting colours, icons and sounds'; & "$Folder\setup\theme.ps1" -Folder $Folder -ClassicMenu }
    Write-Host 'Windows now asks for permission: it is for starting the dock at sign-in and for the folder icon.'
    $ok = $false; $me = [Security.Principal.WindowsIdentity]::GetCurrent().Name
    try { $p = Start-Process powershell.exe -Verb RunAs -Wait -PassThru -WindowStyle Hidden -ArgumentList "-NoProfile -ExecutionPolicy Bypass -File `"$Folder\setup\machine.ps1`" -Folder `"$Folder`" -User `"$me`"$(if ($NoTheme) { ' -NoTheme' })"; $ok = $p.ExitCode -eq 0 } catch { }
    if (-not $ok) { Write-Host 'That step did not work or was refused: folders may keep their Windows icon, everything else still works.' -ForegroundColor Yellow; if (-not (Test-Path $run)) { New-Item $run | Out-Null }; Set-ItemProperty $run MochaDock "`"$Folder\MochaDock.exe`"" }
    Write-Host 'Starting the dock (up to a minute)'
    $d = Start-Process "$Folder\MochaDock.exe" -PassThru; if (-not $d.WaitForExit(75000)) { Write-Host 'It is still starting; that is fine.' }
    Write-Host "`nInstalled. Please restart the PC once, so that every folder and window gets the new look." -ForegroundColor Green
    Write-Host "To remove it later: $Folder\Uninstall.cmd"
} finally { if ($temp) { Remove-Item -LiteralPath $temp -Recurse -Force -ErrorAction SilentlyContinue } }
