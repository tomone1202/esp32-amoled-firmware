# 建置「板子遙控.exe」，並在桌面放捷徑。用 Windows 內建的編譯器，不用另外安裝。
$ErrorActionPreference = 'Stop'
$framework = "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319"
$exe = Join-Path $PSScriptRoot '板子遙控.exe'

& "$framework\csc.exe" /nologo /codepage:65001 /optimize /target:winexe "/out:$exe" `
    "/win32icon:$PSScriptRoot\remote.ico" /reference:System.Management.dll "$PSScriptRoot\BoardRemote.cs"
if ($LASTEXITCODE -ne 0) { throw "編譯失敗（$LASTEXITCODE）" }

$link = Join-Path ([Environment]::GetFolderPath('Desktop')) '板子遙控.lnk'
$shortcut = (New-Object -ComObject WScript.Shell).CreateShortcut($link)
$shortcut.TargetPath = $exe
$shortcut.WorkingDirectory = $PSScriptRoot
$shortcut.Save()
"已建置：$exe"
"桌面捷徑：$link"
