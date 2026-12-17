using static Ember.Presentation.Palette;
using static Ember.UI.UiCanvas;
using Ember.Model;
using Godot;

namespace Ember.UI;

internal sealed class HistoryPage(UiCanvas ui,UiPages pages,CardRenderer prints,Action home,Action<string,int> load)
{
    readonly List<string> cursors=[""];

    public void Show(MatchPage data,int page) {
        pages.Screen("history");
        ui.RectAt(0,0,1600,900,new Color("131021a5"));
        ui.Tool("arrow-left","返回",34,21,61,home);
        ui.Text("对局记录",120,12,366,76,40,Gold,align:HorizontalAlignment.Left,face:ui.Fonts.Title,outline:4);
        ui.Tool("rotate-ccw","刷新",1494,21,61,()=>load("",0));
        if(page==0)cursors.RemoveRange(1,cursors.Count-1);
        if(data.Next!="" && page+1==cursors.Count)cursors.Add(data.Next);
        var headings=new[]{"结果","套牌","对手","回合","结束方式","结束时间"};
        int[] x=[90,252,603,997,1120,1292,1510];
        for(int i=0;i<headings.Length;i++)ui.Text(headings[i],x[i],98,x[i+1]-x[i],54,20,Gold,face:ui.Fonts.Bold,outline:4);
        if(data.Items.Count==0)ui.Text("暂无对局记录",400,374,800,112,36,Dim,face:ui.Fonts.Title,outline:5);
        int y=156;
        foreach(var row in data.Items) {
            var (result,tint)=row.Outcome switch {"win"=>("胜利",Jade),"draw"=>("平局",Dim),_=>("落败",Coral)};
            ui.Plate(85,y,1430,69,Ink,cut:11,lip:2);
            ui.Text(result,x[0],y,162,69,26,tint,face:ui.Fonts.Bold);
            prints.Cameo(row.Faction,x[1]+10,y+8,53);
            ui.Text(row.Deck,x[1]+75,y,270,69,20,Ivory,align:HorizontalAlignment.Left);
            prints.Cameo(row.OpponentFaction,x[2]+5,y+8,53);
            ui.Text(row.Opponent==""?"陪练 · "+Leaders[row.OpponentFaction]:row.Opponent,x[2]+72,y,317,69,19,Ivory,align:HorizontalAlignment.Left);
            ui.Text($"{row.Turns}",x[3],y,123,69,23,Gold,face:ui.Fonts.Digits);
            ui.Text(row.Reason switch {"disconnect"=>"断线","concede"=>"认输",_=>"正常结束"},x[4],y,172,69,20,Dim);
            ui.Text(DateTimeOffset.FromUnixTimeSeconds(row.Finished).ToLocalTime().ToString("yyyy-MM-dd HH:mm"),x[5],y,218,69,18,Dim);
            y+=78;
        }
        pages.Note=ui.Text("",65,804,553,62,19,Coral,face:ui.Fonts.Bold);
        Disable(ui.Tool("chevron-left","上一页",648,809,57,()=>load(cursors[page-1],page-1)),page==0);
        Disable(ui.Tool("chevron-right","下一页",895,809,57,()=>load(data.Next,page+1)),data.Next=="");
        ui.Text($"第 {page+1} 页",709,809,182,57,22,Ivory,face:ui.Fonts.Bold,outline:4);
    }
}
