shader_type spatial;
render_mode blend_add,unshaded,depth_draw_never,cull_disabled;

uniform float span;
uniform float phase;
uniform float arms;
uniform float width;
uniform vec2 extent;
uniform vec4 tint : source_color;

float hash(float x) { return fract(sin(87.73*x+19.23)*14476.09); }
float beam(float d,float size) {
    return exp(-abs(d)*size)+.26*exp(-abs(d)*size*.21);
}

void fragment() {
    vec2 p=(UV-.5)*extent;
    p.x+=.5*span;
    float t=phase;
    float v=clamp((t-.20)/.26,0.,1.);
    float head=mix(-.2,span-.58,v*v);
    float tail=clamp((t-.34)/.44,0.,1.);
    float d=(p.x+.17)/max(.35,span-.41);
    float trail=smoothstep(-.13,.07,d-tail)*(1.-smoothstep(head-.24,head+.1,p.x));
    float gate=smoothstep(.1,.34,t)*(1.-smoothstep(.48,.8,t));
    float s=clamp(d,0.,1.);
    vec3 col=vec3(0.);
    if(trail>0.) {
        float lines=0.;
        for(int i=0;i<4;i++) {
            if(float(i)>=arms)break;
            float strand=float(i)-(arms-1.)*.5;
            float curve=sin(s*3.14159265)*(.19+.08*strand)*sin(arms*7.);
            float side=strand*(.18+.37*(1.-s))*width+curve;
            lines+=beam(p.y-side,70.)*.86+beam(p.y-side-.064,88.)*.25;
        }
        float edge=abs(p.y)-(.47+.18*sin(s*3.14))*width;
        lines+=beam(edge,63.)*.54+beam(edge+.06,24.)*.13;
        col+=(tint.rgb*lines+vec3(.15,.12,.1)*lines*lines)*trail*gate;
    }
    if(t>=.46) {
        float age=clamp((t-.46)/.54,0.,1.);
        float pulse=1.-(1.-age)*(1.-age);
        vec2 q=p-vec2(span-.55,0.);
        float r=length(q);
        float a=atan(q.y,q.x+.00001);
        float rim=beam(r-(.24+pulse*1.12)*width,69.)*(.42+.58*abs(sin(a*3.)));
        float haze=exp(-r*3.3)*(1.-pulse);
        float spoke=0.;
        for(int i=0;i<2;i++) {
            float count=12.+float(i)*5.;
            float slice=(a/6.2831853+.5)*count+float(i)*.33;
            float id=floor(slice)+float(i)*26.;
            float spread=(.33+pulse*(.58+hash(id)*.85))*width;
            float dist=r-spread;
            float localAngle=(fract(slice)-.5)*6.2831853/count+.13*(hash(id+8.)-.5);
            float blade=abs(localAngle)*r+abs(dist)*(.08+.07*hash(id+2.));
            spoke+=beam(blade,68.)*(.9+.8*hash(id+21.));
        }
        float sparks=(rim*.6+spoke)*(1.-smoothstep(.31,1.,age));
        col+=tint.rgb*(sparks+haze)+vec3(.8,.91,1.)*max(0.,sparks-.65);
    }
    ALBEDO=col;
    ALPHA=1.;
}
