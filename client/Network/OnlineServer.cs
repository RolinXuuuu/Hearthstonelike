using System.Net.Http;
using System.Security.Cryptography.X509Certificates;

namespace Ember.Network;

internal static class OnlineServer
{
    const string Host="101.201.29.204";
    public const string Player="https://"+Host;
    public static readonly Uri Game=new("wss://"+Host);

    public static string Certificate {
        get {
            using var stream=typeof(OnlineServer).Assembly.GetManifestResourceStream("emberfall-ca.crt")
                ?? throw new InvalidDataException("找不到联机服证书");
            using var reader=new StreamReader(stream);
            return reader.ReadToEnd();
        }
    }

    // 只为内置数据服设置信任根；主机名、有效期和服务端用途仍由 TLS 校验。
    public static HttpClient CreatePlayerClient(string endpoint) {
        var handler=new SocketsHttpHandler{AllowAutoRedirect=false};
        if(new Uri(endpoint)==new Uri(Player)) {
            handler.SslOptions.CertificateChainPolicy=new X509ChainPolicy {
                TrustMode=X509ChainTrustMode.CustomRootTrust,
                CustomTrustStore={X509Certificate2.CreateFromPem(Certificate)},
                ApplicationPolicy={new("1.3.6.1.5.5.7.3.1")},
                RevocationMode=X509RevocationMode.NoCheck,
                DisableCertificateDownloads=true
            };
        }
        return new HttpClient(handler){Timeout=TimeSpan.FromSeconds(8)};
    }
}
