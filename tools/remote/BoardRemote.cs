// 板子遙控：按箭頭或鍵盤方向鍵滑動板子，拉滑桿調亮度，點圖示打開 App。
// 用 Windows 內建的 C# 編譯器建置（見 build.ps1），所以只用 C# 5 的語法。
//   板子遙控.exe                  開視窗
//   板子遙控.exe left             只滑一次（up、down、left、right）
//   板子遙控.exe brightness 60    設亮度（20 到 100，0＝全黑）
//   板子遙控.exe night            照現在的時間：晚上 9 點到早上 9 點全黑，其他時間亮回來（排程用，見 schedule.ps1）
//   板子遙控.exe open 天氣        打開 App（名稱跟桌面上的一樣）
// 帶參數時不開視窗；結束碼 0＝板子有回應，1＝失敗，原因寫到 stderr。
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.IO.Ports;
using System.Management;
using System.Runtime.InteropServices;
using System.Text.RegularExpressions;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Forms;

class BoardApp
{
    public int Id;
    public string Name;
}

class NotifyApp
{
    public string Id;
    public string Name;
    public bool Show;
    public override string ToString() { return Name == "" ? Id : Name; }   // 清單上顯示的字
}

// 指令格式在板子端的 main\remote_command.h，回應是 usb_remote 印的日誌
static class Board
{
    public const int MinBrightness = 20;
    public const int MaxBrightness = 100;
    const int ReplyTimeoutMs = 1000;
    const int OpenTimeoutMs = 5000;   // 有些 App 要載字型、掛記憶卡，開比較久
    const int ChunkSize = 48;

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

    public static void SaveSpotifyLogin(string clientId, string refreshToken)
    {
        GetBrightness();   // 先確認對面真的是這套韌體，才把憑證送出去
        // 最後附上憑證長度，中途斷掉或掉字時板子才不會存到壞的
        var command = "s" + clientId + " " + refreshToken + " " + refreshToken.Length + "\n";
        if (Request(command, "login (saved|failed)") != "saved")
            throw new InvalidOperationException("板子存登入資料失敗");
    }

    // 「桌面」不是 App，但用起來一樣，所以排在清單第一個
    static readonly BoardApp Desktop = new BoardApp { Id = 0, Name = "桌面" };

    // 清單由板子給，韌體加了新 App 這裡不用改
    public static List<BoardApp> GetApps()
    {
        var list = Request("o\n", "apps begin(.*?)usb_remote: apps end");
        var apps = new List<BoardApp> { Desktop };
        foreach (Match match in Regex.Matches(list, @"usb_remote: app (\d+) ([^\r\n\x1b]+)"))
            apps.Add(new BoardApp { Id = int.Parse(match.Groups[1].Value), Name = match.Groups[2].Value });
        return apps;
    }

    public static void OpenApp(BoardApp app)
    {
        var command = app == Desktop ? "h" : "o" + app.Id + "\n";
        var reply = app == Desktop ? "desktop (ok|failed)" : "open " + app.Id + " (ok|failed)";
        if (Request(command, reply, OpenTimeoutMs) != "ok")
            throw new InvalidOperationException("板子打不開「" + app.Name + "」");
    }

    // 傳過手機通知的 App，由板子記著
    public static List<NotifyApp> GetNotifyApps()
    {
        var list = Request("n\n", "notify begin(.*?)usb_remote: notify end");
        var apps = new List<NotifyApp>();
        foreach (Match match in Regex.Matches(list, @"usb_remote: notify ([01]) (\S+) ([^\r\n\x1b]*)"))
            apps.Add(new NotifyApp { Show = match.Groups[1].Value == "1", Id = match.Groups[2].Value, Name = match.Groups[3].Value });
        return apps;
    }

    public static void SetNotifyApp(NotifyApp app, bool show)
    {
        if (Request("n" + (show ? "1" : "0") + app.Id + "\n", "notify set (ok|failed)") != "ok")
            throw new InvalidOperationException("板子的清單裡沒有「" + app + "」了，請重開這個視窗");
    }

    static string Request(string command, string reply, int timeoutMs = ReplyTimeoutMs)
    {
        lock (gate)
        {
            try
            {
                if (lastPort == null) lastPort = FindPort();
                return Send(lastPort, command, new Regex("usb_remote: " + reply, RegexOptions.Singleline), timeoutMs);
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
            string found = null;
            foreach (ManagementBaseObject device in devices)
            {
                var match = Regex.Match((string)device["Name"], @"\((COM\d+)\)");
                if (!match.Success) continue;
                if (found != null) throw new InvalidOperationException("接了兩塊以上的 ESP32，請只留一塊");
                found = match.Groups[1].Value;
            }
            if (found != null) return found;
        }
        throw new InvalidOperationException("找不到板子，請接上 USB");
    }

    // 每次送完就關閉連接埠，視窗開著也能燒錄、看日誌
    static string Send(string port, string command, Regex reply, int timeoutMs)
    {
        using (var serial = new SerialPort(port, 115200))
        {
            serial.DtrEnable = false;   // 這兩條線會讓板子重開，不要動
            serial.RtsEnable = false;
            serial.WriteTimeout = 500;
            serial.Encoding = System.Text.Encoding.UTF8;   // App 名稱是中文
            serial.Open();
            serial.DiscardInBuffer();
            for (var at = 0; at < command.Length; at += ChunkSize)   // 板子的接收緩衝只有 256 字元，長的分段送
            {
                if (at > 0) Thread.Sleep(10);
                serial.Write(command.Substring(at, Math.Min(ChunkSize, command.Length - at)));
            }

            var received = "";
            var clock = Stopwatch.StartNew();
            while (clock.ElapsedMilliseconds < timeoutMs)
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

// 晚上關螢幕、早上亮回原本的亮度。板子只管亮度，時間由電腦的排程決定
static class Night
{
    const int StartHour = 21;
    const int EndHour = 9;
    const int DefaultBrightness = 60;   // 跟板子開機的預設亮度一樣
    const int Tries = 10;
    const int RetryMs = 30000;          // 電腦剛喚醒時，板子可能還在開機
    static readonly string savedFile = Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "BoardRemote", "day-brightness.txt");

    public static void Apply()
    {
        for (var attempt = 1; ; attempt++)
        {
            try
            {
                ApplyOnce();
                return;
            }
            catch (Exception)
            {
                if (attempt == Tries) throw;
                Thread.Sleep(RetryMs);
            }
        }
    }

    static void ApplyOnce()
    {
        var hour = DateTime.Now.Hour;   // 每次重試都重看，等到跨過 9 點也不會弄反
        var night = hour >= StartHour || hour < EndHour;
        var current = Board.GetBrightness();
        if (night && current > 0)
        {
            Directory.CreateDirectory(Path.GetDirectoryName(savedFile));
            File.WriteAllText(savedFile, current.ToString());
            Board.SetBrightness(0);
        }
        else if (!night && current == 0)
        {
            Board.SetBrightness(LoadDayBrightness());
        }
    }

    static int LoadDayBrightness()
    {
        int percent;
        if (!File.Exists(savedFile) || !int.TryParse(File.ReadAllText(savedFile), out percent)
            || percent < Board.MinBrightness || percent > Board.MaxBrightness) return DefaultBrightness;
        return percent;
    }
}

// 勾選哪些 App 的手機通知要跳到板子上，一勾就送出
class NotifyForm : Form
{
    readonly CheckedListBox list = new CheckedListBox();
    readonly Label status = new Label();
    bool busy;      // 正在送一個勾選，一次只送一個
    bool loading;   // 正在讀板子的清單，這時仍可以勾
    int changes;    // 勾過幾次
    bool filling;   // 正在把板子的狀態填進勾選框，不要再送回去

    public NotifyForm()
    {
        SuspendLayout();
        AutoScaleDimensions = new SizeF(96F, 96F);
        AutoScaleMode = AutoScaleMode.Dpi;
        Text = "通知過濾";
        ClientSize = new Size(340, 420);
        FormBorderStyle = FormBorderStyle.FixedDialog;
        MaximizeBox = false;
        MinimizeBox = false;
        ShowInTaskbar = false;
        StartPosition = FormStartPosition.CenterParent;
        BackColor = RemoteForm.Back;
        Font = new Font("Microsoft JhengHei UI", 9F);

        var hint = new Label();
        hint.SetBounds(16, 10, 308, 40);
        hint.ForeColor = RemoteForm.Dim;
        hint.Text = "打勾的才會跳到板子上。\n手機上傳過通知的 App 才會列出來。";
        Controls.Add(hint);

        list.SetBounds(16, 58, 308, 312);
        list.Font = new Font("Microsoft JhengHei UI", 13F);
        list.BackColor = RemoteForm.Face;
        list.ForeColor = Color.White;
        list.BorderStyle = BorderStyle.None;
        list.CheckOnClick = true;
        list.IntegralHeight = false;
        list.AccessibleName = "要跳通知的 App";
        list.ItemCheck += OnItemCheck;
        Controls.Add(list);

        status.SetBounds(16, 376, 308, 36);
        status.ForeColor = RemoteForm.Dim;
        status.TextAlign = ContentAlignment.MiddleLeft;
        Controls.Add(status);
        ResumeLayout(false);
    }

    // 打開或切回來時重讀，在板子上改過、有新的 App 都會跟上
    protected override async void OnActivated(EventArgs e)
    {
        base.OnActivated(e);
        if (loading) return;
        loading = true;
        try
        {
            List<NotifyApp> apps;
            int before;
            do   // 讀的時候使用者勾了別的，讀到的可能是舊的，重讀
            {
                while (busy) await Task.Delay(20);
                before = changes;
                apps = await Task.Run(() => Board.GetNotifyApps());
            } while (changes != before);
            if (IsDisposed) return;
            var top = list.TopIndex;
            filling = true;
            list.BeginUpdate();
            list.Items.Clear();
            foreach (var app in apps) list.Items.Add(app, app.Show);
            list.EndUpdate();
            filling = false;
            if (top > 0 && top < apps.Count) list.TopIndex = top;
            status.Text = apps.Count == 0 ? "還沒有 App 傳過通知" : "";
        }
        catch (Exception error)
        {
            if (!IsDisposed) status.Text = error.Message;
        }
        finally
        {
            loading = false;
        }
    }

    async void OnItemCheck(object sender, ItemCheckEventArgs e)
    {
        if (filling) return;
        if (busy)
        {
            e.NewValue = e.CurrentValue;   // 上一個還沒送完，這次不算
            return;
        }
        busy = true;
        ++changes;
        var index = e.Index;
        var show = e.NewValue == CheckState.Checked;
        var app = (NotifyApp)list.Items[index];
        try
        {
            await Task.Run(() => Board.SetNotifyApp(app, show));
            if (!IsDisposed) status.Text = "「" + app + (show ? "」會跳通知" : "」不會跳通知");
        }
        catch (Exception error)
        {
            if (IsDisposed) return;
            filling = true;
            list.SetItemChecked(index, !show);   // 沒送成功，勾選改回來
            filling = false;
            status.Text = error.Message;
        }
        finally
        {
            busy = false;
        }
    }
}

class RemoteForm : Form
{
    public static readonly Color Back = Color.FromArgb(0x15, 0x18, 0x1E);
    public static readonly Color Face = Color.FromArgb(0x2B, 0x31, 0x3C);
    static readonly Color Lit = Color.FromArgb(0x3D, 0x7E, 0xFF);
    public static readonly Color Dim = Color.FromArgb(0xAE, 0xB6, 0xC2);

    const int AppColumns = 4;
    const int AppWidth = 84;
    const int AppHeight = 96;
    const int AppIcon = 56;

    readonly Label status = new Label();
    readonly Label brightnessText = new Label();
    readonly TrackBar brightness = new TrackBar();
    readonly FlowLayoutPanel apps = new FlowLayoutPanel();
    string shownApps = "";   // 目前畫出來的清單，一樣就不重畫
    bool opening;
    readonly Button login = new Button();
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
        ClientSize = new Size(272 + AppColumns * AppWidth + 16, 460);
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

        apps.SetBounds(272, 12, AppColumns * AppWidth + 4, 436);
        apps.AutoScroll = true;   // App 多到放不下時可以捲
        Controls.Add(apps);

        var notify = new Button();
        AddWideButton(notify, "通知過濾", 332);
        notify.Click += delegate { using (var form = new NotifyForm()) form.ShowDialog(this); };
        AddWideButton(login, "登入 Spotify（歌詞用）", 372);
        login.Click += async delegate { await LoginAsync(); };

        AddLabel(status, 12, 410, 248, 44, ContentAlignment.MiddleCenter);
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

    void AddWideButton(Button button, string text, int y)
    {
        button.SetBounds(16, y, 240, 32);
        button.Text = text;
        button.ForeColor = Color.White;
        button.BackColor = Face;
        button.FlatStyle = FlatStyle.Flat;
        button.FlatAppearance.BorderSize = 0;
        button.TabStop = false;
        Controls.Add(button);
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

    async Task OpenAppAsync(Button button, BoardApp app)
    {
        if (opening) return;
        opening = true;
        button.BackColor = Lit;
        status.Text = "打開「" + app.Name + "」中";
        try
        {
            await Task.Run(() => Board.OpenApp(app));
            status.Text = "已打開「" + app.Name + "」";
        }
        catch (Exception error)
        {
            status.Text = error.Message;
        }
        finally
        {
            button.BackColor = Back;
            opening = false;
        }
    }

    void ShowApps(List<BoardApp> list)
    {
        var key = string.Join("\n", list.ConvertAll(app => app.Id + " " + app.Name));
        if (opening || key == shownApps) return;
        shownApps = key;
        apps.SuspendLayout();
        while (apps.Controls.Count > 0) apps.Controls[0].Dispose();
        foreach (var app in list) apps.Controls.Add(MakeAppButton(app));
        apps.ResumeLayout();
    }

    // 圖示在上、名稱在下，跟板子的桌面一樣。視窗開好後才加的，要自己照螢幕縮放比例算大小
    Button MakeAppButton(BoardApp app)
    {
        var scale = apps.Width / (float)(AppColumns * AppWidth + 4);
        var button = new Button();
        button.Size = new Size((int)(AppWidth * scale), (int)(AppHeight * scale));
        button.Margin = Padding.Empty;
        button.Text = app.Name;
        button.TextAlign = ContentAlignment.BottomCenter;
        button.ImageAlign = ContentAlignment.TopCenter;
        button.Image = LoadIcon(app.Name, (int)(AppIcon * scale));
        button.ForeColor = Color.White;
        button.BackColor = Back;
        button.FlatStyle = FlatStyle.Flat;
        button.FlatAppearance.BorderSize = 0;
        button.FlatAppearance.MouseOverBackColor = Face;
        button.FlatAppearance.MouseDownBackColor = Lit;
        button.TabStop = false;
        button.Click += async delegate { await OpenAppAsync(button, app); };
        return button;
    }

    // 沒有圖示的新 App 回傳 null，只顯示名稱，一樣可以點
    static Image LoadIcon(string name, int size)
    {
        using (var stream = typeof(RemoteForm).Assembly.GetManifestResourceStream(name + ".png"))
        {
            if (stream == null) return null;
            var icon = new Bitmap(size, size);
            using (var source = Image.FromStream(stream))
            using (var canvas = Graphics.FromImage(icon))
            {
                canvas.InterpolationMode = System.Drawing.Drawing2D.InterpolationMode.HighQualityBicubic;
                canvas.PixelOffsetMode = System.Drawing.Drawing2D.PixelOffsetMode.HighQuality;
                canvas.DrawImage(source, 0, 0, size, size);
            }
            return icon;
        }
    }

    async Task LoginAsync()
    {
        var clientId = Microsoft.VisualBasic.Interaction.InputBox(
            "貼上 Spotify 開發者網站的 Client ID（不是 Client secret）：", "登入 Spotify", SpotifyLogin.LoadClientId()).Trim();
        if (clientId == "") return;
        if (!SpotifyLogin.IsClientId(clientId))
        {
            status.Text = "Client ID 應該是 32 個英文數字";
            return;
        }
        login.Enabled = false;
        status.Text = "請在瀏覽器按同意";
        try
        {
            SpotifyLogin.SaveClientId(clientId);
            await Task.Run(() => Board.GetBrightness());   // 板子沒接好就先講，不要讓人白登入一次
            await Task.Run(() => Board.SaveSpotifyLogin(clientId, SpotifyLogin.GetRefreshToken(clientId)));
            status.Text = "登入完成，打開板子上的「歌詞」";
        }
        catch (Exception error)
        {
            status.Text = error.Message;
        }
        finally
        {
            login.Enabled = true;
            Activate();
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
            if (!opening) ShowApps(await Task.Run(() => Board.GetApps()));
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
                 && (percent == 0 || (percent >= Board.MinBrightness && percent <= Board.MaxBrightness)))
        {
            Board.SetBrightness(percent);
        }
        else if (command == "night" && args.Length == 1)
        {
            Night.Apply();
        }
        else if (command == "open" && args.Length == 2)
        {
            var app = Board.GetApps().Find(item => item.Name == args[1]);
            if (app == null) throw new ArgumentException("板子上沒有「" + args[1] + "」");
            Board.OpenApp(app);
        }
        else
        {
            throw new ArgumentException("用法：up、down、left、right、brightness 20 到 100（0＝全黑）、night，或 open App名稱");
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
