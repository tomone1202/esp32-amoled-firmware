# 登記 Windows 排程：每天 21:00 把板子螢幕關黑，09:00 亮回原本的亮度。先跑過 build.ps1。
# 時段寫在 BoardRemote.cs 的 Night，要改時間兩邊一起改。
# 移除：Unregister-ScheduledTask -TaskName 'ESP32 Screen Schedule' -Confirm:$false
$ErrorActionPreference = 'Stop'
$exe = Join-Path $PSScriptRoot '板子遙控.exe'
if (-not (Test-Path $exe)) { throw '找不到板子遙控.exe，先跑 build.ps1' }

$action = New-ScheduledTaskAction -Execute $exe -Argument 'night'
$triggers = (New-ScheduledTaskTrigger -Daily -At '21:00'), (New-ScheduledTaskTrigger -Daily -At '09:00')
# 到點時電腦在睡眠或關機，醒來後補跑
$settings = New-ScheduledTaskSettingsSet -StartWhenAvailable -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries `
    -ExecutionTimeLimit (New-TimeSpan -Minutes 15)
Register-ScheduledTask -TaskName 'ESP32 Screen Schedule' -Action $action -Trigger $triggers -Settings $settings `
    -Description '21:00 關黑板子螢幕，09:00 亮回來' -Force | Out-Null
Get-ScheduledTaskInfo -TaskName 'ESP32 Screen Schedule' | Select-Object TaskName, NextRunTime
