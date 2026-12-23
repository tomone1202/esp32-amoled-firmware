# 從 USB 操作接在電腦上的板子，看有沒有當機。只用平常的遙控指令，板子裡沒有放測試程式。
# 會先重開板子；電腦遙控視窗要先關掉，兩邊不能同時用同一個 COM 埠。看不到畫面，排版要自己看。
#   .\tests\board.ps1                 只測開機
#   .\tests\board.ps1 pages           左右滑一圈
#   .\tests\board.ps1 calendar        抓假日、換月（要連得上 Wi-Fi）
#   .\tests\board.ps1 apps            每個 App 開一次再回桌面，約一分半鐘；大改之後才需要
param([ValidateSet('boot', 'pages', 'calendar', 'apps')][string[]]$Check = 'boot', [string]$Port = 'COM3')
$ErrorActionPreference = 'Stop'
$log = Join-Path ([IO.Path]::GetTempPath()) 'esp32-amoled-board.log'
$serial = [IO.Ports.SerialPort]::new($Port, 115200)
$serial.DtrEnable = $false; $serial.RtsEnable = $false; $serial.Encoding = [Text.Encoding]::UTF8
$script:all = ''
$script:failed = 0

function Read-For([double]$Seconds, [string]$Until) {
    $clock = [Diagnostics.Stopwatch]::StartNew(); $text = ''
    while ($clock.Elapsed.TotalSeconds -lt $Seconds) {
        $text += $serial.ReadExisting()
        if ($Until -and $text -match $Until) { break }
        Start-Sleep -Milliseconds 20
    }
    $script:all += $text; $text
}
function Test-Reply([string]$What, [string]$Send, [string]$Expect, [double]$Seconds = 5) {
    if ($Send) { $serial.Write($Send) }
    $found = [regex]::Match((Read-For $Seconds $Expect), $Expect)
    if (-not $found.Success) { $script:failed++ }
    '{0}: {1}' -f $What, ($found.Success ? $found.Value : 'FAILED')
    $null = Read-For 0.8
}

$serial.Open()
try {
    $serial.RtsEnable = $true; Start-Sleep -Milliseconds 200; $serial.RtsEnable = $false   # RTS 接在重置腳
    Test-Reply 'boot' '' 'usb_remote: ready' 15
    $null = Read-For 2
    if ($Check -contains 'pages') {
        foreach ($page in 'calendar', 'game', 'desktop', 'watch') { Test-Reply "to $page" 'r' 'dark for \d+ ms' }
    }
    if ($Check -contains 'calendar') {
        $null = Read-For 5   # 等 Wi-Fi 連上
        Test-Reply 'open calendar' 'r' 'holidays: Year \d+: status 1' 20
        Test-Reply 'next month' 'u' 'swipe u'
        Test-Reply 'previous month' 'd' 'swipe d'
    }
    if ($Check -contains 'apps') {
        $serial.Write("o`n")
        foreach ($app in [regex]::Matches((Read-For 4 'apps end'), 'app (\d+) ([^\r\n\x1b]+)')) {
            $id = $app.Groups[1].Value
            Test-Reply $app.Groups[2].Value "o$id`n" "open $id ok"
            Test-Reply '  back to desktop' 'h' 'desktop ok'
        }
    }
    $null = Read-For 2
} finally {
    $serial.Close()
    [IO.File]::WriteAllText($log, $script:all)
}
$resets = [regex]::Matches($script:all, 'rst:0x').Count
$panics = [regex]::Matches($script:all, 'Guru Meditation|assert failed|abort\(\)|Backtrace:').Count
if ($resets -ne 1 -or $panics -ne 0) { $script:failed++ }
"resets: $resets (should be 1)  panics: $panics  failed: $($script:failed)"
"log: $log"
exit $script:failed
