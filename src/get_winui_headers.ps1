# Makes src\winui (C++/WinRT headers for WinUI 3), which the "files" and "menu" parts need. Downloads four Microsoft packages from nuget.org.
$ErrorActionPreference = 'Stop'; $t = Join-Path ([IO.Path]::GetTempPath()) "winui-$PID"; $md = "$t\md"; New-Item -ItemType Directory -Force $md | Out-Null; Add-Type -AssemblyName System.IO.Compression.FileSystem
foreach ($p in 'microsoft.windowsappsdk.winui', 'microsoft.windowsappsdk.foundation', 'microsoft.windowsappsdk.interactiveexperiences', 'microsoft.web.webview2') {
    $v = @((Invoke-RestMethod "https://api.nuget.org/v3-flatcontainer/$p/index.json").versions | Where-Object { $_ -notmatch '-' })[-1]; "$p $v"
    Invoke-WebRequest "https://api.nuget.org/v3-flatcontainer/$p/$v/$p.$v.nupkg" -OutFile "$t\$p.zip"; $z = [IO.Compression.ZipFile]::OpenRead("$t\$p.zip")
    try { foreach ($e in $z.Entries | Where-Object { $_.Name -like '*.winmd' -and $_.FullName -notlike '*10.0.17763.0*' }) { if (-not (Test-Path "$md\$($e.Name)")) { [IO.Compression.ZipFileExtensions]::ExtractToFile($e, "$md\$($e.Name)") } } } finally { $z.Dispose() }
}
$tool = Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin\*\x64\cppwinrt.exe" | Select-Object -Last 1; if (-not $tool) { throw 'cppwinrt.exe not found: install the Windows 11 SDK.' }
& $tool.FullName -in $md -ref sdk -out "$PSScriptRoot\winui"; if ($LASTEXITCODE) { throw 'cppwinrt failed' }
Remove-Item $t -Recurse -Force; "headers: $(@(Get-ChildItem "$PSScriptRoot\winui\winrt" -File).Count)"
