shader_type spatial;
render_mode unshaded;

uniform sampler2D art : source_color, filter_linear_mipmap;
uniform bool oval;
uniform float foil;

void fragment() {
    vec2 p=UV*2.-1.;
    vec2 q=(1.-abs(p))*vec2(1.26,1.);
    float d=oval?1.-length(p):min(min(q.x,q.y),(q.x+q.y-.22)*.7071);
    if(d<0.)discard;
    vec2 slope=NORMAL.xy;
    vec2 uv=.5+p*.465+slope*vec2(.115,-.115);
    vec3 color=texture(art,uv).rgb;
    float a=p.x-.54*p.y+slope.x*5.+slope.y*1.7;
    float sheen=exp(-abs(a)*5.);
    vec3 spectrum=.5+.5*cos(vec3(0.,2.,4.)+a*5.+p.y*3.);
    color*=.76+.24*smoothstep(.045,.19,d);
    color+=(vec3(.072,.059,.049)+spectrum*foil*.19)*sheen;
    color+=max(0.,-.64*p.y-.36*p.x-.4)*vec3(.16,.19,.23);
    vec3 metal=vec3(.57,.30,.12)+vec3(.33,.30,.24)*(.5+.5*cos(atan(p.y,p.x+.00001)*3.+a*2.));
    metal+=vec3(.59,.49,.3)*exp(-abs(d-.024)*132.);
    metal*=.36+.64*smoothstep(.0,.015,d);
    ALBEDO=mix(metal,color,smoothstep(.046,.054,d));
}
