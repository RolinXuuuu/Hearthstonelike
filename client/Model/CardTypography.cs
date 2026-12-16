namespace Ember.Model;

public static class CardTypography
{
    static bool CanWrap(string text,int i) {
        if(i==text.Length)return true;
        char left=text[i-1],right=text[i];
        if(char.IsLowSurrogate(right) || "，：；。、！？）》”/%".Contains(right) || "（《“/+−-".Contains(left))return false;
        if(char.IsDigit(left) && (char.IsDigit(right) || "点张费个只次层".Contains(right)))return false;
        return !char.IsAsciiLetter(left) || !char.IsAsciiLetter(right);
    }

    // Minimize the number of lines first, then balance line lengths and prefer phrase boundaries.
    public static string Wrap(string text,float width,Func<string,float> measure) {
        if(text.Contains('\n'))return string.Join('\n',text.Split('\n').Select(s=>Wrap(s,width,measure)));
        if(text.Length==0 || measure(text)<=width)return text;
        int n=text.Length;
        var cost=new float[n+1];var next=new int[n+1];
        for(int i=n-1;i>=0;i--) {
            cost[i]=float.PositiveInfinity;
            if(i>0 && !CanWrap(text,i))continue;
            for(int end=i+1;end<=n;end++) {
                if(!CanWrap(text,end))continue;
                float length=measure(text[i..end]);
                if(length>width)break;
                if(!float.IsFinite(cost[end]))continue;
                float empty=1-length/width;
                float penalty=end==n || "，：；。！".Contains(text[end-1])?0:.075f;
                float score=cost[end]+10+empty*empty+penalty;
                if(score<cost[i]){cost[i]=score;next[i]=end;}
            }
        }
        if(!float.IsFinite(cost[0]))return text;
        var lines=new List<string>();
        for(int i=0;i<n;i=next[i])lines.Add(text[i..next[i]]);
        return string.Join('\n',lines);
    }
}
