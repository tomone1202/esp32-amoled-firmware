# 在電腦上測共用的程式邏輯，不需要板子。
#   .\tests\run_pc.ps1                       測這個 repo 裡的程式
#   .\tests\run_pc.ps1 -Source <資料夾>      測正在改的那一份，例如 C:\esp\sim\lvgl-sim\main\src
param(
    [string]$Source = "$PSScriptRoot\..\sim\src",
    [string]$Compiler = 'C:\esp\sim\w64devkit\bin\gcc.exe'
)
$ErrorActionPreference = 'Stop'
$env:PATH = "$(Split-Path $Compiler);$env:PATH"
$out = Join-Path ([IO.Path]::GetTempPath()) 'esp32-amoled-tests'
New-Item -ItemType Directory -Force $out | Out-Null
$json = "$PSScriptRoot\pc\taiwan-calendar"
$tests = [ordered]@{
    holidays = @("$json-2026.json", "$json-2027.json")
    ancs     = @()
    notify_apps = @()
}
$failed = 0
foreach ($name in $tests.Keys) {
    $exe = "$out\$name.exe"
    # 讀寫超出範圍或溢位時直接中止，不會默默通過
    & $Compiler -std=gnu11 -Wall -Wextra -O1 -g -fsanitize=undefined -fsanitize-undefined-trap-on-error `
        "-I$Source" "$PSScriptRoot\pc\${name}_test.c" "$Source\$name.c" -o $exe
    if ($LASTEXITCODE -eq 0) { & $exe @($tests[$name]) }
    if ($LASTEXITCODE -ne 0) { "$name FAILED"; $failed++ }
}
exit $failed
