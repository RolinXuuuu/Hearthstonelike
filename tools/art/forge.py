"""Blender 5.3. Editable, vertex-painted tabletop miniatures and scenery.

Author in camera coordinates (X right, Y up, Z towards player). All exports
share the same origin, scale and neutral pose. Rebuild using build.ps1.
"""
import math
import sys
from pathlib import Path
from math import cos, sin, pi, tau
import bpy
from mathutils import Vector

ROOT = Path(__file__).resolve().parents[2]
MODELS = ROOT / 'client/Media/Models'
ONLY = set(sys.argv[sys.argv.index('--')+1:]) if '--' in sys.argv else set()
GOLD, PALE, INK, DARK, WOOD = 'e9a34c', 'ffedb0', '22182b', '472337', '955032'


def xyz(p):
    return (p[0], -p[2], p[1])


def rgb(hex_color, light=1):
    return (*[min(1, (int(hex_color[i:i+2], 16)/255)**2.2 * light) for i in (0,2,4)],1)


class Sculpture:
    def __init__(self):
        self.verts, self.faces, self.paint, self.groups = [], [], [], {}
        self.bone = 'Chest'

    def rings(self, rings, color, tilt=0, pivot=(0,0), caps=True):
        n = len(rings[0])
        start = len(self.verts)
        for j,ring in enumerate(rings):
            for i,(x,y,z) in enumerate(ring):
                if tilt:
                    a,b = x-pivot[0],y-pivot[1]
                    x,y = pivot[0]+a*cos(tilt)-b*sin(tilt),pivot[1]+b*cos(tilt)+a*sin(tilt)
                self.groups.setdefault(self.bone,[]).append(len(self.verts))
                self.verts.append(xyz((x,y,z)))
                self.paint.append(rgb(color, .65+.5*j/(len(rings)-1)+.10*cos(tau*i/n+2.1)))
                if j:
                    p = start+j*n+i
                    q = start+j*n+(i+1)%n
                    self.faces.append((p-n,p,q,q-n))
        if caps:
            self.faces.extend([tuple(range(start,start+n)),tuple(reversed(range(len(self.verts)-n,len(self.verts))))])

    def oval(self,x,y,z,w,h,d,color,tilt=0,n=12,l=7):
        rings=[]
        for j in range(l+1):
            a=(j/l-.5)*3.12
            rings.append([(x+w*cos(a)*cos(tau*i/n),y+h*sin(a),z+d*cos(a)*sin(tau*i/n)) for i in range(n)])
        self.rings(rings,color,tilt,(x,y))

    def cone(self,x,y,z,w,h,r,color,tilt=0,n=10,depth=1):
        self.rings([[(x+k*cos(tau*i/n),y+dy,z+depth*k*sin(tau*i/n)) for i in range(n)]
                    for k,dy in ((w,-h/2),(r,h/2))],color,tilt,(x,y))

    def plaque(self,x,y,z,w,h,d,c,color,angle=0):
        # Octagonal unwrapped bevel: rear, lip, inset face.
        rings=[]
        for offset,k in ((-d/2,0),(d*.12,0),(d/2,min(d*.45,w*.15,h*.15))):
            a,b=w/2-k,h/2-k
            t=min(a*.98,b*.98,c)
            rings.append([(x+u,y+v,z+offset) for u,v in ((-a+t,-b),(-a,-b+t),(-a,b-t),(-a+t,b),
                                                             (a-t,b),(a,b-t),(a,-b+t),(a-t,-b))])
        self.rings(rings,color,angle,(x,y))

    def hoop(self,x,y,z,r,t,color,sides=48,arc=tau,offset=0,ratio=1):
        rings=[]
        for i in range(sides+1):
            a=offset+arc*i/sides
            rings.append([(x+(r+t*cos(b))*cos(a),y+ratio*(r+t*cos(b))*sin(a),z+t*sin(b))
                          for b in (0,pi/2,pi,pi*1.5)])
        self.rings(rings,color,caps=False)

    def gem(self,x,y,z,r,color,angle=0):
        self.oval(x,y,z,r*.74,r,r*.55,color,angle,5,2)

    def make(self,name):
        mesh=bpy.data.meshes.new(name)
        mesh.from_pydata(self.verts,[],self.faces)
        mesh.update()
        obj=bpy.data.objects.new(name,mesh)
        bpy.context.collection.objects.link(obj)
        colors=mesh.color_attributes.new('Paint','BYTE_COLOR','POINT')
        for elem,tint in zip(colors.data,self.paint):
            elem.color=tint
        mat=bpy.data.materials.new('Glaze')
        mat.use_nodes=True
        mat.use_backface_culling=False
        tree=mat.node_tree
        node=tree.nodes.new('ShaderNodeVertexColor')
        node.layer_name='Paint'
        tree.links.new(node.outputs[0],tree.nodes.get('Principled BSDF').inputs['Base Color'])
        mesh.materials.append(mat)
        return obj


def export(name, shape, folder, rig=None):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version=0
    scene=bpy.context.scene
    scene.render.fps=30
    scene.frame_start=0
    scene.frame_end=60
    obj=shape.make(name)
    if rig:
        animate(obj,shape,rig)
    source=ROOT/'art'/folder/(name+'.blend')
    source.parent.mkdir(parents=True,exist_ok=True)
    models=MODELS/folder
    models.mkdir(parents=True,exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=str(source),compress=True)
    bpy.ops.export_scene.gltf(filepath=str(models/(name+'.glb')),export_format='GLB',
        export_animations=bool(rig), export_animation_mode='ACTIONS',export_vertex_color='ACTIVE',
        export_force_sampling=True,export_anim_single_armature=True,export_frame_step=2,
        export_yup=True,export_normals=True,export_materials='EXPORT')


def animate(obj,shape,rig):
    skeleton=bpy.data.armatures.new(rig)
    actor=bpy.data.objects.new('Rig',skeleton)
    bpy.context.collection.objects.link(actor)
    bpy.context.view_layer.objects.active=actor
    bpy.ops.object.mode_set(mode='EDIT')
    bones=skeleton.edit_bones
    def bone(name,parent,x,y,z):
        b=bones.new(name)
        b.head=xyz((x,y,z))
        b.tail=b.head+Vector((0,0,.16))
        if parent:
            b.parent=bones[parent]
    bone('Root',None,0,0,0)
    bone('Chest','Root',0,.58,0)
    bone('Head','Chest',0,1.09,0)
    bone('Impact','Chest',0,.91,.22)
    for sign,side in ((-1,'L'),(1,'R')):
        bone('Arm'+side,'Chest',sign*.31,.99,0)
        bone('Hand'+side,'Arm'+side,sign*.46,.63,.16)
        bone('Foot'+side,'Root',sign*.18,.34,0)
        if rig=='Beast':
            bone('Hind'+side,'Root',sign*.18,.34,-.35)
    bone('Cast','HandR',.56,1.1,.22)
    bpy.ops.object.mode_set(mode='OBJECT')
    for name,indices in shape.groups.items():
        obj.vertex_groups.new(name=name).add(indices,1,'REPLACE')
    obj.parent=actor
    obj.modifiers.new('Puppet','ARMATURE').object=actor
    actor.animation_data_create()
    # frame, rise, pitch, bank, left arm, right arm, head turn (radians)
    idle=.13 if rig=='Spirit' else .046
    speed=.74 if rig=='Titan' else 1
    rest=(0,0,0,0,0,0,0)
    clips={
        'Idle':[rest,(16,idle,.035,-.02,-.07,.1,.18),(30,0,0,0,0,0,0),
                (46,idle,.035,.02,.07,-.10,-.16),(60,*rest[1:])],
        'Spawn':[(0,-.18,-.5,.1,-.6,.6,0),(6,.13,.14,0,-1,1,.3),(12,*rest[1:])],
        'Attack':[rest,(3,-.08,-.29,.15,-.3,1.8,.25),(7,.05,.55,-.28,-1.1,-.6,-.48),(15,*rest[1:])],
        'Cast':[rest,(5,.045,-.2,.07,-1.35,1.54,.09),(9,.11,.19,0,-.88,1.22,-.15),(18,*rest[1:])],
        'Hit':[rest,(2,.035,-.34,-.16,-.45,.3,-.3),(8,*rest[1:])],
        'Block':[rest,(3,-.05,.1,.12,1.1,-1.1,.2),(8,*rest[1:])],
        'Death':[rest,(4,.07,-.25,.2,-.6,.55,0),(12,-.32,-.9,1.07,-.13,.4,.7)]}
    for name,poses in clips.items():
        act=bpy.data.actions.new(name)
        act.use_fake_user=True
        actor.animation_data.action=act
        for frame,rise,pitch,bank,left,right,turn in poses:
            for b in actor.pose.bones:
                b.rotation_mode='XYZ'
                b.rotation_euler={'Chest':(pitch*speed,turn*.55,bank),'Head':(-pitch*.4,turn,-bank*.2),
                    'ArmL':(-left*.65,0,left),'ArmR':(right*.65,0,right)}.get(b.name,(0,0,0))
                b.location=(0,rise if b.name=='Root' else 0,0)
                if b.name=='Root':
                    b.keyframe_insert('location',frame=frame)
                if b.name in ('Chest','Head','ArmL','ArmR'):
                    b.keyframe_insert('rotation_euler',frame=frame)
    actor.animation_data.action=bpy.data.actions['Idle']
    bpy.context.scene.frame_set(0)


# silhouette, cloth, enamel, eye light, crest, shoulder decoration
DESIGNS={
    1:('Titan','a82f27','ed632a','ffd049','sun','wings'),
    2:('Mage','194788','39cad5','adffff','moon','wings'),
    9001:('Spirit','cc4937','ffa426','fff4b8','flare','wings'),
    10001:('Mage','972843','ee6742','fcd463','flame','cape'),
    10002:('Titan','274656','41ad85','b6fff4','horn','pauldrons'),
    10003:('Mage','514293','8370ce','ffcc65','hat','star'),
    10004:('Spirit','3a91a8','91d3cd','fffde6','crystal','shards'),
    10005:('Beast','6f5239','e78530','bff877','ears','cape'),
    10006:('Mage','563365','b372a9','fff0bc','hood','bell'),
    10007:('Titan','526981','8eacba','aeffff','crystal','pauldrons'),
    10008:('Beast','bd6b32','fbcb67','ffe785','ears','bell'),
    10009:('Mage','353957','8c5796','b5a3ff','moon','cape'),
    10010:('Titan','62443f','a87b61','93f7bd','helm','shards'),
    10011:('Titan','394979','7ed9ed','73fcff','crest','pauldrons'),
    10012:('Mage','52346a','856fea','f7c062','sun','star'),
    10013:('Mage','282d5a','56448d','8ddfff','hat','shards'),
    10014:('Spirit','137972','5cce95','feffd8','leaf','wings'),
    10025:('Titan','8c3327','ef8550','f5cf64','crest','wings'),
    10026:('Mage','943326','ff7245','ffd641','flame','lantern'),
    10027:('Titan','682120','be5832','ff990e','helm','lantern'),
    10028:('Beast','9b1c2e','e8461b','fff051','horn','cape'),
    10029:('Mage','8b2637','e34640','ffbc51','sun','bell'),
    10030:('Spirit','d3752a','ffc74d','fffbe1','crest','star'),
    10031:('Mage','6c2235','dd4a23','ff9624','hat','lantern'),
    10032:('Titan','732c22','cb5530','fff082','horn','cape'),
    10033:('Titan','991d19','ff8922','fff383','sun','pauldrons'),
    10034:('Spirit','bf2033','ff662a','ffd857','flare','shards'),
    10043:('Beast','216976','36bfab','fcae6f','ears','bell'),
    10044:('Titan','143669','139093','a4fff1','horn','shards'),
    10045:('Mage','285e92','77cde1','d1ffff','crest','wings'),
    10046:('Mage','183b7e','42b9ef','7dffff','horn','shards'),
    10047:('Mage','344bad','85cfff','9bffff','crystal','mirror'),
    10048:('Mage','323068','2079ac','ffe67b','hat','star'),
    10049:('Spirit','19767f','67e2d4','9bfdf3','moon','cape'),
    10050:('Spirit','353478','6d7fe7','b9f6ff','leaf','shards'),
    10051:('Titan','213b64','598fc8','d0ffff','crystal','wings'),
    10052:('Mage','116184','0eb2c6','fff9ba','moon','star')}


def figurine(key):
    rig,cloth,edge,light,hat,trim=DESIGNS[key]
    m=Sculpture()
    metal='ffe099' if key<10043 and key!=2 else 'abe5ff'
    titan,beast,spirit=rig=='Titan',rig=='Beast',rig=='Spirit'
    for s,side in ((-1,'L'),(1,'R')):
        if not spirit:
            m.bone='Foot'+side
            m.oval(s*.205,.16,.08,.177,.15,.243,INK)
            m.cone(s*.205,.29,0,.15,.28,.128,cloth)
            m.cone(s*.205,.24,0,.172,.06,.165,metal)
            if beast:
                m.bone='Hind'+side
                m.oval(s*.25,.20,-.34,.16,.19,.22,cloth)
                m.gem(s*.25,.15,-.12,.095,metal)
        m.bone='Arm'+side
        a=.43 if titan else .36
        m.oval(s*a,.825,0,.185,.27,.19,cloth,s*.34)
        m.cone(s*(a+.065),.72,.082,.154,.085,.17,metal,s*.18)
        m.oval(s*(a+.09),.626,.147,.148,.156,.158,edge)
        if titan or trim=='pauldrons':
            m.oval(s*.438,.98,0,.248,.191,.247,metal,-s*.29)
            m.oval(s*.438,1.01,.035,.223,.172,.233,edge,-s*.29)
            m.gem(s*.48,.975,.27,.095,light)
        if trim in ('shards','wings'):
            m.bone='Chest'
            for i in range(4):
                m.gem(s*(.485+i*.047),1.1-i*.118,-.173,.48-i*.047,
                      (metal if i%2 else edge) if trim=='wings' else light,-s*(.59+i*.24))
    m.bone='Chest'
    if spirit:
        for i in range(5):
            m.gem(.1*sin(i*2),.3+.08*i,0,.186,light,.4*i)
    else:
        m.cone(0,.545,-.15,.46,.765,.239,cloth,depth=.82)
        m.cone(0,.21,-.15,.458,.08,.44,metal,depth=.82)
    m.oval(0,.75,0,.414 if titan else .32,.433,.29,cloth)
    m.cone(0,.53,0,.35,.122,.346,DARK,depth=.86)
    m.gem(0,.55,.303,.092,metal)
    for s in (-1,1):
        m.oval(s*.125,.899,.19,.198,.19,.112,edge,-s*.4)
        m.oval(s*.146,1.052,.09,.284,.103,.26,metal,s*.24)
    m.gem(0,.911,.315,.16,GOLD)
    m.gem(0,.915,.36,.12,light)
    m.bone='Head'
    m.oval(0,1.35,0,.465,.436,.411,cloth,n=18,l=10)
    m.oval(0,1.322,.095,.446,.398,.392,edge,n=18,l=10)
    m.oval(0,1.285,.174,.396,.303,.343,INK,n=18,l=9)
    for s in (-1,1):
        m.oval(.142*s,1.294,.491,.051,.108,.034,light,-s*.15)
        m.oval(.148*s,1.342,.521,.022,.04,.014,'fffbe9')
        m.oval(.207*s,1.505,.338,.231,.06,.098,metal,s*.33)
        m.oval(.4*s,1.27,.15,.09,.128,.134,GOLD)
        if hat in ('ears','horn','leaf'):
            m.cone(.375*s,1.659,0,.152,.55,.012,metal if hat=='horn' else cloth,-s*.427)
            m.gem(.401*s,1.697,.088,.17,edge,-s*.427)
        if hat in ('crystal','crest','sun'):
            for i in range(3):
                m.gem(s*(.151+i*.118),1.697-.042*i,.13,.245-.024*i,
                      light if hat=='crystal' else GOLD,-s*(.2+i*.232))
        if beast:
            m.oval(s*.135,1.145,.45,.143,.087,.071,metal)
        if trim in ('bell','star'):
            m.gem(s*.445,1.066,.235,.115,light)
    if hat=='hat':
        m.oval(0,1.535,.013,.654,.08,.54,edge,.08)
        m.cone(-.071,1.768,-.053,.445,.526,.04,cloth,.34)
        m.cone(0,1.622,-.021,.424,.066,.36,metal,.078)
    if hat in ('sun','moon'):
        m.hoop(0,1.326,-.327,.685,.043,metal,64,tau if hat=='sun' else pi*1.55,.7)
        for i in range(9):
            t=i*pi/8
            m.gem(.698*cos(t),1.326+.698*sin(t),-.303,.132,light,t-pi/2)
    if hat in ('flame','flare'):
        for i in range(5):
            m.oval((i-2)*.12,1.65-abs(i-2)*.041,-.054,.115,.367-abs(i-2)*.056,.127,
                   edge if i%2 else light,-.2*i+.12)
    m.gem(0,1.564,.396,.146,GOLD)
    m.gem(0,1.58,.446,.098,light)
    if trim in ('lantern','mirror','star'):
        m.bone='HandR'
        m.cone(.571,.784,.251,.032,1.194,.046,metal,-.095)
        m.hoop(.635,1.417,.264,.179,.035,metal,16)
        m.gem(.634,1.421,.275,.161,light)
        if trim=='lantern':
            m.cone(.63,1.55,.274,.175,.14,.035,GOLD)
            m.cone(.63,1.288,.274,.08,.087,.16,GOLD)
    if key in (1,2):
        for s in (-1,1):
            m.bone='Chest'
            for i in range(10):
                m.oval(s*(.5+i*.042),1.01+i*.049,-.34,.081,.421,.083,
                       GOLD if i%2 else light,-s*.8,16,9)
            m.bone='Head'
            for i in range(6):
                m.oval(s*(.29+i*.04),1.21,-.2,.088,.415-i*.021,.16,edge,s*.43,16,8)
    return m


def dial(m,x,y,z,r,color,ratio=1):
    for k,t in ((1,.023),(.94,.009),(.62,.019),(.49,.009),(.15,.024)):
        m.hoop(x,y,z,r*k,t,color,80,ratio=ratio)
    for i in range(48):
        a=i*tau/48
        m.plaque(x+r*.85*cos(a),y+r*.85*sin(a)*ratio,z,.024,r*(.125 if i%4==0 else .042),
                 .017,.009,color,a-pi/2)
    for i in range(8):
        a=i*pi/4
        m.gem(x+.382*r*cos(a),y+.382*r*sin(a)*ratio,z,.223*r if i%2==0 else .147*r,color,a-pi/2)


def room(page):
    m=Sculpture()
    for i in range(14):
        y=i*.73-4.745
        m.plaque(0,y,-1,17,.728,.21,.05,['6d352a','81452f','542c27','774134'][i%4])
        for k in range(6):
            a=i*17+k*35
            m.oval(6*sin(a),y+.26*cos(a),-.89,1.6+sin(a*2),.015,.008,'542b29',.008,n=6,l=2)
    if page=='Workshop':
        m.plaque(-3.52,.19,-.68,7.29,8.65,.29,1.9,DARK)
        m.plaque(-3.52,.19,-.48,6.99,8.39,.22,1.86,GOLD)
        m.plaque(-3.52,.18,-.35,6.87,8.26,.22,1.84,'154655')
        dial(m,-3.52,.73,-.21,3.19,'b98449')
        for i in range(12):
            a=i*pi/6
            m.gem(-3.52+3.19*cos(a),.73+3.19*sin(a),-.19,.165,'93f5e3',a)
        for k in range(4):
            m.oval(-3.52,-2.67+k*.136,.68,3.05-k*.149,.49,.091,
                   [DARK,GOLD,'4b1f32','ba7645'][k],n=64,l=4)
        m.plaque(3.42,.11,-.66,5.95,8.12,.2,.85,'432336')
        m.plaque(3.42,.11,-.51,5.79,7.98,.17,.83,'bd8547')
        m.plaque(3.42,.11,-.36,5.69,7.88,.17,.83,'203347')
    elif page=='Arena':
        for size,z,color in ((.46,-.76,'361d29'),(.26,-.58,'ac653a'),(.12,-.43,'efb75d'),(0,-.3,'185556')):
            m.plaque(0,.49,z,12.08+size,8.1+size,.17,1.04,color)
        for s in (-1,1):
            for k in range(3):
                m.plaque(0,.51+s*(.051*k),-.181,11.94,.025,.022,.01,'b48b50')
            # Engrave the cloth border, leaving both rows free to re-centre.
            for i in range(17):
                y=.51+(i-8)*.34
                m.gem(5.81*s,y,-.181,.106 if i%4==0 else .042,'49817b',pi/2)
            for i in range(5):
                m.gem(s*(1.49+i*.21),.51,-.125,.115-i*.016,'efbf76',pi/2)
            for t in (-1,1):
                x,y=6.037*s,.5+3.61*t
                m.plaque(x,y,-.1,1.08,1.37,.38,.38,'8a462b',s*t*.61)
                m.gem(x,y,.16,.464,GOLD,s*t*.61)
                m.gem(x,y,.27,.294,'60e4ca' if s*t>0 else 'ff7443',s*t*.61)
        dial(m,0,.51,-.16,1.27,'9a8a55',.67)
    elif page=='Shop':
        for side in (-1,1):
            y=side*1.58-.19
            m.plaque(0,y,-.6,15.81,3.09,.26,.21,'213a45')
            m.plaque(0,y-1.53,-.28,15.99,.226,.41,.09,WOOD)
            m.plaque(0,y-1.45,-.02,15.96,.041,.033,.01,GOLD)
    else:
        color={'Folio':'315264','Workbench':'355347','Ledger':'503541','Lobby':'3f3252'}[page]
        center=3.08 if page=='Workbench' else 0
        for s in (-1,1):
            size=7.89-center*s
            x=center+s*size/2
            for j,c in enumerate((DARK,GOLD,'dac79f',color)):
                m.plaque(x,.03,-.69+j*.15,size-.076*j,8.68-.123*j,.18,.21,c)
            m.plaque(center+s*.042,.02,-.05,.077,8.17,.081,.025,GOLD)
        for y in (-3.45,-2.16,2.16,3.45):
            m.plaque(center,y,0,.45,.13,.1,.053,'cfa15e')
        if page=='Lobby':
            dial(m,0,0,.12,3.29,'89614a')
    return m


def widget(name):
    m=Sculpture()
    if name.startswith('Card'):
        index=int(name[-1])
        cloth=['315346','9e3321','1f4d86'][index]
        trim=[GOLD,'fdb23d','99e4ff'][index]
        m.plaque(0,0,0,2,2.82,.137,.183,INK)
        m.plaque(0,0,.074,1.982,2.788,.093,.164,trim)
        m.plaque(0,0,.136,1.912,2.717,.096,.14,cloth)
        m.plaque(0,-.622,.181,1.76,1.26,.07,.122,'ffdfaa')
        m.plaque(0,-.15,.24,2,.415,.088,.104,trim)
        m.plaque(0,-.15,.301,1.938,.361,.067,.104,cloth)
        for s in (-1,1):
            for t in (-1,1):
                m.gem(s*.843,t*1.221,.22,.116,trim,s*t*-.75)
                m.gem(s*.843,t*1.221,.28,.063,PALE,s*t*-.75)
            m.plaque(s*.904,.581,.18,.043,1.04,.046,.017,trim)
        if name.startswith('CardBack'):
            m.plaque(0,0,.36,1.83,2.625,.119,.166,cloth)
            dial(m,0,0,.455,.74,trim)
            for t in (-1,1):
                m.gem(0,t*.94,.48,.218,trim)
    elif name.startswith('Relic'):
        tint={'Relic10020':'c499fe','Relic10040':'ff9753','Relic10058':'6ed4f5'}[name]
        m.hoop(0,0,.12,.68,.104,GOLD,28)
        for i in range(4):
            a=i*pi/2
            m.gem(.68*cos(a),.68*sin(a),.16,.263,PALE,a-pi/2)
        m.gem(0,0,.26,.571,tint,{'Relic10020':.75,'Relic10040':0,'Relic10058':.32}[name])
    else:
        c={'Action':'b4441d','Button':'21405b','Panel':'392331','Socket':'1c1927'}[name]
        w=3.64 if name in ('Button','Action') else 1.6
        for i,color in enumerate((INK,'9e5434',GOLD,'ffc971',DARK,c)):
            m.plaque(0,0,i*.038,w-i*.037,1-i*.037,.066,.169-i*.012,color)
        for s in (-1,1):
            m.gem(s*(w/2-.124),0,.23,.071,PALE)
    return m


def main():
    for key,data in DESIGNS.items():
        if not ONLY or str(key) in ONLY:
            if key==2:
                sys.path.insert(0,str(Path(__file__).resolve().parent))
                from luna import build
                build(ROOT)
                continue
            export(str(key),figurine(key),'Characters',data[0])
    for name in ('Workshop','Folio','Workbench','Shop','Ledger','Lobby','Arena'):
        if not ONLY or name in ONLY:
            export(name,room(name),'Environment')
    for name in ('Card0','Card1','Card2','CardBack1','CardBack2','Button','Action','Panel','Socket',
                 'Relic10020','Relic10040','Relic10058'):
        if not ONLY or name in ONLY:
            export(name,widget(name),'Props')


if __name__=='__main__':
    main()
