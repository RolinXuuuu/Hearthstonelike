using Ember.Wire;

namespace Ember.Precheck;

public static class BattleChecks
{
    // Versions restart at each deal. Only the result actually on screen owns the rematch button.
    public static bool CanRepeat(Op? mode,View? shown,View result,bool busy) =>
        mode==Op.Bot && !busy && result.Phase=="over" && ReferenceEquals(shown,result);

    public static bool Ready(View? shown,View? latest,bool waiting,bool busy) =>
        !waiting && !busy && shown!=null && shown.Phase!="over" && shown.Version==latest?.Version;

    // Concede is an out-of-turn action, deliberately absent from View.Legal.
    public static bool CanSubmit(View? shown,View? latest,bool waiting,bool busy,Command cmd) =>
        Ready(shown,latest,waiting,busy) && (cmd.Kind==Kind.Concede || latest!.Legal.Contains(cmd));

    public static List<Command> Moves(View view,Kind kind,int source=0) =>
        view.Legal.Where(c=>c.Kind==kind && c.Source==source).ToList();

    public static Command? Target(IEnumerable<Command> moves,int id) => moves.FirstOrDefault(c=>c.Target==id);

    // Hit-testing uses the original row, not the moving pieces in the preview.
    public static float SlotX(int index,int count)=>800+157*(index-(count-1)*.5f);
    public static int Insertion(float x,float y,int count) {
        if(count is <0 or >=7 || x is <188 or >1360 || y is <392 or >604)return -1;
        int pos=0;
        while(pos<count && x>=SlotX(pos,count))pos++;
        return pos;
    }

    public static List<Command> AtPosition(IEnumerable<Command> moves,int instance,int position)=>
        moves.Where(c=>c.Kind==Kind.Play && c.Instance==instance && c.Position==position).ToList();

    public static bool Highlight(View view,int id) => view.Legal.Any(c=>
        (c.Kind is Kind.Attack or Kind.Activate) && c.Source==id || c.Kind==Kind.Choose && c.Target==id);
}
