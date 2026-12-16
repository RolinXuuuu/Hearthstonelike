shader_type spatial;
render_mode unshaded, cull_disabled;

uniform float flash = 0.0;
uniform float ash = 0.0;
uniform float ice = 0.0;
uniform float ink = 0.0;
uniform float timber = 0.0;
varying vec3 pos;

void vertex() {pos=VERTEX;}
float grain(vec2 p) {
    vec3 q=fract(p.xyx*vec3(.1031,.1030,.0973));
    q+=dot(q,q.yzx+33.33);
    return fract((q.x+q.y)*q.z);
}
void fragment() {
    vec3 n=FRONT_FACING?NORMAL:-NORMAL;
    vec3 dir=normalize(vec3(-.46,.72,.6));
    float edge=pow(max(0.,1.-abs(n.z)),3.);
    float glow=dot(n,dir);
    vec3 paint=COLOR.rgb;
    if(OUTPUT_IS_SRGB)paint=pow(paint,vec3(.455));
    float bands=sin(pos.y*38.+2.*sin(pos.x*3.7+pos.y)+sin(pos.y*18.));
    float wood=timber*step(paint.g,paint.r)*step(paint.b,paint.g);
    paint*=.96+.07*grain(floor(pos.xy*180.))+wood*.078*bands;
    if(timber>0.) {
        vec2 uv=(pos.xy-vec2(0.,.5))/vec2(6.,4.);
        float corner=smoothstep(.42,1.38,length(uv));
        paint*=1.06-.30*corner;
        if(paint.g>paint.r*1.55 && paint.b>paint.r*1.45) {
            float weave=sin(pos.y*265.)*sin(pos.x*255.);
            paint*=1.+.024*weave+.045*sin(uv.x*6.+sin(uv.y*4.));
            paint+=vec3(.015,.049,.048)*(1.-corner);
        }
    }
    vec3 c=paint*(.71+.36*max(glow,0.)+.103*smoothstep(.58,.64,glow));
    c+=edge*vec3(.13,.104,.072)+vec3(.21,.138,.09)*pow(max(glow,0.),16.);
    c=mix(c,vec3(.15,.72,1.)*(.63+edge),ice*.59);
    c=mix(c,c*.36,ink);
    float mask=pos.y*.34+grain(floor(pos.xy*41.))*.32;
    if(ash>0. && mask<ash)discard;
    if(ash>0. && mask<ash+.052)c=ice>.0?vec3(.61,.99,1.):vec3(1.,.61,.11);
    ALBEDO=mix(c,vec3(1.,.94,.78),flash);
}
