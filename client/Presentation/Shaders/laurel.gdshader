shader_type canvas_item;
render_mode unshaded;

uniform vec4 tint : source_color;
uniform vec4 crest : source_color;
uniform float opening = 0.0;
uniform float intensity = 1.0;
uniform float pulse = 0.0;

float hash(float n) { return fract(sin(n*13.678)*43758.54); }
void fragment() {
    vec2 p=(UV*vec2(1600.,900.)-vec2(800.,332.))*.002;
    float r=length(p);
    float a=atan(p.y,p.x+.0001);
    float fan=.5+.5*sin(32.*a+sin(9.*a-.5*TIME)*2.+TIME*.22);
    float rays=pow(fan,5.)*.36+pow(.5+.5*cos(15.*a-TIME*.33),9.)*.51;
    float shine=exp(-max(0.,r-.35)*3.2)*(.23+.52*rays+pulse*.49);
    float bits=0.;
    for (int i=0;i<2;i++) {
        float sectors=41.+float(i)*24.;
        float band=(a/6.283185+.5)*sectors;
        float seed=hash(floor(band)+sectors*11.);
        float u=fract(seed+TIME*(.11+seed*.12));
        vec2 d=vec2((fract(band)-.5)*.12, r-.31-u*1.12);
        bits+=max(0.,1.-abs(d.x)*260.-abs(d.y)*79.)*(1.-u)*2.;
    }
    vec3 base=vec3(.036,.037,.068);
    float dial=abs(r-(.395+.14*opening));
    float teeth=pow(max(0.,cos(60.*a+opening*3.14)),6.);
    float engraved=exp(-dial*370.)*.14+teeth*exp(-dial*47.)*.19;
    float wave=exp(-abs(r-.17-opening*.81)*39.)*(1.-opening);
    vec3 col=base+tint.rgb*intensity*(shine+bits);
    col+=crest.rgb*(wave*.57+engraved*opening+exp(-dial*6.)*.12)*(.54+.46*intensity);
    COLOR=vec4(col,(.82+.14*smoothstep(.75,1.7,r))*COLOR.a);
}
