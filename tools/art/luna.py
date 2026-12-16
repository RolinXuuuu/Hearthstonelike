"""Shuoyue, lunar court leader. Built by forge.py for character 2.

Coordinates: screen right, height, toward viewer, in heads.
Boot sole = 0, chin = 6, crown of the skull = 7. Regalia sit above it.
"""
from functools import lru_cache
from math import cos, exp, pi, sin, sqrt, tau

import bpy
from mathutils import Euler
from mathutils import Vector as V


UNIT = .263
FRONT, X, UP = V((0, 0, 1)), V((1, 0, 0)), V((0, 1, 0))
NAVY, INK, BLUE, SKY = '20234c', '13142f', '294da4', '2aacd0'
TEAL, SEA, MINT = '11668c', '07b3c7', '81fff1'
GOLD, BRASS, LIGHT = 'f5bc5e', 'b56934', 'fff1ac'
SILK, PEARL, SHADE = 'f4f1fe', 'fff5da', 'abb1eb'
ROSE, LIP, LASH = 'c45848', '83283b', '211127'


def xyz(p):
    return V((p[0], -p[2], p[1])) * UNIT


def sat(x):
    return min(1., max(0., x))


def smooth(x):
    t = sat(x)
    return t*t*(3-2*t)


@lru_cache(None)
def rgb(s):
    return V(tuple((int(s[i:i+2], 16) / 255) ** 2.2 for i in (0, 2, 4)))


def color(c):
    return rgb(c) if isinstance(c, str) else c


def mix(c, d, t):
    return color(c).lerp(color(d), sat(t))


def spline(points, steps=4):
    result = []
    controls = [points[0], *points, points[-1]]
    for a, b, c, d in zip(controls, controls[1:], controls[2:], controls[3:]):
        for k in range(steps):
            t = k / steps
            result.append(tuple(q + .5*t*(r-p+t*(2*p-5*q+4*r-s+t*(3*(q-r)+s-p)))
                                for p, q, r, s in zip(a, b, c, d)))
    return [*result, points[-1]]


def material(name, rough, metal=0, glow=0):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nodes, links = mat.node_tree.nodes, mat.node_tree.links
    shader = nodes.get('Principled BSDF')
    shader.inputs['Roughness'].default_value = rough
    shader.inputs['Metallic'].default_value = metal
    vertex = nodes.new('ShaderNodeVertexColor')
    vertex.layer_name = 'Paint'
    vertex.location = (-450, 290)
    links.new(vertex.outputs[0], shader.inputs['Base Color'])
    if glow:
        links.new(vertex.outputs[0], shader.inputs['Emission Color'])
        shader.inputs['Emission Strength'].default_value = glow
    return mat


def palette():
    return {
        'silk': material('Midnight silk', .48, .08),
        'hair': material('Moonlit silver', .43, .06),
        'skin': material('Warm porcelain', .58),
        'gold': material('Brushed solar gold', .29, .68),
        'ink': material('Kohl', .72),
        'opal': material('Sea glass', .19, .4, .155),
        'light': material('Starlight', .24, .06, 2.25),
    }


class Part:
    """Keep the source split by costume piece, not by individual stroke."""
    def __init__(self, name, bone, surface='silk'):
        self.name, self.bone, self.surface = name, bone, surface
        self.positions, self.colors, self.faces = [], [], []
        self.weights, self.surfaces, self.smooth = {}, [], []

    def grid(self, rows, tint, mat=None, loop=False, caps=False, flip=False, flat=False):
        start = len(self.positions)
        n, m = len(rows[0]), len(rows)
        for j, row in enumerate(rows):
            for i, p in enumerate(row):
                w = self.bone(p) if callable(self.bone) else self.bone
                if isinstance(w, str):
                    w = {w: 1}
                for bone, strength in w.items():
                    if strength > 0:
                        key = (bone, round(strength, 3))
                        self.weights.setdefault(key, []).append(len(self.positions))
                self.positions.append(xyz(p))
                c = tint(i / (n if loop else n-1), j / (m-1), p) if callable(tint) else tint
                self.colors.append((*color(c), 1))
        def face(f, smooth):
            self.faces.append(f[::-1] if flip else f)
            self.surfaces.append(mat or self.surface)
            self.smooth.append(smooth)
        for j in range(m-1):
            for i in range(n if loop else n-1):
                a = start + j*n+i
                b = start + j*n+(i+1) % n
                face((a, b, b+n, a+n), not flat)
        if caps:
            face(tuple(range(start, start+n))[::-1], False)
            face(tuple(range(start+(m-1)*n, start+m*n)), False)

    def patch(self, fn, nu, nv, tint, mat=None, **kw):
        self.grid([[fn(i/nu, j/nv) for i in range(nu+1)] for j in range(nv+1)], tint, mat, **kw)

    def lathe(self, path, tint, mat=None, n=32, steps=3, caps=True, **kw):
        # Height, half width, half depth, forward offset, optional x offset.
        rings = []
        for h, w, d, f, x in spline([(*p, 0) if len(p)==4 else p for p in path], steps):
            ring = []
            for i in range(n):
                a = tau*i/n
                p = V((x+max(.0001,w)*sin(a), h, f+max(.0001,d)*cos(a)))
                ring.append(p)
            rings.append(ring)
        self.grid(rings, tint, mat, loop=True, caps=caps, **kw)

    def oval(self, p, radii, tint, mat=None, tilt=0, n=16, m=10, flat=False):
        w, h, d = radii
        def point(a, b):
            x, y = w*sin(a)*cos(b), h*sin(b)
            return V(p) + V((x*cos(tilt)-y*sin(tilt), y*cos(tilt)+x*sin(tilt), d*cos(a)*cos(b)))
        self.grid([[point(tau*i/n, (j/m-.5)*3.14) for i in range(n)] for j in range(m+1)],
                  tint, mat, loop=True, caps=True, flat=flat)

    def sweep(self, knots, tint, mat=None, n=10, steps=4, ref=FRONT, flat=False, ridge=0):
        """Tapered elliptical sections with a stable broad face toward ref."""
        rows = []
        path = spline([(*p, p[3]) if len(p)==4 else p for p in knots], steps)
        for i, p in enumerate(path):
            tangent = (V(path[min(len(path)-1, i+1)][:3])-V(path[max(i-1, 0)][:3])).normalized()
            right = tangent.cross(ref).normalized()
            if right.length < .01:
                right = tangent.cross(X).normalized()
            normal = right.cross(tangent)
            center = V(p[:3])
            w, d = max(.0002, p[3]), max(.0002, p[4])
            rows.append([center + right*(w*sin(a)) + normal*(d*cos(a)*(1+ridge*cos(a*6)))
                         for a in (tau*k/n for k in range(n))])
        self.grid(rows, tint, mat, loop=True, caps=True, flat=flat)
        return rows

    def line(self, path, r, tint=GOLD, mat='gold', n=6, steps=3, ref=FRONT):
        self.sweep([(*p, r) for p in path], tint, mat, n=n, steps=steps, ref=ref)

    def ring(self, p, w, h, r, tint=GOLD, mat='gold', angle=0, pitch=0, span=(0,tau), steps=60):
        path = []
        for i in range(steps+1):
            a = span[0] + i/steps*(span[1]-span[0])
            u, v = w*cos(a), h*sin(a)*cos(pitch)
            path.append(V(p)+V((u*cos(angle)-v*sin(angle), v*cos(angle)+u*sin(angle), h*sin(a)*sin(pitch))))
        self.line(path, r, tint, mat, steps=1)

    def stone(self, p, w, h, d, tint=SEA, mat='opal', angle=0):
        self.oval(p, (w, h, d), lambda u,v,q: mix(color(tint)*.13, tint, v*1.18),
                  mat, tilt=angle, n=6, m=4, flat=True)

    def star(self, p, w, h, tint=LIGHT, mat='light', angle=0):
        def point(a, b, f):
            return V(p) + V((a*w*cos(angle)-b*h*sin(angle), a*w*sin(angle)+b*h*cos(angle), f*w))
        ring = [point(sin(i*pi/4)*k, cos(i*pi/4)*k, 0) for i,k in enumerate([1,.28]*4)]
        self.grid([[V(p).lerp(v, .01)-FRONT*w*.18 for v in ring], ring,
                   [V(p).lerp(v, .01)+FRONT*w*.42 for v in ring]], tint, mat, loop=True, flat=True)

    def make(self, materials, rig):
        mesh = bpy.data.meshes.new(self.name)
        mesh.from_pydata(self.positions, [], self.faces)
        mesh.update()
        slots = list(dict.fromkeys(self.surfaces))
        for name in slots:
            mesh.materials.append(materials[name])
        mesh.polygons.foreach_set('material_index', [slots.index(i) for i in self.surfaces])
        mesh.polygons.foreach_set('use_smooth', self.smooth)
        paint = mesh.color_attributes.new('Paint', 'BYTE_COLOR', 'POINT')
        paint.data.foreach_set('color', [v for c in self.colors for v in c])
        obj = bpy.data.objects.new(self.name, mesh)
        bpy.context.collection.objects.link(obj)
        if rig is None:
            return obj
        for (bone, weight), indices in self.weights.items():
            group = obj.vertex_groups.get(bone) or obj.vertex_groups.new(name=bone)
            group.add(indices, weight, 'REPLACE')
        obj.parent = rig
        obj.modifiers.new('Moonweave', 'ARMATURE').object = rig
        return obj


def section(profile, h):
    for i, (b, c) in enumerate(zip(profile, profile[1:])):
        if h <= c[0]:
            a, d = profile[max(0,i-1)], profile[min(len(profile)-1,i+2)]
            dh = c[0]-b[0]
            t = sat((h-b[0])/dh)
            return tuple(q+(r-q)*smooth(t)+t*(1-t)*dh*((r-p)*(1-t)/(c[0]-a[0])-(s-q)*t/(d[0]-b[0]))
                         for p,q,r,s in list(zip(a,b,c,d))[1:])
    return profile[-1][1:]


def bell(x):
    return exp(-x*x)


def face():
    sculpt = Part('01  |  Face', 'Head', 'skin')
    details = Part('02  |  Eyes, lashes and lips', 'Head', 'ink')
    profile = [(0,.012,.022,.249),(.014,.079,.093,.196),(.055,.144,.172,.137),
               (.14,.224,.278,.049),(.24,.295,.362,-.024),(.34,.35,.411,-.06),
               (.45,.369,.439,-.076),(.58,.378,.459,-.081),(.73,.36,.437,-.084),
               (.84,.308,.37,-.086),(.94,.208,.246,-.088),(.987,.106,.116,-.094),(1,.005,.005,-.09)]

    def relief(x,h):
        x = abs(x)
        return (.029*bell((x-.193)/.099)*bell((h-.334)/.061)     # cheekbone
                -.031*bell((x-.16)/.108)*bell((h-.431)/.061)     # orbit
                +.024*bell((x-.147)/.12)*bell((h-.51)/.05)       # brow
                +.061*bell(x/.043)*bell((h-.371)/.123)           # bridge
                +.066*bell(x/.05)*bell((h-.283)/.036)            # tip
                +.031*bell((x-.047)/.028)*bell((h-.264)/.021)    # alae
                +.018*bell(x/.098)*bell((h-.18)/.054)
                +.012*bell(x/.083)*bell((h-.066)/.036))

    def depth(x,h):
        w,d,f = section(profile,h)
        c = sqrt(max(0,1-(x/w)**2))
        return f+d*c**.72+relief(x,h)*smooth(2*c)

    def tint(u,v,p):
        x, h, f = abs(p.x), p.y-6, p.z
        base = mix('903f33','d88a5f',.5+.46*sat(f*3))
        blush = .55*bell((x-.212)/.103)*bell((h-.318)/.054)+.44*bell(x/.056)*bell((h-.276)/.035)
        base = mix(base, ROSE, blush*sat(f*5))
        return mix(base, '592342', .85*bell((x-.2)/.135)*bell((h-.456)/.051)*sat(f*6))

    rows = []
    for h in [0,.004,.01,.018]+[.026+.006*j for j in range(91)]+[.58+.02*j for j in range(21)]+[.994,1]:
        w,d,f = section(profile,h)
        ring = []
        for i in range(100):
            a = tau*i/100
            x,c = w*sin(a),cos(a)
            front = f+d*c**.72+relief(x,h)*smooth(2*c) if c>0 else f+d*c
            ring.append(V((x,6+h,front)))
        rows.append(ring)
    sculpt.grid(rows,tint,loop=True,caps=True)

    for s in (-1,1):
        def on(x,h,bias=.005):
            return V((s*x,6+h,depth(x,h)+bias))

        sculpt.sweep([(s*.302,6.295,-.015,.055,.029),(s*.39,6.365,.027,.093,.055),
                      (s*.483,6.427,-.014,.068,.027),(s*.625,6.542,-.137,.002,.001)],'d78662',n=14)
        sculpt.sweep([(s*.369,6.338,.079,.006,.002),(s*.41,6.388,.078,.042,.005),
                      (s*.48,6.435,.018,.033,.005),(s*.59,6.514,-.096,.001,.002)],'964039')
        details.sweep([(*on(.022,.254),.001),(*on(.04,.254),.0055),(*on(.059,.259),.001)],'663035',n=6)

        def lids(t):
            mid = .411+.029*t
            k = sin(pi*t)**.78
            return mid-.034*k, mid+.051*k

        def eyeball(x,h):
            return on(x,h,.008+.044*sat(1-((x-.164)/.118)**2-((h-.434)/.11)**2))

        def eye(u,v):
            lo,hi = lids(u)
            return eyeball(.063+.211*u,lo+(hi-lo)*v)

        details.patch(eye,26,8,lambda u,v,p:mix('ffefdc','ab91ae',v**3),'skin',flip=s<0)
        # Clip the iris to the lids; all of the colour is geometry, including catchlights.
        def iris(u,v):
            x = .157+(2*u-1)*.05
            half = .054*sqrt(max(0,1-(2*u-1)**2))
            lo,hi = lids((x-.063)/.211)
            low,high = max(lo,.435-half), min(hi,.435+half)
            return eyeball(x,low+(high-low)*v)+FRONT*.002

        def eye_color(u,v,p):
            r = sqrt(((abs(p.x)-.157)/.05)**2+((p.y-6.435)/.054)**2)
            c = mix('16dec6', '0b3857', .03+v**2)
            return mix(c, '12152d', max(smooth((r-.81)*6),1-smooth((r-.37)*11)))

        details.patch(iris,24,17,eye_color,'opal',flip=s<0)
        for dx,h,r in [(-.016,.452,.0105),(.017,.409,.005)]:
            p = eyeball(.157+dx*s,h)+FRONT*.005
            details.oval(p,(r,r,.0035),'e0fff5','light',n=10,m=5)
        for j in range(2):
            edge = [eye(i/24,j) for i in range(25)]
            line = [(*(p+FRONT*.004),.001+(.004 if not j else .012)*sin(pi*i/30)**1.1) for i,p in enumerate(edge)]
            if j:
                line += [(*on(.299,.461,.008),.006),(*on(.321,.489,.007),.0003)]
            details.sweep(line,LASH,n=6,steps=1)
        for k in range(3):
            p = eye(.82+.065*k,1)+FRONT*.006
            details.sweep([(*p,.008),(*on(.282+k*.015,.48+.008*k,.012),.0001)],LASH,n=5)
        details.sweep([(*on(x,h),w,.004) for x,h,w in [(.052,.514,.004),(.094,.521,.016),
                       (.213,.555,.017),(.26,.551,.009),(.306,.526,.0003)]],'442336',n=8)
        details.sweep([(*on(x,h,.008),w) for x,h,w in [(.07,.466,.0005),(.176,.502,.003),
                       (.237,.496,.004),(.285,.486,.001)]],GOLD,'gold',n=6)
        for i in range(3):
            r = .007-.0015*i
            details.oval(on(.252+.017*i,.368+.016*i),(r,r,.003),LIGHT,'gold',n=8,m=5)

    def mouth(t, v, upper):
        x = (2*t-1)*.102
        a = abs(x)/.102
        seam = .161+.007*a**2-.002*bell((a-.44)/.2)
        y = seam+v*(1-a**1.75)*((.021+.009*bell((a-.33)/.18)) if upper else -.028)
        bulge = (.015+.013*sin(pi*v))*(1-a*a)*(1-v**4)
        return V((x,6+y,depth(x,y)+bulge+.002))
    for upper in (True,False):
        details.patch(lambda t,v:mouth(t,v,upper),24,6,LIP if upper else 'd4535e','skin',flip=not upper)
    details.sweep([(*(mouth(i/20,0,True)+FRONT*.002),.001+.002*sin(pi*i/20)) for i in range(21)],'3b1525',n=5,steps=1)
    details.sweep([(*(mouth(i/20,.49,False)+FRONT*.002),.002*sin(pi*(i-7)/6)) for i in range(7,14)],'ff9984',n=5,steps=1)
    return [sculpt,details]


def hair():
    fringe = Part('03  |  Silver fringe', 'Head', 'hair')
    waves = Part('04  |  Flowing locks',lambda p:blend('Hair','Head',(p.y-5.36)/.93),'hair')
    # The scalp follows a variable hairline from widow's peak to the nape.
    def cap(u,v):
        a = tau*u
        t = -.97 + 1.29*smooth((cos(a)+.02)/.97)
        b = t+(pi*.499-t)*v
        return V((.442*sin(a)*cos(b),6.52+.54*sin(b),-.088+.529*cos(a)*cos(b)))
    fringe.patch(cap,56,20,lambda u,v,p:mix('a4a2cc','fff2da',v))

    def lock(part, path, bright=1, thin=False):
        def dye(u,v,p):
            base = mix('817bc1','fff2de',.09+.91*smooth((p.y-4.5)/2.25))
            sheen = .77+.16*cos(tau*u)+.05*cos(6*tau*u)+.06*sin(3*tau*u+v*6)
            return base*(sheen*bright)
        rows = part.sweep(path,dye,n=16 if not thin else 10,steps=5,ridge=.052)
        if thin:
            return
        for index, radius, tint in [(1,.0055,'fff7df'),(-2,.0035,'b7acc9')]:
            strand = [(*(row[index]+FRONT*.001),radius*sin(pi*i/(len(rows)-1))) for i,row in enumerate(rows)]
            part.sweep(strand,tint,n=4,steps=1)

    for i in range(-3,4):
        x = i*.134
        sway = .25*sin(1.4*i)+.09
        lock(waves,[(x*.28,6.96,-.21,.081,.11),(x*.82,6.62,-.458,.156,.179),
                    (x,6.09,-.396,.172,.199),(x*1.35-.06,5.49,-.46,.203,.187),
                    (x*1.78+.06,4.96,-.528,.193,.129),(x*2.04+sway,4.27+abs(x),-.686,.137,.109),
                    (x*1.92+.23+sway,3.76+.22*sin(i)+abs(x),-.72,.004,.006)],.94-.07*(i%2))
    for s in (-1,1):
        def side(path,part=fringe,bright=1,thin=False):
            lock(part,[(s*x,h,z,r,d) for x,h,z,r,d in path],bright,thin)
        side([(-s*.11,6.912,.172,.068,.044),(.12,6.993,.062,.132,.084),
              (.352,6.842,.005,.124,.152),(.45,6.624,-.133,.142,.13),
              (.499,6.37,-.194,.1,.134),(.69,6.194,-.296,.005,.004)],bright=.95)
        side([(.282,6.791,-.022,.089,.07),(.442,6.455,-.196,.172,.148),
              (.517,6.069,-.242,.161,.165),(.781,5.731,-.288,.149,.124),
              (.912,5.431,-.35,.109,.079),(.881,5.058,-.344,.012,.008)],waves)
        side([(.411,6.427,-.064,.077,.072),(.537,6.001,-.079,.119,.114),
              (.782,5.812,-.051,.091,.069),(.93,5.57,-.012,.008,.003)],waves,1.12)
        side([(.387,6.558,.044,.054,.059),(.427,6.309,-.068,.081,.059),
              (.508,5.995,-.095,.049,.035),(.681,5.891,-.091,.002,.003)],waves,1.12,True)
        # Narrow locks curl in front of the collar, leaving the ears visible.
        side([(.23,6.772,.278,.044,.051),(.32,6.574,.231,.087,.083),
              (.353,6.373,.148,.059,.056),(.323,6.16,.22,.058,.061),
              (.367,5.93,.274,.067,.05),(.42,5.767,.27,.045,.033),
              (.388,5.547+.084*s,.36,.003,.002)],bright=1.1)
        side([(.318,6.581,.296,.017,.013),(.305,6.425,.242,.012,.011),
              (.286,6.18,.319,.014,.01),(.326,6.019,.332,.001,.002)],bright=1.15,thin=True)
    lock(fringe,[(.112,6.909,.276,.072,.069),(-.024,6.916,.352,.133,.113),
                 (-.185,6.796,.364,.111,.107),(-.337,6.664,.292,.093,.074),
                 (-.515,6.602,.146,.045,.042),(-.637,6.671,-.013,.002,.002)])
    lock(fringe,[(.09,6.93,.197,.077,.086),(.206,6.867,.32,.113,.091),
                 (.326,6.71,.342,.09,.079),(.408,6.595,.196,.059,.059),
                 (.54,6.593,.069,.002,.002)],1.04)
    lock(fringe,[(.115,6.984,.283,.035,.053),(.102,6.844,.429,.073,.065),
                 (.05,6.746,.457,.05,.037),(-.096,6.662,.44,.034,.026),
                 (-.213,6.568,.374,.001,.001)],1.07)
    lock(fringe,[(.035,6.988,.249,.05,.031),(-.102,7.034,.313,.041,.029),
                 (-.312,6.906,.31,.026,.026),(-.46,6.84,.316,.006,.006)],1.12,True)
    return [fringe,waves]


def circlet():
    crown = Part('05  |  Tidal diadem', 'Head', 'gold')
    for s in (-1,1):
        def band(path, c=GOLD, mat='gold'):
            crown.sweep([(x*s,h,f,w,d) for x,h,f,w,d in path],c,mat,n=8,flat=True)
        band([(0,6.604,.489,.014,.024),(.155,6.676,.473,.024,.022),(.34,6.757,.393,.034,.03),
              (.448,6.87,.219,.054,.038),(.524,7.109,.009,.001,.001)])
        band([(.321,6.736,.385,.021,.024),(.46,6.784,.262,.044,.036),
              (.562,6.905,.131,.047,.031),(.635,7.051,-.033,.001,.001)],TEAL,'opal')
        band([(.342,6.73,.402,.008,.013),(.491,6.772,.28,.015,.016),
              (.58,6.888,.155,.014,.013),(.642,7.055,-.038,.002,.002)])
        band([(.37,6.705,.376,.018,.019),(.56,6.725,.211,.037,.034),
              (.709,6.839,.057,.002,.003)],LIGHT)
        band([(.037,6.653,.499,.017,.013),(.108,6.731,.5,.028,.019),
              (.123,6.836,.48,.002,.002)],LIGHT)
        crown.stone((s*.402,6.758,.379),.056,.088,.048,SEA,angle=-s*.48)
        crown.oval((s*.411,6.322,.092),(.041,.041,.038),GOLD)
        crown.line([(s*.41,6.32,.084),(s*.458,6.258,.112),(s*.466,6.189,.128)],.009)
        crown.ring((s*.466,6.163,.136),.044,.071,.009)
        crown.stone((s*.466,6.088,.147),.049,.109,.046,MINT)
        crown.star((s*.466,6.186,.16),.035,.05)
    crown.stone((0,6.639,.526),.077,.112,.045,GOLD,'gold')
    crown.stone((0,6.638,.562),.05,.081,.039,SEA)
    crown.star((0,6.551,.528),.021,.047)
    halo = Part('06  |  Orrery', 'Chest', 'gold')
    for r, start, width, tint in [(.866,-.57,.015,GOLD),(.92,.12,.006,LIGHT),(.81,.61,.007,SEA)]:
        halo.ring((0,6.384,-.737),r,r,width,tint,span=(start,pi-start),steps=84)
    for i in range(-6,7):
        t = i*pi/12
        p = V((.866*sin(t),6.384+.866*cos(t),-.73))
        halo.star(p,.107 if i==0 else .048,.255 if i==0 else .103 if i%3==0 else .056,GOLD,'gold',-t)
        if i%3==0:
            halo.stone(p+FRONT*.034,.038,.082,.029,MINT,'light',-t)
    return [crown,halo]


def jewel(part, p, size, hue=SEA):
    p = V(p)
    part.stone(p, size*.73,size,size*.35, GOLD,'gold')
    part.stone(p+FRONT*(.23*size),size*.52,size*.76,size*.34,hue)
    part.star(p+V((-.12,.19,.56))*size,size*.13,size*.22,MINT)


def blend(a, b, t):
    k = smooth(t)
    return {a:1-k, b:k}


def torso():
    neck = Part('07  |  Neck and collar', lambda p: blend('Chest','Head',(p.y-5.86)/.28),'skin')
    neck.lathe([(5.46,.43,.259,.008),(5.62,.269,.196,.012),(5.8,.184,.174,.012),
                (5.983,.177,.169,.005),(6.215,.222,.222,-.027)],'ce8059')
    neck.lathe([(5.54,.361,.249,0),(5.72,.215,.202,0),(5.86,.197,.196,.008)],NAVY,'silk')
    for h,r in [(5.785,.203),(5.855,.199)]:
        neck.ring((0,h,.009),r,r,.012,GOLD,pitch=pi/2)
    jewel(neck,(0,5.811,.219),.072)

    suit = Part('08  |  Celestial bodice',lambda p:blend('Root','Chest',(p.y-3.91)/.77))
    body = [(3.351,.452,.31,0,-.063),(3.58,.615,.393,-.036,-.078),
            (3.85,.678,.427,-.046,-.084),(4.16,.536,.35,-.029,-.055),
            (4.46,.444,.296,-.012,-.025),(4.67,.467,.324,0,-.01),
            (4.925,.576,.389,0,0),(5.127,.66,.457,.041,.001),
            (5.29,.67,.436,.035,0),(5.456,.701,.367,.003,0),
            (5.56,.699,.297,0,0),(5.651,.465,.259,0,0),(5.74,.214,.18,0,0)]

    def point(a,h,off=0):
        w,d,f,x = section(body,h)
        front = cos(a)
        shaping = (.046*bell((abs(a)-.43)/.34)-.012*bell(a/.22))*bell((h-5.15)/.205)
        return V((x+(w+off)*sin(a),h,f+(d+off)*front+shaping))

    suit.grid([[point((i/56-.5)*tau,3.352+j*.0597) for i in range(56)] for j in range(41)],
              lambda u,v,p:mix(INK,'32376f',.26+.35*v+.39*abs(sin(u*7*pi))),loop=True,caps=True)

    def panel(path, tint, offset, edge=.014, mat='silk'):
        # Profile: level, half arc, centre dip. The embroidery sits directly on the fabric.
        def cloth(u,v):
            h = path[0][0]+(path[-1][0]-path[0][0])*v
            arc,dip = section(path,h)
            return point((2*u-1)*arc,h-dip*(1-abs(2*u-1))**1.45,offset)
        suit.patch(cloth,36,20,tint,mat)
        for k in [0,1]:
            suit.line([cloth(i/36,k) for i in range(37)],edge,steps=1)
            suit.line([cloth(k,i/20) for i in range(21)],edge,steps=1)
        return cloth

    breast = panel([(4.78,.38,.27),(4.95,.828,.142),(5.22,1.163,.111),
                    (5.361,1.014,.188),(5.52,.604,.235)],
                   lambda u,v,p:mix('859bdb',SILK,.15+.78*v+.15*cos(6*pi*u)),.023,.021)
    for k in (.16,.84):
        suit.line([breast(k,j/20) for j in range(21)],.009,steps=1)
    for s in (-1,1):
        def pipe(knots,r=.016,c=GOLD):
            suit.line([point(a*s,h,off) for a,h,off in spline(knots,4)],r,c,steps=1)
        pipe([(.47,4.33,.021),(.63,4.561,.028),(.974,4.82,.024),(1.32,5.218,.018)])
        pipe([(.86,4.33,.028),(1.04,4.63,.026),(1.31,4.91,.021)],.008)
        pipe([(0,5.145,.058),(.294,5.284,.06),(.57,5.414,.06),(.85,5.51,.047),(1.311,5.553,.039)],.031)
        pipe([(0,5.329,.057),(.39,5.435,.042),(.66,5.526,.045),(1.02,5.58,.027)],.012,LIGHT)
        pipe([(.04,5.022,.062),(.31,5.096,.069),(.52,5.22,.07),(.412,5.267,.072),(.347,5.199,.072)],.011)
        pipe([(0,4.921,.061),(.335,5.001,.07),(.71,5.233,.057),(.97,5.251,.064)],.01)
        suit.sweep([(*point(s*a,h,.072),r,d) for a,h,r,d in [(0,4.569,.002,.001),(.212,4.821,.045,.02),
                    (.417,4.971,.047,.019),(.807,5.159,.002,.003)]],TEAL,'opal',n=8)
        # Upturned collar with a dark inner lining.
        collar = [(s*.154,5.566,.222,.056,.052),(s*.256,5.622,.112,.104,.082),
                  (s*.378,5.772,-.051,.115,.096),(s*.501,5.922,-.27,.004,.006)]
        rows = suit.sweep(collar,BLUE,n=12)
        suit.line([row[0] for row in rows],.018,steps=1)
    suit.stone((0,5.235,.562),.159,.23,.078,NAVY,'gold')
    jewel(suit,(0,5.242,.606),.168)
    for j in range(3):
        p = point(0,4.99-j*.121,.071)
        suit.star(p,.04,.066,GOLD,'gold')

    sash = panel([(4.028,pi,.191),(4.191,pi,.155),(4.32,pi,.108)],
                 lambda u,v,p:mix(TEAL,SKY,v*.94),.054,.023)
    suit.line([sash(i/36,.78) for i in range(37)],.009,LIGHT,steps=1)
    p = V((-.069,4.09,.455))
    suit.ring(p,.187,.187,.022)
    suit.star(p+FRONT*.028,.239,.291,GOLD,'gold')
    jewel(suit,p+FRONT*.075,.163)
    for s in (-1,1):
        for j in range(2):
            chain = [point(s*(.19+1.52*t/24),4.064+.124*t/24-(.141+.127*j)*sin(pi*t/24),.096) for t in range(25)]
            suit.line(chain,.011,LIGHT,steps=1)
            if j:
                for k in (4,8,12,16,20):
                    suit.oval(chain[k],(.021,.03,.021),GOLD,'gold',n=8,m=5)
                suit.stone(chain[12]-UP*.076,.049,.091,.041,MINT)
    return [neck,suit]


def boots():
    pieces = []
    for s,side in [(-1,'L'),(1,'R')]:
        hip,knee,ankle = ((-.359,-.382,-.425) if s<0 else (.212,.337,.679))
        depth = .211 if s>0 else -.048
        leg = Part('09  |  Buskin '+side,lambda p:blend('Foot'+side,'Thigh'+side,(p.y-1.74)/.41))
        leg.lathe([(.225,.133,.159,depth,ankle),(.43,.118,.127,depth,ankle),
                   (.76,.135,.153,depth-.028,.77*ankle+.23*knee),
                   (1.25,.198,.213,depth-.026,.4*ankle+.6*knee),
                   (1.49,.205,.223,depth-.023,.25*ankle+.75*knee),
                   (1.789,.178,.192,depth+.017,.08*ankle+.92*knee),
                   (1.956,.181,.201,depth+.044,knee),(2.164,.198,.214,depth+.032,knee),
                   (2.534,.253,.259,depth*.78,knee*.7+hip*.3),
                   (3.105,.307,.334,depth*.33,hip),(3.6,.302,.352,-.03,hip)],
                  lambda u,v,p:mix('161939','45446d' if p.y>2.04 else '2f3a77',.5+.47*cos(2*tau*u+.4)),n=24)
        foot = Part('10  |  Heeled shoe '+side,'Foot'+side)
        def shoe(path,c,mat='silk'):
            foot.lathe([(h,r,d,depth+f,ankle+s*t) for h,r,d,f,t in path],c,mat,n=24)
        shoe([(0,.058,.062,-.068,0),(.044,.071,.075,-.068,0),(.171,.106,.114,-.058,0),
              (.29,.141,.16,-.02,0)],INK)
        shoe([(0,.119,.196,.369,.068),(.052,.15,.241,.354,.06),(.102,.172,.266,.308,.057),
              (.16,.172,.304,.253,.038),(.221,.14,.238,.133,.017),(.309,.143,.193,.035,.004),
              (.464,.128,.137,0,0)],NAVY)
        shoe([(.031,.15,.231,.359,.064),(.059,.16,.249,.352,.059),(.079,.17,.263,.336,.057)],GOLD,'gold')
        for h,r in [(.396,.143),(.453,.14)]:
            foot.ring((ankle,h,depth),r,r+.016,.017,pitch=pi/2)
        foot.sweep([(ankle+s*.065,.103,depth+.595,.027,.015),(ankle+s*.049,.163,depth+.567,.089,.018),
                    (ankle+s*.037,.206,depth+.454,.084,.025),(ankle,.296,depth+.266,.009,.009)],GOLD,'gold')
        jewel(foot,(ankle,.428,depth+.163),.086)
        for j,(h,w,d) in enumerate([(1.966,.206,.22),(2.456,.254,.28)]):
            center = knee if not j else .74*knee+.26*hip
            f = depth+.044 if not j else depth*.816
            def cuff(u,v):
                a = (u-.5)*tau
                k = 1+.096*v
                return V((center+k*w*sin(a),h+.123*v+.155*max(0,1-abs(a)/1.46),f+k*d*cos(a)))
            leg.patch(cuff,24,4,SILK if not j else NAVY)
            for k in (0,1):
                leg.line([cuff(i/24,k) for i in range(25)],.016,ref=UP,steps=1)
        jewel(leg,(knee,2.141,depth+.293),.123)
        for t in (-1,1):
            leg.sweep([(ankle,.461,depth+.156,.007,.005),
                       (ankle*.68+knee*.32+t*.069,.854,depth+.135,.017,.014),
                       (ankle*.34+knee*.66+t*.142,1.331,depth+.151,.025,.018),
                       (knee+t*.145,1.784,depth+.159,.016,.014),
                       (knee+t*.011,2.141,depth+.275,.005,.012)],GOLD,'gold',n=6)
        pieces.extend([leg,foot])
    return pieces


def skirt():
    def train_bones(p):
        return blend('Train','Root',(p.y-1.82)/2.25)
    train = Part('11  |  Pleated mantle',train_bones)
    robe = Part('12  |  Tide panels',train_bones)
    front = Part('13  |  Split tabard','Root')

    def drape(a,t,offset=0):
        back = smooth(-cos(a)*2)*bell((t-.08)/.076)
        w = .614+.289*t+.76*t*t+.06*back
        d = .417+.19*t+.538*t*t+.035*back
        fold = (.043+.117*t)*sin(pi*t*.82)*cos(a*10+.65*sin(t*5))
        x = -.063+.32*t**2.4
        f = -.024-.204*t-.64*t**2
        h = 4.124-(3.747+.107*cos(8*a)+.124*cos(5*a))*t
        return V((x+(w+offset+fold)*sin(a),h,f+(d+offset+fold)*cos(a)))

    def mantle(u,v):
        opening = .367+.548*v**.74
        return drape(opening+(tau-2*opening)*u,v)
    def fabric(u,v,p):
        c = mix('242051','2458ad',v**.82)
        return mix(c,SKY,smooth((v-.66)*3)*.73)*(.854+.14*sin(16*pi*u))
    train.patch(mantle,96,30,fabric,flip=True)
    for i in (0,1):
        train.line([mantle(i,j/32) for j in range(33)],.025,steps=1)
    for k,r,c in [(1,.028,GOLD),(.965,.011,LIGHT),(.907,.015,GOLD)]:
        train.line([mantle(i/100,k) for i in range(101)],r,c,steps=1,ref=UP)
    for j in range(1,24):
        p = mantle(j/24,.937)
        train.star(p,.036,.075,LIGHT,'gold')
    # Twin arcs framing the evening star on the back of the train.
    def inlay(a,t):
        return drape(pi+a,t,.017)
    for s in [-1,1]:
        for knots in [[(0,.124),(.116,.317),(.397,.469),(.43,.658),(.26,.705),(.146,.624),(.243,.559)],
                      [(0,.31),(.121,.431),(.322,.516),(.299,.612),(.237,.611)],
                      [(.17,.683),(.101,.723),(0,.852)]]:
            train.line([inlay(s*a,t) for a,t in spline(knots,6)],.014,steps=1)
    for t,r in [(.425,.066),(.51,.112),(.621,.199),(.713,.059)]:
        train.star(inlay(0,t),r*.67,r,GOLD,'gold')
        train.stone(inlay(0,t)-FRONT*.034,r*.25,r*.55,.035,MINT)
    for s in (-1,1):
        def petal(u,v):
            a = .358+.557*v+.098*sin(v*pi)+u*(1.63-.39*v)
            t = v*(.616+.187*u+.174*sin(pi*u)**2)
            return drape(s*a,t,.052+.088*v)

        robe.patch(petal,36,28,lambda u,v,p:mix(BLUE,NAVY,v)*(.84+.16*cos(7*pi*u)),flip=s>0)
        for k in [0,1]:
            robe.line([petal(k,i/32) for i in range(33)],.022,steps=1)
        for k,w,c in [(1,.026,GOLD),(.972,.009,LIGHT),(.902,.014,SKY)]:
            robe.line([petal(i/40,k) for i in range(41)],w,c,steps=1)
        for k in (0,.5):
            def stitch(u,v):
                p = petal(k+.5*u,v)
                return p + V((s*.012,0,.012 if k==0 else -.012))
            for t in (-1,1):
                robe.line([stitch(.5+t*a,h) for a,h in spline([(.0,.185),(.122,.526),(.373,.72),
                           (.282,.831),(.12,.76),(.252,.726)],5)],.013,GOLD,steps=1)
            for u,v,r in [(.5,.627,.068),(.5,.791,.126),(.5,.88,.037)]:
                p = stitch(u,v)
                robe.star(p,r*.79,r,GOLD,'gold')
                robe.stone(p,.024,.043,.032,MINT)
    # Bell-shaped tunic, then the embroidered ivory strip lying over it.
    def tunic(u,v):
        a = (u-.5)*tau
        flare = .68+.32*smooth((cos(a)-.16)/.56)
        w = (.609+.224*v+.026*v*cos(14*a))*flare
        d = (.423+.186*v+.03*v*cos(14*a))*flare
        return V((-.069+w*sin(a),4.062-v*(1.026+.093*cos(4*a)+.11*sin(2*a)),d*cos(a)-.034))
    front.patch(tunic,84,14,lambda u,v,p:mix(INK,BLUE,v),flip=True)
    for h in (.938,1):
        front.line([tunic(i/84,h) for i in range(85)],.017,ref=UP,steps=1)

    def banner(u,v):
        k = 2*u-1
        w = .19+.17*v+.103*sin(v*pi)
        return V((-.066+k*w-.136*v*v,4.022-v*(1.945-.474*abs(k)),
                  .413+.329*sin(v*2.17)-.064*k*k+.025*cos(3*pi*k)*v))
    front.patch(banner,24,20,lambda u,v,p:mix(PEARL,SHADE,.12+.24*v+.166*cos(u*tau*3)),flip=True)
    for k in (0,1):
        front.line([banner(k,i/24) for i in range(25)],.024,GOLD,steps=1)
    for k,r,c in [(1,.025,GOLD),(.944,.016,NAVY),(.907,.01,GOLD)]:
        front.line([banner(i/26,k) for i in range(27)],r,c,steps=1)
    for s in (-1,1):
        path = [(0,.061),(.102,.302),(.347,.561),(.311,.693),(.19,.65),(.228,.576)]
        front.sweep([(*(banner(.5+s*a,v)+FRONT*.015),.007+.019*sin(v*3.42),.014)
                     for a,v in spline(path)],TEAL,n=8,steps=1)
        front.line([banner(.5+s*a,v)+FRONT*.013 for a,v in spline([(0,.282),(.095,.49),(.22,.731),(0,.896)])],.012,steps=1)
    jewel(front,banner(.5,.674)+FRONT*.019,.145)
    return [train,robe,front]


ARMS = {
    'L': [(-.658,5.476,0),(-1.004,4.47,.143),(-1.505,4.776,.765)],
    'R': [(.658,5.476,0),(1.087,4.589,-.029),(1.786,4.921,.416)],
}


def sleeve(side):
    s = 1 if side=='R' else -1
    shoulder,elbow,wrist = map(V,ARMS[side])
    a, b = 'Arm'+side,'Forearm'+side
    sleeve = Part('14  |  Silk sleeve '+side,a)
    glove = Part('15  |  Gauntlet '+side,b)
    def tube(part,start,end,widths,shade,material='silk'):
        return part.sweep([(*start.lerp(end,t),r) for t,r in widths],shade,material,n=16,steps=3)

    tube(sleeve,shoulder,elbow,[(-.067,.142),(.05,.206),(.25,.183),(.58,.148),
         (.82,.137),(.973,.142),(1.084,.089)],NAVY)
    tube(sleeve,shoulder,elbow,[(.059,.167),(.329,.233),(.4,.225),(.515,.159)],SILK)
    for t,r in [(.45,.207),(.532,.177),(.863,.153)]:
        tube(sleeve,shoulder,elbow,[(t-.027,r),(t,r+.01),(t+.025,r-.004)],GOLD,'gold')
    # Stacked enamel and gilt scales, with a high point at the outside edge.
    for i in range(3):
        def pad(a,v):
            r = .315+.026*i
            k = .24+.76*sin(v*1.746)
            return V((s*(.756+.024*(2-i)+r*sin(a)*k),
                      5.396+.098*i+.176*cos(v*1.73)+.211*max(0,sin(a))**2*k-.05*cos(a)*k,
                      (.298+.023*i)*k*cos(a)))
        rows = [[pad(tau*k/32,j/8) for k in range(32)] for j in range(9)]
        sleeve.grid(rows,[NAVY,TEAL,BLUE][i],loop=True,flip=s>0,caps=True)
        sleeve.line([*rows[-1],rows[-1][0]],.023,ref=UP,steps=1)
    jewel(sleeve,(s*.78,5.433,.341),.123)
    for j in range(2):
        sleeve.sweep([(s*.744,5.558,.311,.03,.035),(s*.978,5.655+j*.084,.29,.067,.039),
                      (s*(1.306-j*.115),5.865+j*.159,.117,.003,.002)],LIGHT if j else SEA,
                     'gold' if j else 'opal',flat=True,n=6)
    tube(glove,elbow,wrist,[(-.093,.088),(.036,.152),(.273,.167),(.616,.136),(.92,.103),(.974,.077)],INK)
    rows = tube(glove,elbow,wrist,[(.112,.205),(.203,.19),(.483,.172),(.91,.118)],BLUE)
    for t,r in [(.131,.205),(.223,.196),(.852,.134),(.946,.128)]:
        tube(glove,elbow,wrist,[(t-.027,r),(t,r+.007),(t+.023,r-.005)],GOLD,'gold')
    for i in (-2,2):
        glove.line([r[i] for r in rows],.014,steps=1)
    glove.stone(rows[6][0]+FRONT*.009,.057,.131,.052,MINT,angle=-s*1.02)

    trail = Part('16  |  Veil '+side,'Veil'+side)
    path = [(elbow.x,4.691,elbow.z-.075,.073,.05),(s*1.109,4.104,-.204,.146,.076),
            (s*1.369,3.502,-.419,.187,.058),(s*1.735,3.117,-.527,.167,.056),
            (s*1.956,2.638,-.631,.169,.048),(s*1.933,2.04,-.694,.095,.046),
            (s*2.211,1.697,-.732,.004,.004)]
    if s<0:
        path = [(x+(4.69-h)*.111,h-.072*(4.69-h),f,r,d) for x,h,f,r,d in path]
    rows = trail.sweep(path,lambda u,v,p:mix(TEAL,SEA,v)*(.63+.37*cos(u*tau)**2),n=12,steps=6)
    for k in (-3,3):
        trail.line([row[k] for row in rows],.015,steps=1)
    for j in range(3):
        trail.star(rows[-5-j*3][0],.037,.074,LIGHT,'gold')
    return [sleeve,glove,trail]


def hands():
    grip = Part('17  |  Staff hand','HandL','skin')
    palm = Part('18  |  Casting hand','HandR','skin')
    skin = lambda u,v,p:mix('c77352','e19564',v)
    grip.sweep([(-1.443,4.738,.699,.096,.096),(-1.562,4.808,.825,.117,.084),
                (-1.681,4.834,.836,.163,.071),(-1.761,4.851,.844,.111,.034)],skin,n=16)
    for j in range(4):
        h = 4.956-.075*j
        x = -1.73+.011*j
        r = .041-j*.002
        grip.sweep([(x+.073,h,.832,r),(x-.048,h,.88,r*1.06),(x-.056,h-.005,.955,r),
                    (x+.019,h-.012,.999,r*.88),(x+.085-.014*j,h-.018,.993,.025),
                    (x+.107-.014*j,h-.023,.972,.007)],skin,n=9,steps=3)
        if j==1:
            grip.oval((x-.029,h,.985),(.03,.044,.029),GOLD,'gold')
    grip.sweep([(-1.55,4.8,.857,.066),(-1.576,4.864,.93,.065),(-1.608,4.962,.97,.048),
                (-1.677,5.002,.94,.037),(-1.703,5.001,.91,.009)],skin)

    palm.sweep([(1.733,4.902,.389,.082,.092),(1.873,4.949,.463,.073,.129),
                (2.014,4.956,.474,.081,.162),(2.097,4.985,.487,.048,.133)],skin,n=16)
    for j in range(4):
        h = 4.989-.022*j
        f = .37+.073*j
        r = .041-.0027*j
        x = [2.314,2.357,2.336,2.281][j]
        path = [(2.02,h,f,r*1.25),(2.124,h+.015,f+.01,r),(x-.092,h+.072,f+.007,r*.94),
                (x-.015,h+.168-.014*j,f-.009,r*.79),(x,h+.198-.016*j,f-.016,r*.17)]
        palm.sweep(path,skin,n=9,steps=3)
        if j==2:
            palm.sweep([(2.147,h+.024,f+.01,r+.005),(2.181,h+.042,f+.01,r+.005)],GOLD,'gold')
    palm.sweep([(1.875,4.931,.524,.072),(1.942,4.976,.608,.061),(1.975,5.067,.657,.047),
                (2.045,5.112,.645,.032),(2.074,5.105,.638,.009)],skin)
    return [grip,palm]


FOCUS = (2.112,5.622,.533)


def arms():
    return sleeve('L') + sleeve('R') + hands()


def relics():
    staff = Part('19  |  Moonwell sceptre','HandL','gold')
    stone = Part('20  |  Heart of the tide','Focus','opal')

    def shaft(h):
        return V((-1.688-.083*(h-4.838),h,.91))
    def spindle(path,tint=GOLD,mat='gold'):
        staff.sweep([(*shaft(h),r) for h,r in path],tint,mat,n=12,steps=2)
    spindle([(.46,.017),(.582,.065),(.846,.051),(1.473,.042),(4.464,.053),
             (5.208,.054),(5.697,.067),(5.93,.103),(6.111,.036)],NAVY,'silk')
    spindle([(.283,.001),(.526,.095),(.621,.08),(.811,.047)])
    spindle([(.5,.091),(.573,.102),(.65,.078)],SEA,'opal')
    for h in [.831,.939,4.491,4.576,5.117,5.203,5.682]:
        spindle([(h,.061),(h+.024,.078),(h+.058,.059)])
    for k in range(2):
        staff.line([shaft(1.006+3.462*t/56)+V((.048*cos(t*.31+k*pi),0,.048*sin(t*.31+k*pi)))
                    for t in range(57)],.009,LIGHT,steps=1)
    spindle([(5.781,.062),(5.897,.116),(6.02,.087),(6.131,.146)])
    center = shaft(6.603)
    staff.ring(center,.424,.424,.019)
    staff.ring(center,.511,.511,.011,LIGHT,span=(.012,pi*1.46))
    # Crescent, traced along its inner and outer edges with gold wire.
    crescent = []
    for i in range(45):
        t = i/44
        a = 1.238+4.314*t
        p = center+V((.447*cos(a),.447*sin(a),.017))
        crescent.append((*p,.002+.114*sin(pi*t)**1.27,.003+.069*sin(pi*t)))
    rows = staff.sweep(crescent,lambda u,v,p:mix(TEAL,MINT,.21+.7*v),'opal',n=12,steps=1)
    for k in (-3,3):
        staff.line([row[k] for row in rows],.022,steps=1)
    for s in (-1,1):
        staff.sweep([(shaft(5.657).x,5.657,.91,.008,.009),(-1.78+s*.112,5.94,.923,.042,.035),
                     (-1.78+s*.297,6.103,.94,.049,.057),(-1.78+s*.406,6.357,.935,.002,.002)],GOLD,flat=True)
    jewel(staff,shaft(6.011)+FRONT*.115,.152)
    staff.star(center+FRONT*.052,.259,.35,LIGHT,'gold')
    staff.stone(center+FRONT*.129,.129,.223,.114,SEA)
    staff.star(center+FRONT*.24,.052,.138,MINT)
    staff.star(center+UP*.521,.103,.206,GOLD,'gold')
    staff.star(center+UP*.534+FRONT*.043,.039,.101,MINT)
    tip = center-X*.508
    staff.line([tip,tip-UP*.488],.009)
    staff.oval(tip-UP*.328,(.033,.033,.033),GOLD)
    staff.stone(tip-UP*.536,.061,.128,.061,MINT)

    p = V(FOCUS)
    stone.stone(p,.194,.362,.194,SEA)
    stone.star(p+FRONT*.167,.068,.145,MINT)
    for s in (-1,1):
        stone.ring(p,.425,.313,.012,LIGHT if s<0 else SEA,'gold' if s<0 else 'light',angle=s*.49,pitch=1.14)
        stone.star(p+V((s*.367,.191,.009)),.052,.108)
    for x,h,r in [(-.12,.407,.049),(.154,.472,.03),(-.342,-.187,.032),(.287,-.252,.024),(.057,.587,.051)]:
        stone.star(p+V((x,h,0)),r,1.65*r,MINT)
    return [staff,stone]


def skeleton():
    armature = bpy.data.armatures.new('Luna')
    armature.display_type = 'STICK'
    actor = bpy.data.objects.new('Rig',armature)
    bpy.context.collection.objects.link(actor)
    bpy.context.view_layer.objects.active = actor
    bpy.ops.object.mode_set(mode='EDIT')

    def bone(name,parent,start,end):
        b = armature.edit_bones.new(name)
        b.head,b.tail = xyz(start),xyz(end)
        if parent:
            b.parent = armature.edit_bones[parent]

    bone('Root',None,(0,0,0),(0,.55,0))
    bone('Chest','Root',(-.057,4.09,0),(0,5.866,0))
    bone('Head','Chest',(0,5.866,0),(0,6.98,0))
    bone('Hair','Chest',(0,6.116,-.463),(0,4.51,-.651))
    bone('Train','Root',(-.065,3.997,-.25),(.24,1.131,-.971))
    bone('Impact','Chest',(0,5.21,.656),(0,5.21,.912))
    for side in ARMS:
        shoulder,elbow,wrist = map(V,ARMS[side])
        bone('Arm'+side,'Chest',shoulder,elbow)
        bone('Forearm'+side,'Arm'+side,elbow,wrist)
        bone('Hand'+side,'Forearm'+side,wrist,(-1.7,4.838,.91) if side=='L' else (2.08,4.967,.48))
        bone('Veil'+side,'Arm'+side,elbow,elbow-UP*1.63-FRONT*.48)
        hip,knee,ankle,depth = (-.359,-.382,-.425,-.048) if side=='L' else (.212,.337,.679,.211)
        bone('Thigh'+side,'Root',(hip,3.54,0),(knee,1.956,depth))
        bone('Foot'+side,'Thigh'+side,(knee,1.956,depth),(ankle,.236,depth))
    bone('Focus','HandR',FOCUS,V(FOCUS)+UP*.23)
    bone('Cast','Focus',FOCUS,V(FOCUS)+FRONT*.24)
    bpy.ops.object.mode_set(mode='OBJECT')
    return actor


def animate(actor):
    actor.animation_data_create()
    # Stage-space angles in degrees. Convert to local coordinates so bones can
    # follow the actual anatomy and still pivot correctly in the Action Editor.
    bones = actor.pose.bones
    def rotate(name,pitch=0,turn=0,bank=0):
        b = bones[name]
        basis = b.bone.matrix_local.to_quaternion()
        delta = Euler(V((pitch,-bank,turn))*(pi/180)).to_quaternion()
        b.rotation_quaternion = basis.inverted() @ delta @ basis
        b.keyframe_insert('rotation_quaternion',frame=frame)

    def move(name,x=0,h=0,f=0):
        b = bones[name]
        b.location = b.bone.matrix_local.to_quaternion().inverted() @ xyz((x,h,f))
        b.keyframe_insert('location',frame=frame)

    # Frame, lift, lean, twist, bank, staff arm, casting arm, forearm, gem lift, cloth drag.
    rest = (0,0,0,0,0,0,0,0,0)
    actions = {
        'Idle':[(0,*rest),(15,0,-1.4,3,-1,-2,4,6,.065,5),(30,0,0,1,0,0,1,-1,.01,2),
                (45,0,1,-2,1,2,-3,-3,-.04,-4),(60,*rest)],
        'Spawn':[(0,-.61,8,-36,4,8,-18,-15,0,-6),(6,.21,-4,9,-3,-13,26,12,.19,13),(12,*rest)],
        'Attack':[(0,*rest),(3,0,-9,-19,4,-10,19,13,.14,6),
                  (7,.047,15,16,-6,8,11,-21,.024,-11),(15,*rest)],
        'Hit':[(0,*rest),(2,.063,-12,-8,-5,-11,-9,15,.1,-7),(8,*rest)],
        'Block':[(0,*rest),(3,0,-6,15,3,9,-7,39,.02,7),(8,*rest)],
        'Cast':[(0,*rest),(5,.048,-6,-14,-3,-6,13,12,.059,8),
                (9,.105,6,7,2,-13,29,-16,.306,-9),(18,*rest)],
        'Death':[(0,*rest),(4,.09,-11,6,-4,-9,13,8,.07,8),(12,-.22,26,12,-27,9,-17,-15,-.18,-7)]}
    for label,poses in actions.items():
        action = bpy.data.actions.new(label)
        action.use_fake_user = True
        actor.animation_data.action = action
        for frame,lift,lean,twist,bank,left,right,bend,magic,drag in poses:
            move('Root',h=lift)
            rotate('Root',bank=-46 if label=='Death' and frame==12 else 0)
            rotate('Chest',lean,twist,bank)
            rotate('Head',-.45*lean,-.6*twist if label!='Idle' else twist,-.42*bank)
            rotate('ArmL',left*.24,0,left)
            rotate('ForearmL',0,0,-left*.68)
            rotate('HandL',-left*.31,0,-left*.28-bank)
            rotate('ArmR',-right*.42,twist*.8,right)
            rotate('ForearmR',-.8*twist,twist,bend)
            rotate('HandR',0,0,-(right+bend)*.65)
            rotate('Hair',0,0,drag*.72)
            rotate('Train',0,-.6*drag,.23*drag)
            rotate('VeilL',-left*.24,0,-left+drag*.42)
            rotate('VeilR',right*.42,0,-right+bank*1.7+drag*.97)
            rotate('Focus',drag*1.1,drag*6,-bend*.45)
            move('Focus',h=magic)
    actor.animation_data.action = bpy.data.actions['Idle']
    bpy.context.scene.frame_set(0)


def studio(scene,materials):
    scene.render.engine = 'CYCLES'
    scene.cycles.samples = 32
    scene.cycles.use_denoising = True
    scene.cycles.max_bounces = 5
    scene.render.resolution_x,scene.render.resolution_y = 1280,1760
    scene.render.resolution_percentage = 100
    scene.view_settings.view_transform = 'AgX'
    scene.view_settings.look = 'AgX - Medium High Contrast'
    scene.world = bpy.data.worlds.new('Winter twilight')
    scene.world.color = (.095,.135,.236)
    setup = bpy.data.collections.new('Studio  |  cameras and lights')
    scene.collection.children.link(setup)
    def place(data, at, target):
        obj = bpy.data.objects.new(data.name,data)
        setup.objects.link(obj)
        obj.location = xyz(at)
        obj.rotation_euler = (xyz(target)-obj.location).to_track_quat('-Z','Y').to_euler()
        obj.hide_set(True)
        return obj
    def camera(name, at, target, size):
        cam = bpy.data.cameras.new(name)
        cam.type,cam.ortho_scale = 'ORTHO',size*UNIT
        cam.clip_start = (xyz(at)-xyz(target)).length-UNIT*4.2
        return place(cam,at,target)
    scene.camera = camera('Hero', (4.8,6.89,23),(.083,3.72,0),8.74)
    camera('Portrait', (5,7.7,19),(0,5.98,0),3.74)
    camera('Reverse', (-11,7.1,-21),(0,3.72,0),8.74)
    for name,pos,target,energy,size,tint in [
        ('Softbox',(-4,10,6),(0,5,0),93,1.4,(1,.81,.65)),
        ('Skylight',(5,7,4),(0,4,0),52,1.8,(.52,.79,1)),
        ('Frost edge',(3,7,-4),(0,5,0),196,1.1,(.26,.68,1)),
        ('Sunrise',(-5,4,-4),(0,4,0),138,1.3,(1,.5,.33)),
        ('Bounce',(0,1,5),(0,3,0),28,1.5,(.82,.7,1))]:
        lamp = bpy.data.lights.new(name,'AREA')
        lamp.shape,lamp.size,lamp.color,lamp.energy = 'DISK',size,tint,energy
        place(lamp,pos,target)

    # A circular cyclorama keeps the studio usable with the rear camera too.
    stage = Part('Studio  |  Cyclorama','Root')
    backdrop = material('Velvet backdrop',.98)
    backdrop.node_tree.nodes.get('Principled BSDF').inputs['Specular IOR Level'].default_value = .04
    materials['stage'] = backdrop
    stage.lathe([(-.076,.01,.01,0),(-.076,4.5,4.5,0),(-.076,6,6,0),(.12,7.2,7.2,0),
                (1,7.9,7.9,0),(2.3,8.1,8.1,0),(4,8.15,8.15,0),(8,8.15,8.15,0),(18,8.15,8.15,0)],
                lambda u,v,p:mix('0a1022','1b3559',bell((p.y-3.2)/2.8)),'stage',n=80,steps=2,flip=True,caps=False)
    stage.lathe([(-.082,1.89,1.89,0),(-.056,1.94,1.94,0),(-.013,1.88,1.88,0),
                 (-.002,1.83,1.83,0)],'213357',n=88)
    for radius,r,tint,h in [(1.911,.019,BRASS,-.044),(1.809,.011,GOLD,-.003),
                             (1.626,.008,SKY,0),(1.267,.007,GOLD,-.003)]:
        stage.ring((0,h,0),radius,radius,r,tint,pitch=pi/2,steps=112)
    for i in range(48):
        a = i*pi/24
        p = V((cos(a),0,sin(a)))
        stage.line([p*1.665,p*(1.77 if i%4==0 else 1.719)],.009,steps=1,ref=UP)
    scenery = stage.make(materials,None)
    bpy.context.collection.objects.unlink(scenery)
    setup.objects.link(scenery)
    scenery.hide_set(True)


def build(root):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version = 0
    scene = bpy.context.scene
    scene.render.fps = 30
    scene.frame_start,scene.frame_end = 0,60
    actor = skeleton()
    materials = palette()
    pieces = [*face(),*hair(),*circlet(),*torso(),*boots(),*skirt(),*arms(),*relics()]
    models = [part.make(materials,actor) for part in pieces]
    animate(actor)
    studio(scene,materials)
    # Open in a coloured, framed modelling view; the stage is render-only.
    for area in bpy.context.screen.areas:
        if area.type=='VIEW_3D':
            view = area.spaces.active
            view.region_3d.view_location = xyz((0,3.76,0))
            view.region_3d.view_rotation = scene.camera.rotation_euler.to_quaternion()
            view.region_3d.view_distance = 3.56
            view.region_3d.view_perspective = 'ORTHO'
            view.overlay.show_overlays = False
            view.shading.color_type = 'VERTEX'
            view.shading.show_cavity = True
    source = root/'art/Characters/2.blend'
    export = root/'client/Media/Models/Characters/2.glb'
    for path in (source,export):
        path.parent.mkdir(parents=True,exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=str(source),compress=True)
    # Reduce only the game copy. Preserve tiny inlays, the eyes and the fingers.
    bpy.ops.object.select_all(action='DESELECT')
    for obj in models:
        obj.select_set(True)
        bpy.context.view_layer.objects.active = obj
        category = int(obj.name[:2])
        if category in (2,17,18,20):
            continue
        decimate = obj.modifiers.new('Tabletop','DECIMATE')
        decimate.ratio = .22 if category==1 else .37 if category in (3,4,8,11,12,13) else .54
        bpy.ops.object.modifier_move_to_index(modifier=decimate.name,index=0)
        bpy.ops.object.modifier_apply(modifier=decimate.name)
    bpy.context.view_layer.objects.active = models[0]
    bpy.ops.object.join()
    body = bpy.context.active_object
    body.name = 'Shuoyue'
    actor.select_set(True)
    bpy.ops.export_scene.gltf(filepath=str(export),export_format='GLB',use_selection=True,
        export_animations=True,export_animation_mode='ACTIONS',export_vertex_color='ACTIVE',
        export_force_sampling=True,export_anim_single_armature=True,export_frame_step=1,
        export_yup=True,export_normals=True,export_materials='EXPORT')
