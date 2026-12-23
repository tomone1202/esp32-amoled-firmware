# 從電腦滑動板子：按視窗上的箭頭或鍵盤方向鍵。
#   pwsh -STA -File tools\swipe.ps1               開視窗
#   pwsh -File tools\swipe.ps1 -Swipe left        只滑一次就結束
# 開著的時候會占住連接埠，要燒錄或看日誌先關掉。
param(
    [string]$Port = 'COM3',
    [ValidateSet('up', 'down', 'left', 'right')][string]$Swipe
)
$ErrorActionPreference = 'Stop'

function Open-Board {
    $serial = [System.IO.Ports.SerialPort]::new($Port, 115200)
    $serial.DtrEnable = $false   # 這兩條線會讓板子重開，不要動
    $serial.RtsEnable = $false
    $serial.WriteTimeout = 500
    $serial.Open()
    $serial
}

function Send-Swipe([System.IO.Ports.SerialPort]$Serial, [string]$Direction) {
    $Serial.DiscardInBuffer()    # 板子的日誌用不到，丟掉才不會塞住
    $Serial.Write($Direction.Substring(0, 1))
}

if ($Swipe) {
    $serial = Open-Board
    try { Send-Swipe $serial $Swipe } finally { $serial.Dispose() }
    return
}

Add-Type -AssemblyName PresentationFramework
[xml]$xaml = @'
<Window xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation"
        xmlns:x="http://schemas.microsoft.com/winfx/2006/xaml"
        Title="板子遙控" Width="300" Height="340" ResizeMode="CanMinimize"
        Background="#15181E" WindowStartupLocation="CenterScreen">
  <Window.Resources>
    <Style TargetType="Button">
      <Setter Property="Margin" Value="4"/>
      <Setter Property="FontSize" Value="26"/>
      <Setter Property="Foreground" Value="#F2F2F2"/>
      <Setter Property="Background" Value="#2B313C"/>
      <Setter Property="BorderThickness" Value="0"/>
      <Setter Property="Focusable" Value="False"/>
    </Style>
  </Window.Resources>
  <DockPanel Margin="12">
    <TextBlock x:Name="Status" DockPanel.Dock="Bottom" Foreground="#AEB6C2" FontSize="13"
               TextWrapping="Wrap" TextAlignment="Center" Margin="0,10,0,0" MinHeight="36"/>
    <UniformGrid Rows="3" Columns="3">
      <Border/><Button x:Name="Up" Content="↑"/><Border/>
      <Button x:Name="Left" Content="←"/><Border/><Button x:Name="Right" Content="→"/>
      <Border/><Button x:Name="Down" Content="↓"/><Border/>
    </UniformGrid>
  </DockPanel>
</Window>
'@
$window = [Windows.Markup.XamlReader]::Load([System.Xml.XmlNodeReader]::new($xaml))
$status = $window.FindName('Status')
$names = @{ up = '上'; down = '下'; left = '左'; right = '右' }
$script:serial = $null

function Close-Board {
    if ($script:serial) { $script:serial.Dispose() }
    $script:serial = $null
}

# 每次要用才確認連線，板子拔掉重插後再按一次就會接回來
function Invoke-Swipe([string]$Direction) {
    try {
        if (-not $script:serial) { $script:serial = Open-Board }
        Send-Swipe $script:serial $Direction
        $status.Text = "已送出：往$($names[$Direction])滑"
    } catch {
        Close-Board
        $status.Text = "連不到 $Port：$($_.Exception.GetBaseException().Message)"
    }
}

foreach ($name in 'Up', 'Down', 'Left', 'Right') {
    $window.FindName($name).Tag = $name.ToLower()
    $window.FindName($name).Add_Click({ param($button) Invoke-Swipe $button.Tag })
}
$window.Add_PreviewKeyDown({
    param($source, $key)
    $direction = $key.Key.ToString().ToLower()
    if ($names.ContainsKey($direction) -and -not $key.IsRepeat) {
        Invoke-Swipe $direction
        $key.Handled = $true
    }
})
$window.Add_Closed({ Close-Board })
$status.Text = "按箭頭或鍵盤方向鍵（$Port）"
$null = $window.ShowDialog()
