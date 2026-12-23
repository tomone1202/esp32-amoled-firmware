// 板子遙控：按箭頭或鍵盤方向鍵滑動板子，拉滑桿調亮度。
// 用 Windows 內建的 C# 編譯器建置（見 build.ps1），所以只用 C# 5 的語法。
//   板子遙控.exe                  開視窗
//   板子遙控.exe left             只滑一次（up、down、left、right）
//   板子遙控.exe brightness 60    設亮度（20 到 100）
// 帶參數時不開視窗；結束碼 0＝板子有回應，1＝失敗，原因寫到 stderr。
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO.Ports;
using System.Management;
using System.Runtime.InteropServices;
using System.Text.RegularExpressions;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Forms;

// 指令格式在板子端的 main\remote_command.h，回應是 usb_remote 印的日誌
static class Board
{
    public const int MinBrightness = 20;
    public const int MaxBrightness = 100;
    const int ReplyTimeoutMs = 1000;

    static readonly object gate = new object();   // 一次只送一個指令
    static string lastPort;

    public static void Swipe(char direction)
    {
        Request(direction.ToString(), "swipe (" + direction + ")");
    }

    public static int GetBrightness()
    {
        return int.Parse(Request("b\n", @"brightness (\d+)\s"));
    }

    public static void SetBrightness(int percent)
    {
        Request("b" + percent + "\n", @"brightness (" + percent + @")\s");
    }

    static string Request(string command, string reply)
    {
        lock (gate)
        {
            try
            {
                if (lastPort == null) lastPort = FindPort();
                return Send(lastPort, command, new Regex("usb_remote: " + reply));
            }
            catch
            {
                lastPort = null;   // 下次重新找，拔掉重插或換孔都能接回來
                throw;
            }
        }
    }

    // ESP32-S3 內建 USB 的廠商代號固定是 303A，連接埠號碼每台電腦不同
    static string FindPort()
    {
        const string query = "SELECT Name FROM Win32_PnPEntity WHERE DeviceID LIKE 'USB\\\\VID_303A%' AND Name LIKE '%(COM%'";
        using (var searcher = new ManagementObjectSearcher(query))
        using (var devices = searcher.Get())
        {
            foreach (ManagementBaseObject device in devices)
            {
                var match = Regex.Match((string)device["Name"], @"\((COM\d+)\)");
                if (match.Success) return match.Groups[1].Value;
            }
        }
        throw new InvalidOperationException("找不到板子，請接上 USB");
    }

    // 每次送完就關閉連接埠，視窗開著也能燒錄、看日誌
    static string Send(string port, string command, Regex reply)
    {
        using (var serial = new SerialPort(port, 115200))
        {
            serial.DtrEnable = false;   // 這兩條線會讓板子重開，不要動
            serial.RtsEnable = false;
            serial.WriteTimeout = 500;
            serial.Open();
            serial.DiscardInBuffer();
            serial.Write(command);

            var received = "";
            var clock = Stopwatch.StartNew();
            while (clock.ElapsedMilliseconds < ReplyTimeoutMs)
            {
                received += serial.ReadExisting();
                var match = reply.Match(received);
                if (match.Success) return match.Groups[1].Value;
                Thread.Sleep(10);
            }
        }
        throw new TimeoutException("板子沒有回應，可能還在開機，或韌體沒有遙控功能");
    }
}

class RemoteForm : Form
{
    static readonly Color Back = Color.FromArgb(0x15, 0x18, 0x1E);
    static readonly Color Face = Color.FromArgb(0x2B, 0x31, 0x3C);
    static readonly Color Lit = Color.FromArgb(0x3D, 0x7E, 0xFF);
    static readonly Color Dim = Color.FromArgb(0xAE, 0xB6, 0xC2);

    readonly Label status = new Label();
    readonly Label brightnessText = new Label();
    readonly TrackBar brightness = new TrackBar();
    readonly Dictionary<Keys, Button> buttons = new Dictionary<Keys, Button>();
    bool swiping;
    bool sendingBrightness;
    bool showingBoardValue;   // 正在把板子的值填進滑桿，不要再送回去

    public RemoteForm()
    {
        SuspendLayout();
        AutoScaleDimensions = new SizeF(96F, 96F);
        AutoScaleMode = AutoScaleMode.Dpi;
        Text = "板子遙控";
        Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath);
        ClientSize = new Size(272, 380);
        FormBorderStyle = FormBorderStyle.FixedSingle;
        MaximizeBox = false;
        StartPosition = FormStartPosition.CenterScreen;
        BackColor = Back;
        Font = new Font("Microsoft JhengHei UI", 9F);

        AddButton(Keys.Up, "↑", "上", 'u', 96, 16);
        AddButton(Keys.Left, "←", "左", 'l', 16, 96);
        AddButton(Keys.Right, "→", "右", 'r', 176, 96);
        AddButton(Keys.Down, "↓", "下", 'd', 96, 176);

        AddLabel(brightnessText, 16, 270, 240, 20, ContentAlignment.MiddleLeft);
        brightnessText.Text = "亮度";
        brightness.AutoSize = false;
        brightness.SetBounds(8, 292, 256, 32);
        brightness.SetRange(Board.MinBrightness, Board.MaxBrightness);
        brightness.Value = Board.MaxBrightness;
        brightness.TickStyle = TickStyle.None;
        brightness.LargeChange = 10;
        brightness.TabStop = false;
        brightness.AccessibleName = "亮度";
        brightness.ValueChanged += async delegate { await SendBrightnessAsync(); };
        Controls.Add(brightness);

        AddLabel(status, 12, 330, 248, 44, ContentAlignment.MiddleCenter);
        status.Text = "按箭頭或鍵盤方向鍵";
        ResumeLayout(false);
    }

    void AddLabel(Label label, int x, int y, int width, int height, ContentAlignment align)
    {
        label.SetBounds(x, y, width, height);
        label.ForeColor = Dim;
        label.TextAlign = align;
        Controls.Add(label);
    }

    void AddButton(Keys key, string arrow, string name, char direction, int x, int y)
    {
        var button = new Button();
        button.SetBounds(x, y, 80, 80);
        button.Text = arrow;
        button.AccessibleName = name;
        button.Font = new Font("Segoe UI", 22F);
        button.ForeColor = Color.White;
        button.BackColor = Face;
        button.FlatStyle = FlatStyle.Flat;
        button.FlatAppearance.BorderColor = Back;
        button.FlatAppearance.MouseDownBackColor = Lit;
        button.TabStop = false;
        button.Click += async delegate { await SwipeAsync(button, name, direction); };
        buttons.Add(key, button);
        Controls.Add(button);
    }

    async Task SwipeAsync(Button button, string name, char direction)
    {
        if (swiping) return;
        swiping = true;
        button.BackColor = Lit;
        try
        {
            await Task.Run(() => Board.Swipe(direction));
            status.Text = "板子已收到：往" + name + "滑";
        }
        catch (Exception error)
        {
            status.Text = error.Message;
        }
        finally
        {
            button.BackColor = Face;
            swiping = false;
        }
    }

    // 拖曳時數值變很快：送完一個才送下一個，中間的跳過，最後停下的一定會送
    async Task SendBrightnessAsync()
    {
        brightnessText.Text = "亮度 " + brightness.Value + "%";
        if (sendingBrightness || showingBoardValue) return;
        sendingBrightness = true;
        try
        {
            int sent;
            do
            {
                sent = brightness.Value;
                var value = sent;
                await Task.Run(() => Board.SetBrightness(value));
            } while (sent != brightness.Value);
            status.Text = "板子已收到：亮度 " + sent + "%";
        }
        catch (Exception error)
        {
            status.Text = error.Message;
        }
        finally
        {
            sendingBrightness = false;
        }
    }

    // 視窗打開或切回來時，讀板子現在的亮度；在板子上改過也會跟上
    protected override async void OnActivated(EventArgs e)
    {
        base.OnActivated(e);
        if (sendingBrightness || MouseButtons != MouseButtons.None) return;
        var before = brightness.Value;
        try
        {
            var current = await Task.Run(() => Board.GetBrightness());
            if (sendingBrightness || brightness.Value != before) return;   // 等的時候使用者已經在拉了
            showingBoardValue = true;
            brightness.Value = Math.Max(Board.MinBrightness, Math.Min(Board.MaxBrightness, current));
            showingBoardValue = false;
            brightnessText.Text = "亮度 " + current + "%";
        }
        catch (Exception error)
        {
            status.Text = error.Message;
        }
    }

    protected override bool ProcessCmdKey(ref Message message, Keys key)
    {
        Button button;
        if (!buttons.TryGetValue(key, out button)) return base.ProcessCmdKey(ref message, key);
        button.PerformClick();
        return true;
    }
}

static class Program
{
    [DllImport("user32.dll")]
    static extern bool SetProcessDPIAware();

    static void RunOnce(string[] args)
    {
        var command = args[0].ToLowerInvariant();
        int percent;
        if (command == "up" || command == "down" || command == "left" || command == "right")
        {
            Board.Swipe(command[0]);
        }
        else if (command == "brightness" && args.Length == 2 && int.TryParse(args[1], out percent)
                 && percent >= Board.MinBrightness && percent <= Board.MaxBrightness)
        {
            Board.SetBrightness(percent);
        }
        else
        {
            throw new ArgumentException("用法：up、down、left、right，或 brightness 20 到 100");
        }
    }

    [STAThread]
    static int Main(string[] args)
    {
        if (args.Length > 0)
        {
            try { RunOnce(args); return 0; }
            catch (Exception error) { Console.Error.WriteLine(error.Message); return 1; }
        }
        SetProcessDPIAware();
        Application.EnableVisualStyles();
        Application.Run(new RemoteForm());
        return 0;
    }
}
