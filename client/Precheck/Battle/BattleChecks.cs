using Ember.Wire;

namespace Ember.Precheck;

public static class BattleChecks
{
    public static bool Ready(View? shown,View? latest,bool waiting,bool busy) =>
        !waiting && !busy && shown!=null && shown.Phase!="over" && shown.Version==latest?.Version;

    // Concede is an out-of-turn action, deliberately absent from View.Legal.
    public static bool CanSubmit(View? shown,View? latest,bool waiting,bool busy,Command cmd) =>
        Ready(shown,latest,waiting,busy) && (cmd.Kind==Kind.Concede || latest!.Legal.Contains(cmd));

    public static List<Command> Moves(View view,Kind kind,int source=0) =>
        view.Legal.Where(c=>c.Kind==kind && c.Source==source).ToList();

    public static Command? Target(IEnumerable<Command> moves,int id) => moves.FirstOrDefault(c=>c.Target==id);

    public static bool Highlight(View view,int id) => view.Legal.Any(c=>
        (c.Kind is Kind.Attack or Kind.Activate) && c.Source==id || c.Kind==Kind.Choose && c.Target==id);
}
