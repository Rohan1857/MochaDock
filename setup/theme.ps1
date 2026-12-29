# Sets the colours, icons and sounds of this theme. Install.cmd runs it; it also works alone:
#   .\theme.ps1 -Folder "$env:LOCALAPPDATA\MochaDock" -Check    only compares, changes nothing
#   .\theme.ps1 -Folder "$env:LOCALAPPDATA\MochaDock"           saves the old values beside the program, then sets the new ones
#   .\theme.ps1 -Folder "$env:LOCALAPPDATA\MochaDock" -Undo     puts the old values back
# -Part Machine is the normal folder icon: Windows only takes it from the settings for all users, so it needs administrator rights.
# -ClassicMenu also turns on the classic right-click menu, the one that gets the glass look. -Root is for tests: another place in the registry.
param([Parameter(Mandatory)][string]$Folder, [ValidateSet('User', 'Machine')][string]$Part = 'User', [switch]$ClassicMenu, [switch]$Check, [switch]$Undo, [string]$Root)
$ErrorActionPreference = 'Stop'
$Folder = (Resolve-Path -LiteralPath $Folder).Path; $i = "$Folder\theme\icons"; $s = "$Folder\theme\sounds"
foreach ($p in $i, $s) { if (-not (Test-Path -LiteralPath $p)) { throw "Not found: $p. Run Install.cmd first." } }
$all = [Collections.Generic.List[object]]::new()
function Add($key, $name, $value, $kind = 'String') { $all.Add([pscustomobject]@{ Key = $key; Name = $name; Value = $value; Kind = $kind }) }
# colours: silver-blue #A9B8CC on dark graphite
$cv = 'HKCU:\Software\Microsoft\Windows\CurrentVersion'; $dwm = 'HKCU:\Software\Microsoft\Windows\DWM'
Add "$cv\Explorer\Accent" AccentPalette ([byte[]](0xDD,0xE4,0xEE,0,0xB9,0xC6,0xD8,0,0xA9,0xB8,0xCC,0,0xA9,0xB8,0xCC,0,0x2E,0x32,0x3C,0,0x1C,0x1F,0x27,0,0x16,0x18,0x1F,0,0xA9,0xB8,0xCC,0)) Binary
Add "$cv\Explorer\Accent" StartColorMenu ([int]0xFF3C322E) DWord; Add "$cv\Explorer\Accent" AccentColorMenu ([int]0xFFCCB8A9) DWord
Add $dwm AccentColor ([int]0xFFCCB8A9) DWord; Add $dwm ColorizationColor ([int]0xC4A9B8CC) DWord; Add $dwm ColorizationAfterglow ([int]0xC4A9B8CC) DWord
foreach ($v in @('ColorPrevalence', 1), @('EnableTransparency', 1), @('AppsUseLightTheme', 0), @('SystemUsesLightTheme', 0)) { Add "$cv\Themes\Personalize" $v[0] $v[1] DWord }
# icons
$c = 'HKCU:\Software\Classes'; Add "$c\Drive\DefaultIcon" '' "$i\drive.ico,0"; Add "$c\Applications\Explorer.exe\Drives\C\DefaultIcon" '' "$i\drive windows.ico,0"; Add "$c\Applications\Explorer.exe\Drives\D\DefaultIcon" '' "$i\drive.ico,0"
$own = [ordered]@{ downloads = '{088e3905-0323-4b02-9826-5d99428e115f}'; music = '{3dfdf296-dbec-4fb4-81d1-6a3438bcf4de}'; videos = '{f86fa3ab-70d2-4fc7-9c99-fcbf05467f3a}'; desktop = '{B4BFCC3A-DB2C-424C-B029-7FE99A87C641}'; documents = '{d3162b92-9365-467a-956b-92703aca08af}'; pictures = '{24ad3ad4-a569-4530-98e1-ab02f9417aa8}' }
foreach ($k in $own.Keys) { Add "$c\CLSID\$($own[$k])\DefaultIcon" '' "$i\$k.ico,0" }
$shell = 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\Shell Icons'; Add $shell '3' "$i\folder.ico,0"; Add $shell '4' "$i\folder open.ico,0"
# Start: every app in one grid, which the Start look needs
Add "$cv\Start" AllAppsViewMode 1 DWord
# clock screen after 5 minutes away
$desk = 'HKCU:\Control Panel\Desktop'; Add $desk 'SCRNSAVE.EXE' "$Folder\MochaClock.scr"; Add $desk ScreenSaveTimeOut '300'; Add $desk ScreenSaveActive '1'
if ($ClassicMenu) { Add "$c\CLSID\{86ca1aa0-34aa-4e8a-a50b-29c7cf7b1b6b}\InprocServer32" '' '' }
# sounds
$ev = 'HKCU:\AppEvents\Schemes'; Add "$ev\Names\MochaPiano" '' 'Piano lofi'; Add $ev '' 'MochaPiano'
$snd = [ordered]@{ '.Default' = 'Info'; CriticalBatteryAlarm = 'Low battery'; DeviceConnect = 'Plug in'; DeviceDisconnect = 'Unplug'; DeviceFail = 'Error'; LowBatteryAlarm = 'Low battery'; MailBeep = 'Notification'; MessageNudge = 'Message'; 'Notification.Default' = 'Notification'; 'Notification.IM' = 'Message'; 'Notification.Mail' = 'Notification'; 'Notification.Reminder' = 'Reminder'; 'Notification.SMS' = 'Message'; SystemAsterisk = 'Info'; SystemExclamation = 'Warning'; SystemHand = 'Error'; SystemNotification = 'Info'; WindowsLogon = 'Welcome'; WindowsUAC = 'Permission' }
foreach ($k in $snd.Keys) { foreach ($t in '.Current', 'MochaPiano') { Add "$ev\Apps\.Default\$k\$t" '' "$s\$($snd[$k]).wav" } }

$all = @($all | Where-Object { ($_.Key -like 'HKLM:*') -eq ($Part -eq 'Machine') })
if ($Root) { foreach ($e in $all) { $e.Key = "$Root\" + $e.Key.Replace(':', '') } }

$saved = "$Folder\before theme ($Part).json"
function Tell { Add-Type -Namespace Mocha -Name Shell -MemberDefinition '[DllImport("shell32")] public static extern void SHChangeNotify(int e, uint f, IntPtr a, IntPtr b);' -ErrorAction SilentlyContinue; [Mocha.Shell]::SHChangeNotify(0x08000000, 0x1000, [IntPtr]::Zero, [IntPtr]::Zero) }
function Now($e) { $k = Get-Item -LiteralPath $e.Key -ErrorAction SilentlyContinue; if ($k) { $k.GetValue($e.Name, $null, 'DoNotExpandEnvironmentNames') } }
function Same($e) { $n = Now $e; ($null -ne $n) -and (($n -join ',') -eq ($e.Value -join ',')) }
function Put($e, $value) {
    if (-not (Test-Path -LiteralPath $e.Key)) { New-Item -Path $e.Key -Force | Out-Null }
    if ($e.Kind -eq 'Binary') { $value = [byte[]]$value }
    if ($e.Name) { New-ItemProperty -LiteralPath $e.Key -Name $e.Name -Value $value -PropertyType $e.Kind -Force | Out-Null } else { Set-Item -LiteralPath $e.Key -Value $value }
}
if ($Undo) {
    if (-not (Test-Path -LiteralPath $saved)) { "Nothing to undo ($Part)."; return }
    $old = Get-Content -LiteralPath $saved -Raw | ConvertFrom-Json
    foreach ($e in $old.Values) {
        if ($null -ne $e.Before) { Put $e $e.Before }
        elseif (Test-Path -LiteralPath $e.Key) { $w = (Get-Item -LiteralPath $e.Key).OpenSubKey('', $true); $w.DeleteValue([string]$e.Name, $false); $w.Close() }
    }
    foreach ($k in @($old.NewKeys) | Sort-Object { "$_".Length } -Descending) {   # only keys this script made, and only if nothing else is in them now
        if ($k -and (Test-Path -LiteralPath $k)) { $i = Get-Item -LiteralPath $k; if (-not $i.SubKeyCount -and -not $i.ValueCount) { Remove-Item -LiteralPath $k } }
    }
    Remove-Item -LiteralPath $saved; if (-not $Root) { Tell }; "Old look restored ($Part)."; return
}
$diff = @($all | Where-Object { -not (Same $_) })
if ($Check) { "$($all.Count) settings, $($diff.Count) different"; $diff | ForEach-Object { "$($_.Key) [$($_.Name)]" }; return }
if (-not (Test-Path -LiteralPath $saved)) {   # a second run keeps the first, true "before"
    $new = [Collections.Generic.List[string]]::new()
    foreach ($e in $diff) { $k = $e.Key; while ($k.Contains('\') -and -not (Test-Path -LiteralPath $k)) { if (-not $new.Contains($k)) { $new.Add($k) }; $k = $k.Substring(0, $k.LastIndexOf('\')) } }
    $values = @($diff | ForEach-Object { [pscustomobject]@{ Key = $_.Key; Name = $_.Name; Kind = $_.Kind; Before = $($n = Now $_; if ($null -eq $n) { $null } else { , $n }) } })
    [pscustomobject]@{ Values = $values; NewKeys = @($new) } | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath $saved -Encoding UTF8
}
foreach ($e in $diff) { Put $e $e.Value }
if (-not $Root) { Tell }; "$($diff.Count) settings changed ($Part)."
