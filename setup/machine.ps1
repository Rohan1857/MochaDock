# The part that needs administrator rights: the folder icon, and starting the dock at sign-in. Run by install.ps1 and uninstall.ps1.
param([Parameter(Mandatory)][string]$Folder, [string]$User, [switch]$NoTheme, [switch]$Undo)
$ErrorActionPreference = 'Stop'
try {
    if ($Undo) {
        & "$PSScriptRoot\theme.ps1" -Folder $Folder -Part Machine -Undo
        $t = Get-ScheduledTask -TaskName MochaDock -ErrorAction SilentlyContinue
        if ($t -and $t.Actions[0].Execute -eq "$Folder\MochaDock.exe") { Unregister-ScheduledTask -TaskName MochaDock -Confirm:$false }
        exit 0
    }
    if (-not $NoTheme) { & "$PSScriptRoot\theme.ps1" -Folder $Folder -Part Machine }
    $signIn = New-ScheduledTaskTrigger -AtLogOn -User $User
    $crash = New-CimInstance -CimClass (Get-CimClass -Namespace Root/Microsoft/Windows/TaskScheduler -ClassName MSFT_TaskEventTrigger) -ClientOnly   # Explorer ended unexpectedly
    $crash.Enabled = $true; $crash.Subscription = '<QueryList><Query Id="0" Path="Application"><Select Path="Application">*[System[Provider[@Name="Microsoft-Windows-Winlogon"] and EventID=1002]]</Select></Query></QueryList>'
    $who = New-ScheduledTaskPrincipal -UserId $User -LogonType Interactive -RunLevel Limited
    $how = New-ScheduledTaskSettingsSet -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries -ExecutionTimeLimit (New-TimeSpan -Minutes 5)
    Register-ScheduledTask -TaskName MochaDock -Description 'Draws the dock-style taskbar once at sign-in, or after Explorer crashes, then exits.' -Action (New-ScheduledTaskAction -Execute "$Folder\MochaDock.exe") -Trigger $signIn, $crash -Principal $who -Settings $how -Force | Out-Null
    exit 0
} catch { "$_" | Set-Content -LiteralPath "$Folder\setup error.txt"; exit 1 }   # this window is hidden, so it must never wait for a key
