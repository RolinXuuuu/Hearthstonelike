using static Ember.Presentation.Palette;
using Ember.Presentation;
using Godot;

namespace Ember.UI;

internal sealed partial class CardRenderer
{
    readonly Dictionary<int,AtlasTexture> cameos=[];

    // One lighting pass for the whole class picker and all later history rows.
    void CastCameos() {
        const int columns=4,size=208;
        const float pitch=4.48f;
        int rows=(Leaders.Count+columns-1)/columns;
        var atlas=new SubViewport{Name="Cameos",Size=new(size*columns,size*rows),TransparentBg=true,
            GuiDisableInput=true,OwnWorld3D=true,Msaa3D=Viewport.Msaa.Msaa2X,
            RenderTargetUpdateMode=SubViewport.UpdateMode.Once};
        root.AddChild(atlas);
        atlas.AddChild(new Camera3D{Projection=Camera3D.ProjectionType.Orthogonal,Size=pitch*rows,
            Position=Vector3.Back*12,Current=true});
        Foundry.Light(atlas).ShadowEnabled=false;
        int index=0;
        foreach(int id in Leaders.Keys) {
            int x=index%columns,y=index/columns;
            var hero=Foundry.Mount(atlas,$"Warden{id}",Foundry.Alloy());
            hero.Position=new((x-(columns-1)*.5f)*pitch,((rows-1)*.5f-y)*pitch,0);
            hero.RotationDegrees=new(-4,9,0);
            cameos.Add(id,new AtlasTexture{Atlas=atlas.GetTexture(),Region=new(x*size,y*size,size,size),FilterClip=true});
            index++;
        }
    }

    public void Cameo(int faction,float x,float y,float size,Control? parent=null) {
        if(cameos.Count==0)CastCameos();
        var rim=ui.Group(x,y,size,size,parent);
        rim.Name=$"Portrait{faction}";
        ui.Plate(0,0,size,size,Suit(faction),rim,0,Math.Max(2,size*.05f),true,Accent(faction));
        Stamp(cameos[faction],0,0,size,size,rim);
    }
}
