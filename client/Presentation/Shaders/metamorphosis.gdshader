shader_type spatial;
render_mode unshaded, blend_add, depth_draw_never, cull_disabled;

uniform float phase;
uniform float horizon;
uniform vec4 tint : source_color;
float streak(float d,float w) {
    return exp(-abs(d)*w)+.21*exp(-abs(d)*w*.22);
}
float seed(float k) { return fract(sin(k*93.52+4.27)*8659.387); }

void fragment() {
    vec2 p=vec2(UV.x-.5,.5-UV.y)*3.05;
    float t=phase;
    float k=smoothstep(0.,.13,t)*(1.-smoothstep(.79,1.,t));
    float r=length(p),a=atan(p.y,p.x+.0001);
    float pulse=sin(t*3.14159265);
    vec3 col=vec3(0.);
    float rail=streak(p.y-horizon,98.)*(1.-smoothstep(.59,.94,abs(p.x)));
    col+=rail*(tint.rgb+vec3(.53));
    col+=tint.rgb*.22*exp(-abs(p.y-horizon)*7.-abs(p.x)*1.9);
    for(int i=0;i<3;i++) {
        float j=float(i);
        float orbit=.74+.087*j+.035*sin(a*3.+t*8.-j*1.2)-.13*cos(t*6.283);
        float tail=fract(a/6.2831853+.33333*j-1.23*t);
        col+=mix(tint.rgb,vec3(1.,.68,.29),j*.38)*streak(r-orbit,112.)*pow(tail,2.7);
    }
    for(int i=0;i<24;i++) {
        float j=float(i);
        float life=clamp((t-.46*seed(j+13.))/.52,0.,1.);
        float angle=j*2.39996+life*.73;
        vec2 q=p-vec2(cos(angle),sin(angle))*(.43+life*(.51+.4*seed(j)));
        float diamond=abs(q.x)+.58*abs(q.y);
        vec3 dust=mix(vec3(1.,.72,.29),tint.rgb,seed(j+91.));
        col+=dust*exp(-diamond*53.)*sin(life*3.14159265)*3.8;
    }
    ALBEDO=col*(k+.19*pulse);
    ALPHA=1.;
}
