using Ember.Model;
using Ember.Wire;
using System.Net.Http;
using System.Net.Http.Json;
using System.Text.Json;

namespace Ember.Network;

internal sealed class PlayerError(string code):Exception(code)
{
    public string Code { get; } = code;
}

internal sealed class PlayerApi : IDisposable
{
    HttpClient? http;
    string endpoint="",token="";
    record Auth(string Token,Profile Profile);
    record Entry(string Ticket);
    record Failure(string Error);

    public static bool Secure(string address,bool socket=false) =>
        Uri.TryCreate(address,UriKind.Absolute,out var uri) && uri.UserInfo=="" && uri.Fragment=="" && uri.Query=="" &&
        (uri.Scheme==(socket?"wss":"https") || (uri.IsLoopback && uri.Scheme==(socket?"ws":"http")));

    async Task<T> Send<T>(HttpMethod method,string path,object? body=null) where T:class {
        using var request=new HttpRequestMessage(method,endpoint+"/v1/"+path);
        if(token!="") request.Headers.Authorization=new("Bearer",token);
        if(body!=null)request.Content=JsonContent.Create(body);
        http??=OnlineServer.CreatePlayerClient(endpoint);
        using var reply=await http.SendAsync(request);
        if(!reply.IsSuccessStatusCode)throw new PlayerError((await reply.Content.ReadFromJsonAsync<Failure>())?.Error??"SERVER");
        var result=await reply.Content.ReadFromJsonAsync<T>()??throw new JsonException();
        var profile=result is Auth auth ? auth.Profile : result as Profile;
        if(profile!=null && profile.RosterVersion!=Catalogue.BuiltIn.RosterVersion)
            throw new PlayerError("ROSTER_MISMATCH");
        return result;
    }
    public async Task<Profile> Login(string url,string username,string password,bool register) {
        if(!Secure(url))throw new PlayerError("URL");
        url=url.TrimEnd('/');
        if(endpoint!=url){http?.Dispose();http=null;endpoint=url;}
        token="";
        var auth=await Send<Auth>(HttpMethod.Post,register?"register":"login",new{username,password});
        if(string.IsNullOrEmpty(auth.Token))throw new JsonException();
        token=auth.Token;
        return auth.Profile;
    }
    public Task<object> Logout()=>Send<object>(HttpMethod.Delete,"sessions/current");
    public void Forget()=>token="";
    public Task<Profile> Refresh()=>Send<Profile>(HttpMethod.Get,"me");
    public Task<Profile> Purchase(int id,int target)=>Send<Profile>(HttpMethod.Post,"shop/purchases",
        id==0?new{allFree=true}:new{cardId=id,target});
    public Task<Profile> Save(Deck? original,Deck? draft) {
        if(original==null && draft!=null)return Send<Profile>(HttpMethod.Post,"me/decks",new{draft.Name,draft.Faction,draft.Cards});
        ArgumentNullException.ThrowIfNull(original);
        var path="me/decks/"+original.Id;
        if(draft==null)return Send<Profile>(HttpMethod.Delete,path+"?revision="+original.Revision);
        return Send<Profile>(HttpMethod.Put,path,draft with{Id=original.Id,Revision=original.Revision});
    }
    public async Task<string> Ticket(Op op,string room,Deck deck) {
        var entry=await Send<Entry>(HttpMethod.Post,"match-tickets",new{op=(int)op,room,deckId=deck.Id,deck.Revision,Catalogue.BuiltIn.RosterVersion});
        if(string.IsNullOrEmpty(entry.Ticket))throw new JsonException();
        return entry.Ticket;
    }
    public Task<MatchPage> History(string cursor)=>Send<MatchPage>(HttpMethod.Get,"me/matches?cursor="+Uri.EscapeDataString(cursor));
    public void Dispose()=>http?.Dispose();
}
