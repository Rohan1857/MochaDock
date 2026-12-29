# Puts the old look back and stops MochaDock from starting. Double-click Uninstall.cmd in the folder MochaDock was installed to.
param([string]$Folder = $PSScriptRoot)
$ErrorActionPreference = 'Stop'
if (-not (Test-Path -LiteralPath "$Folder\MochaDock.exe")) { $Folder = "$env:LOCALAPPDATA\MochaDock" }
if (-not (Test-Path -LiteralPath "$Folder\MochaDock.exe")) { throw 'MochaDock was not found.' }
& "$Folder\setup\theme.ps1" -Folder $Folder -Undo
$run = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'; if ((Get-ItemProperty $run -ErrorAction SilentlyContinue).MochaDock -eq "`"$Folder\MochaDock.exe`"") { Remove-ItemProperty $run MochaDock }
$ok = $true
if ((Get-ScheduledTask -TaskName MochaDock -ErrorAction SilentlyContinue) -or (Test-Path -LiteralPath "$Folder\before theme (Machine).json")) {
    Write-Host 'Windows now asks for permission: it is for removing the start at sign-in and the folder icon.'; $ok = $false
    try { $p = Start-Process powershell.exe -Verb RunAs -Wait -PassThru -WindowStyle Hidden -ArgumentList "-NoProfile -ExecutionPolicy Bypass -File `"$Folder\setup\machine.ps1`" -Folder `"$Folder`" -Undo"; $ok = $p.ExitCode -eq 0 } catch { }
}
if (-not $ok) { Write-Host 'Permission was not given, so the dock will still start at sign-in. Run this again and choose Yes.' -ForegroundColor Yellow; return }
if (Test-Path -LiteralPath "$Folder\theme\Everything settings before.ini") { Write-Host "Everything search: its old settings are in $Folder\theme\Everything settings before.ini" }
Write-Host "`nDone. Restart the PC: the dock and glass are gone after that. Then you can delete $Folder" -ForegroundColor Green
