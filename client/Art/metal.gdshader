shader_type canvas_item;
render_mode unshaded;

uniform vec2 extent;
uniform vec4 base : source_color;
uniform vec4 rim : source_color;
uniform float cut;
uniform float lip;
uniform bool round_shape;
uniform bool portrait;
uniform bool lit;
varying vec4 tint;
void vertex() {tint=COLOR;}

float grit(vec2 p) {
    vec3 q = fract(vec3(p.xyx)*vec3(.131, .137, .217));
    q += dot(q, q.yzx+19.19);
    return fract((q.x+q.y)*q.z);
}
void fragment() {
    vec2 p=(UV-.5)*extent;
    vec2 q=extent*.5-abs(p);
    float d=min(min(q.x,q.y),(q.x+q.y-cut)*.7071);
    if(round_shape) d=(1.-length(UV*2.-1.))*min(extent.x,extent.y)*.5;
    float emboss=clamp(-dot(normalize(vec2(.32,1.)),normalize(vec2(-dFdx(d),-dFdy(d))+.00001)), -1.,1.);
    float k=d/max(.1,lip);
    float grain=grit(floor(p));
    vec3 metal=rim.rgb*(.79+.45*emboss+.22*sin(11.*UV.x+UV.y*6.)+.085*grain);
    vec3 fill=base.rgb*(.80+.34*(1.-UV.y)+.046*grain+.11*cos(UV.x*6.28-3.14));
    fill*=1.-.40*exp(-max(0.,k-1.)*.68);
    fill+=.07*(1.-smoothstep(.06,.47,UV.y));
    if (portrait) {
        fill=texture(TEXTURE,UV).rgb;
        fill*=.69+.31*smoothstep(1.,3.75,k);
    }
    vec3 frame=mix(metal*.31,metal,smoothstep(.10,.27,k));
    frame+=vec3(.36,.32,.28)*exp(-pow(abs(k-.37)*9.,2.));
    frame*=1.-.52*smoothstep(.60,.8,k);
    frame+=metal*.9*exp(-pow(abs(k-.89)*18.,2.));
    vec3 col=mix(frame,fill,smoothstep(.92,1.08,k));
    if(lit) col+=vec3(.3,.6,.28)*(.7+.24*sin(TIME*4.))*exp(-abs(k-.5));
    COLOR=tint*vec4(col,smoothstep(-.5,1.,d));
}
