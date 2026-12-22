<#
把開發環境組起來：下載兩份上游程式、切到固定版本、套上我們的改動。
只會寫進 -Root 底下；目標資料夾已經存在就停下來，不會覆蓋。

    .\setup.ps1                 # 放到 C:\esp
    .\setup.ps1 -Root D:\esp
#>
param([string]$Root = 'C:\esp')
$ErrorActionPreference = 'Stop'

$board = Join-Path $Root 'waveshare-s3-amoled'
$sim = Join-Path $Root 'sim\lvgl-sim'
$fonts = Join-Path $Root 'fonts\cubic11'

foreach ($dir in $board, $sim) {
    if (Test-Path $dir) { throw "$dir 已經存在，先改名或換 -Root 再跑" }
}

function Invoke-Git {
    git @args
    if ($LASTEXITCODE -ne 0) { throw "git $args 失敗" }
}

# autocrlf 要關，不然換行被改掉，patch 會套不上；longpaths 避免檔案路徑超過 Windows 的 260 字上限
Invoke-Git clone -c core.autocrlf=false -c core.longpaths=true https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.16.git $board
Invoke-Git -C $board checkout dd4f388ac2744fe4abb0f7df08d87c35c09f3bf2
Invoke-Git -C $board apply --whitespace=nowarn (Join-Path $PSScriptRoot 'patches\board.patch')
Copy-Item (Join-Path $PSScriptRoot 'reference\dependencies.lock') (Join-Path $board 'examples\factory\')

Invoke-Git clone -c core.autocrlf=false -c core.longpaths=true https://github.com/lvgl/lv_port_pc_vscode.git $sim
Invoke-Git -C $sim checkout 618e9c78dbbf48f5a4e0e3039bd43644e18f037e
Invoke-Git -C $sim submodule update --init --recursive
Invoke-Git -C $sim apply --whitespace=nowarn (Join-Path $PSScriptRoot 'patches\sim.patch')
Copy-Item (Join-Path $PSScriptRoot 'sim\src\*') (Join-Path $sim 'main\src\')

New-Item -ItemType Directory -Force $fonts | Out-Null
Invoke-WebRequest 'https://raw.githubusercontent.com/ACh-K/Cubic-11/main/fonts/ttf/Cubic_11.ttf' -OutFile (Join-Path $fonts 'Cubic_11.ttf')

"完成。板子：$board\examples\factory　模擬器：$sim"
