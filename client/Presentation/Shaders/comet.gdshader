shader_type canvas_item;
render_mode blend_premul_alpha,unshaded;

uniform vec2 extent;
uniform float distance_px;
uniform float strength = 1.;
uniform float bend;
uniform float progress;
uniform vec4 tint : source_color;
uniform bool cryo;
uniform bool flame;

float hash(vec2 v) {
    vec3 h=fract(v.xyx*vec3(.1031,.103,.0973));
    h+=dot(h,h.yzx+19.19);
    return fract((h.x+h.y)*h.z);
}
float cloud(vec2 p) {
    vec2 cell=floor(p), f=fract(p);
    f=f*f*(3.-2.*f);
    return mix(mix(hash(cell),hash(cell+vec2(1,0)),f.x),
        mix(hash(cell+vec2(0,1)),hash(cell+1.),f.x),f.y);
}
float aura(float x,float k) {return exp(-abs(x)*k);}

void fragment() {
    float u=clamp((progress-.12)/.88,0.,1.);
    u=u*(.61+.39*u);
    vec2 p=(UV-.5)*extent+vec2(distance_px*.5,0.);
    float curve=clamp(p.x/distance_px,-.18,1.18);
    float wave=4.*curve*(1.-curve)*bend;
    float dx=p.x-u*distance_px;
    vec2 q=(p-vec2(u*distance_px,4.*u*(1.-u)*bend))/strength;
    float radius=length(q);
    float heat=smoothstep(0.,.15,progress);
    vec3 hot=cryo?vec3(.78,.96,1.):flame?vec3(1.,.76,.26):mix(tint.rgb,vec3(1.),.6);
    float back=-dx/strength;
    float y=(p.y-wave)/strength;
    float tail=smoothstep(-6.,14.,back)*(1.-smoothstep(32.,260.,back))*smoothstep(-13.,10.,p.x);
    float f=cloud(vec2(back*.025+progress*8.,y*.049));
    float warp=cloud(vec2(back*.065-progress*13.,y*.075+f));
    float edge=y+sin(back*.049+progress*8.)*6.+(f-.5)*21.;
    float fire=abs(edge)+(warp-.5)*15.;
    float vein=sin(back*.055-progress*13.)*13.;
    float rope=abs(abs(y)-abs(vein));
    vec3 ink=tint.rgb*(.5*aura(y,.032)+.6*aura(rope,.58));
    ink+=hot*(.8*aura(y,.32)+.53*aura(rope,.96));
    if(flame) {
        ink=tint.rgb*(.74*aura(y,.034)+1.21*aura(fire,.093)+.43*aura(edge+15.*warp,.16));
        ink+=hot*(.7*aura(fire,.18)+.57*aura(edge-7.*f,.26));
    }
    if(cryo) {
        float flank=abs(abs(y)-(.13*back+3.));
        ink=tint.rgb*(.51*aura(y,.044)+.92*aura(flank,.48)+.27*aura(flank-3.,.7));
        ink+=hot*(.65*aura(y,.57)+.32*aura(flank*.75+2.*sin(back*.19),.4));
    }
    ink*=tail;
    // Staggered embers and frost splinters peel away from the curved trail.
    vec2 cell=vec2((back-130.*progress)*.046,(y+17.*sin(progress*9.))*.059);
    vec2 seed=floor(cell);
    float a=hash(seed),b=hash(seed+3.);
    vec2 s=abs(fract(cell)-vec2(.25+.5*a,.2+.6*b));
    float fleck=aura(s.x*.37+s.y,17.);
    ink+=mix(hot,tint.rgb,a)*fleck*step(.38,b)*tail*4.*(1.-smoothstep(22.,77.,abs(y)));
    ink+=tint.rgb*(.46*aura(radius,.028)+.31*aura(radius,.063));
    float cover=tail*aura(y,.046)*.63;
    if(cryo) {
        vec2 d=normalize(vec2(distance_px,4.*(1.-2.*u)*bend));
        vec2 xy=vec2(dot(q,d),dot(q,vec2(-d.y,d.x)));
        float h=abs(xy.y)+abs(xy.x+6.)*.32;
        float cut=1.-smoothstep(14.,15.,h);
        float side=step(xy.y,0.);
        cover=max(cover,cut);
        vec3 facet=mix(vec3(.03,.34,.78),tint.rgb,.77*side);
        ink=mix(ink,facet*(.76+.37*step(0.,xy.x+6.)),cut);
        ink+=hot*(aura(h-14.,.92)+aura(xy.y,.78)*cut+aura(h-6.,.83)*.42);
    } else {
        float r=radius+(warp-.5)*9.+(f-.5)*8.;
        cover=max(cover,1.-smoothstep(18.,27.,r));
        ink+=tint.rgb*(.76*aura(r-19.,.18)+.33*aura(r-28.,.22));
        ink+=hot*(1.-smoothstep(8.,21.,r))+.75*vec3(1.)*aura(radius,.093);
        if(flame)ink*=vec3(1.07,.72,.52);
    }
    ink+=hot*aura(q.y,.56)*aura(radius,.034)*.65;
    COLOR=vec4((1.-exp(-1.19*ink))*heat,cover*heat);
}
