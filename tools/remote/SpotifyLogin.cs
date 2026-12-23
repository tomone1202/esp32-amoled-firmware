// 登入 Spotify：開瀏覽器讓使用者同意，拿到登入憑證（refresh token）。
// 用 PKCE，不需要 Client secret。憑證只在記憶體裡，送進板子後電腦不留。
using System;
using System.Diagnostics;
using System.IO;
using System.Net;
using System.Net.Sockets;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;

static class SpotifyLogin
{
    const int Port = 8888;
    const string RedirectUri = "http://127.0.0.1:8888/callback";   // 要跟 Spotify 網站上填的一模一樣
    const string Scope = "user-read-currently-playing";            // 只能看目前播什麼
    const int WaitForUserMs = 180000;

    static readonly string clientIdFile = Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "BoardRemote", "spotify-client-id.txt");

    // Client ID 不是密碼，記下來下次不用再貼
    public static string LoadClientId()
    {
        return File.Exists(clientIdFile) ? File.ReadAllText(clientIdFile).Trim() : "";
    }

    public static void SaveClientId(string clientId)
    {
        Directory.CreateDirectory(Path.GetDirectoryName(clientIdFile));
        File.WriteAllText(clientIdFile, clientId);
    }

    public static bool IsClientId(string text)
    {
        return Regex.IsMatch(text, "^[0-9a-f]{32}$");
    }

    public static string GetRefreshToken(string clientId)
    {
        var verifier = RandomText(64);
        var state = RandomText(16);
        string challenge;
        using (var sha = SHA256.Create())
        {
            challenge = Base64Url(sha.ComputeHash(Encoding.ASCII.GetBytes(verifier)));
        }

        var listener = new TcpListener(IPAddress.Loopback, Port);
        listener.Start();
        try
        {
            Process.Start("https://accounts.spotify.com/authorize?response_type=code&client_id=" + clientId +
                "&scope=" + Scope + "&redirect_uri=" + Uri.EscapeDataString(RedirectUri) + "&state=" + state +
                "&code_challenge_method=S256&code_challenge=" + challenge);
            return Exchange(clientId, WaitForCode(listener, state), verifier);
        }
        finally
        {
            listener.Stop();
        }
    }

    static string WaitForCode(TcpListener listener, string state)
    {
        var clock = Stopwatch.StartNew();
        while (clock.ElapsedMilliseconds < WaitForUserMs)
        {
            if (!listener.Pending())
            {
                System.Threading.Thread.Sleep(100);
                continue;
            }
            using (var client = listener.AcceptTcpClient())
            {
                client.ReceiveTimeout = 2000;
                var target = ReadTarget(client);
                if (target == null || !target.StartsWith("/callback?"))   // 瀏覽器順便要的圖示之類
                {
                    Reply(client, "404 Not Found", "");
                    continue;
                }
                if (Query(target, "state") != state)   // 不是這次登入開出去的，不理
                {
                    Reply(client, "400 Bad Request", "這不是目前的登入，請回到板子遙控重新登入。");
                    continue;
                }
                var code = Query(target, "code");
                Reply(client, "200 OK", code != "" ? "登入完成，可以關掉這一頁。" : "沒有同意登入，可以關掉這一頁。");
                if (code == "") throw new InvalidOperationException("Spotify 沒有同意登入");
                return code;
            }
        }
        throw new TimeoutException("等太久沒有登入，請再按一次");
    }

    static string ReadTarget(TcpClient client)
    {
        try
        {
            var reader = new StreamReader(client.GetStream(), Encoding.ASCII);
            var parts = (reader.ReadLine() ?? "").Split(' ');
            string line;
            while ((line = reader.ReadLine()) != null && line != "") { }   // 標頭讀完再回，瀏覽器才不會顯示斷線
            return parts.Length == 3 && parts[0] == "GET" ? parts[1] : null;
        }
        catch (IOException)
        {
            return null;   // 瀏覽器先開好但沒用到的連線
        }
    }

    static void Reply(TcpClient client, string status, string message)
    {
        var body = Encoding.UTF8.GetBytes("<!doctype html><meta charset=utf-8><title>板子遙控</title>" +
            "<body style='font:20px sans-serif;margin:20vh auto;text-align:center'>" + message);
        var head = Encoding.ASCII.GetBytes("HTTP/1.1 " + status + "\r\nContent-Type: text/html; charset=utf-8\r\n" +
            "Content-Length: " + body.Length + "\r\nConnection: close\r\n\r\n");
        try
        {
            client.GetStream().Write(head, 0, head.Length);
            client.GetStream().Write(body, 0, body.Length);
        }
        catch (IOException) { }   // 頁面沒顯示出來不影響登入
    }

    static string Query(string target, string name)
    {
        var match = Regex.Match(target, "[?&]" + name + "=([^&]*)");
        return match.Success ? Uri.UnescapeDataString(match.Groups[1].Value) : "";
    }

    static string Exchange(string clientId, string code, string verifier)
    {
        ServicePointManager.SecurityProtocol |= SecurityProtocolType.Tls12;
        using (var web = new WebClient())
        {
            web.Headers[HttpRequestHeader.ContentType] = "application/x-www-form-urlencoded";
            var form = "grant_type=authorization_code&client_id=" + clientId + "&code=" + Uri.EscapeDataString(code) +
                "&redirect_uri=" + Uri.EscapeDataString(RedirectUri) + "&code_verifier=" + verifier;
            var match = Regex.Match(web.UploadString("https://accounts.spotify.com/api/token", form),
                "\"refresh_token\"\\s*:\\s*\"([^\"\\s]+)\"");
            if (!match.Success) throw new InvalidOperationException("Spotify 沒有給登入憑證");
            return match.Groups[1].Value;
        }
    }

    static string RandomText(int bytes)
    {
        var data = new byte[bytes];
        using (var random = RandomNumberGenerator.Create()) random.GetBytes(data);
        return Base64Url(data);
    }

    static string Base64Url(byte[] data)
    {
        return Convert.ToBase64String(data).TrimEnd('=').Replace('+', '-').Replace('/', '_');
    }
}
