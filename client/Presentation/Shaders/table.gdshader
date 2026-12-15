shader_type canvas_item;
render_mode unshaded;

uniform bool frost;
float line(float d,float width) {return 1.-smoothstep(width,width+1.2,abs(d));}
void fragment() {
    vec2 p=UV*vec2(1600.,900.)-vec2(800.,398.);
    float l=length(p);
    float a=atan(p.y,p.x);
    vec4 stone=texture(TEXTURE,(UV-vec2(.5,.4422))*(frost?vec2(.85,.85):vec2(.99,.958))+vec2(.5,.51));
    vec3 glow=frost?vec3(.42,.92,1.):vec3(1.,.84,.47);
    float vignette=smoothstep(.27,.72,length(vec2(UV.x-.5,(UV.y-.442)*.97)));
    stone.rgb*=1.-.46*vignette;
    stone.rgb=mix(stone.rgb,vec3(.034,.027,.081),.45*smoothstep(.78,1.,UV.y));
    float ring=line(l-117.,.7)+line(l-124.,.35)+line(l-48.,.7);
    float arc=abs(fract(a*7.63944+.5)-.5);
    float rose=abs(fract(a*1.27324+.5)-.5);
    ring+=step(arc,.035)*step(104.,l)*step(l,114.);
    ring+=line(l-(26.+77.*exp(-rose*6.)),1.05)+line(l-16.,1.);
    float stroke=1.-smoothstep(450.,561.,abs(p.x));
    float moving=exp(-abs(abs(p.x)-mod(TIME*103.,1030.))*.009);
    stone.rgb*=1.-.36*line(p.y,1.7)*stroke;
    stone.rgb+=glow*(.16*min(1.,ring)+stroke*line(p.y,.45)*(.52+.35*moving));
    stone.rgb+=glow*stroke*exp(-abs(p.y)*.11)*(.08+.22*moving);
    COLOR=stone;
}
