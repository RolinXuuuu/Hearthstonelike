shader_type canvas_item;
render_mode blend_add,unshaded;

uniform float progress;
uniform vec4 tint : source_color;
uniform bool cryo;
uniform bool flame;

float hash(float x){return fract(sin(x*73.7+18.5)*4782.31);}
float aura(float x,float k) {return exp(-abs(x)*k);}
void fragment() {
    float t=progress,expand=1.-pow(1.-t,3.);
    vec2 p=(UV-.5)*2.;
    float r=length(p),a=atan(p.y,p.x+.00001);
    float e=sin(11.*a+2.4*t)*sin(7.*a-4.4*t)*.043+sin(29.*a)*.012;
    vec3 hot=flame?vec3(1.,.65,.16):mix(tint.rgb,vec3(1.),.76);
    float fade=1.-smoothstep(.23,.95,t);
    float ring=.12+.68*expand;
    float shock=aura(r-ring,66.)*.55+aura(r-ring,21.)*.42;
    float tongues=aura(r-ring*.78+e,20.)*(.57+e*9.);
    vec3 light=tint.rgb*(shock+1.63*aura(r,4.)+tongues)*(1.-smoothstep(.05,.52,t));
    float rays=pow(abs(sin(a*(cryo?3.:5.)+.31)),28.);
    light+=hot*(rays*aura(r,3.)*4.+aura(p.y-.14*p.x,47.)*aura(r,3.)*2.)*(1.-smoothstep(0.,.36,t));
    for(int i=0;i<3;i++) {
        float k=float(i);
        float n=cryo?12.+6.*k:15.+8.*k;
        float sector=(a/6.2831853+.5)*n+k*.27;
        float id=floor(sector)+32.*k;
        float speed=hash(id+11.),size=hash(id+2.);
        float front=.085+(.25+.55*speed)*expand;
        vec2 q=vec2((fract(sector)-.5)*6.2831853*r/n,r-front);
        float line=abs(q.x+q.y*(size-.5)*t*.95);
        float blade=line+abs(q.y)*(cryo?.19:.08);
        float width=(cryo?.029:.012)*(.4+size)*(.92-.75*t);
        float shard=(1.-smoothstep(width,width+.005,blade))+.35*aura(blade,81.);
        vec3 face=mix(hot,tint.rgb,smoothstep(-.001,.001,q.x));
        if(flame)shard+=aura(length(q),62.)*2.;
        light+=face*shard*smoothstep(.03,.17,r);
    }
    COLOR=vec4(1.-exp(-light*.81),fade*(1.-smoothstep(.86,1.,r)));
}
