# 建置「板子遙控.exe」，並在桌面放捷徑。用 Windows 內建的編譯器，不用另外安裝。
$ErrorActionPreference = 'Stop'
$framework = "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319"
$exe = Join-Path $PSScriptRoot '板子遙控.exe'
# App 圖示包進 exe，資源名稱就是檔名（icons 由 gen_icons.py 產生）
$icons = Get-ChildItem "$PSScriptRoot\icons\*.png" | ForEach-Object { "/resource:$($_.FullName),$($_.Name)" }

& "$framework\csc.exe" /nologo /codepage:65001 /optimize /target:winexe "/out:$exe" `
    "/win32icon:$PSScriptRoot\remote.ico" /reference:System.Management.dll /reference:Microsoft.VisualBasic.dll `
    $icons "$PSScriptRoot\BoardRemote.cs" "$PSScriptRoot\SpotifyLogin.cs"
if ($LASTEXITCODE -ne 0) { throw "編譯失敗（$LASTEXITCODE）" }

$link = Join-Path ([Environment]::GetFolderPath('Desktop')) '板子遙控.lnk'
$shortcut = (New-Object -ComObject WScript.Shell).CreateShortcut($link)
$shortcut.TargetPath = $exe
$shortcut.WorkingDirectory = $PSScriptRoot
$shortcut.Save()
"已建置：$exe"
"桌面捷徑：$link"
