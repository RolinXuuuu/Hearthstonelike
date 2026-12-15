shader_type spatial;
render_mode unshaded,cull_disabled;
uniform vec4 bright : source_color;
uniform vec4 dark : source_color;
uniform float charge;
uniform float phase;
varying vec2 point;
void vertex(){point=VERTEX.xy*vec2(9.,6.85);}
void fragment(){
    vec3 n=normalize(NORMAL);
    float bevel=abs(point.x)+abs(point.y);
    float edge=smoothstep(.8,1.,bevel);
    float face=clamp(.48+dot(n,vec3(-.49,.69,.03)),0.,1.);
    float slash=point.x+point.y*.59;
    float sweep=exp(-abs(slash+1.5-4.*fract(TIME*.21-phase)) * 14.);
    float core=exp(-bevel*3.6);
    vec3 paint=mix(dark.rgb,bright.rgb,face*.77+.16*edge);
    paint+=bright.rgb*(.14*edge+core*.53+charge*.21);
    paint+=vec3(.84,.97,1.)*(sweep*.56+.43*core+charge*.45);
    ALBEDO=paint;
}
