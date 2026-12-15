shader_type canvas_item;
render_mode unshaded;
uniform float phase = 0.;
uniform float glint = 0.;
uniform vec4 hue : source_color;
uniform bool summon = false;

float spark(vec2 p) {
    vec3 h=fract(p.xyx*vec3(.4291,.3137,.9231));
    h+=dot(h,h.yzx+33.33);
    return fract((h.x+h.y)*h.z);
}
void fragment() {
    vec4 ink=COLOR;
    float streak=UV.x-UV.y*.34+.49-glint*1.66;
    vec3 surface=ink.rgb+vec3(.18,.146,.077)*exp(-abs(streak)*14.);
    float body=summon?length((UV-.5)*vec2(1.6,1.3)):.27*UV.x+.76*UV.y;
    float cut=body+.063*spark(floor(UV*vec2(42.,60.)))+.032*sin(UV.x*17.+phase*5.);
    float d=cut-phase*1.31+.052;
    float edge=exp(-abs(d)*19.)*smoothstep(.01,.21,phase);
    surface+=edge*(hue.rgb*1.3+vec3(.52,.34,.2));
    COLOR=vec4(surface,ink.a*smoothstep(-.05,.015,d));
}
