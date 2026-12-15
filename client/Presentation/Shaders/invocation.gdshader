shader_type spatial;
render_mode unshaded, blend_add, depth_draw_never, cull_disabled;

uniform float phase;
uniform int school;
uniform vec4 tint : source_color;

float rim(float r,float at,float k){return exp(-abs(r-at)*k);}
float crystal(vec2 p,vec2 size){return 1.-smoothstep(.66,1.08,dot(abs(p)/size,vec2(1.)));}
void fragment(){
    vec2 p=UV*2.-1.;
    float r=length(p),a=atan(p.y,p.x+.00001);
    float t=phase,u=1.-pow(1.-t,3.);
    float dir=(school%2==0)?1.:-1.;
    float wave=exp(-abs(t-.36)*12.);
    float inner=.23+.33*u, radius=.26+.60*u;
    float angular=a+dir*u*1.34;
    float spokes=6.,flow=0.;
    if(school==1){spokes=8.;flow=.038*cos(8.*angular);}
    if(school==2){spokes=5.;flow=.11*sin(5.*angular-r*9.)+.036*cos(17.*a+19.*t);}
    if(school==3){spokes=4.;flow=.12*pow(abs(cos(angular*2.)),15.);}
    if(school==4){spokes=12.;flow=.12*pow(abs(sin(angular*6.)),7.);}
    if(school==5){spokes=4.;flow=-.16*abs(sin(angular*2.));}
    if(school==6){spokes=2.;flow=.10*cos(angular*2.+r*7.);}
    if(school==7){spokes=7.;flow=.068*sin(39.*angular)+.042*cos(18.*a+23.*t);}
    if(school==8){spokes=3.;flow=.13*sin(3.*angular+r*10.-t*8.);}
    if(school==9){spokes=5.;flow=.100*sin(5.*angular+r*3.);}
    if(school==10){spokes=2.;flow=.15*sin(angular*2.+r*5.2);}
    if(school==11){spokes=6.;flow=.16*pow(abs(cos(angular*3.)),11.);}
    float crest=pow(max(0.,cos(angular*spokes)),6.);
    float teeth=pow(max(0.,cos(angular*spokes*4.)),5.);
    float flare=rim(r,inner+flow,42.)*(.28+1.52*crest)+rim(r,inner+flow,12.)*.85;
    flare+=rim(r,radius,85.)*(.14+teeth)+rim(r,radius-.06,26.)*(.18+.76*crest);
    float arc=mod(angular+PI/spokes,TAU/spokes)-PI/spokes;
    float facet=crystal(vec2(arc,r-inner-.10),vec2(.072,.098));
    float motes=0.;
    for(int i=0;i<3;i++){
        float d=float(i),n=7.+3.*d;
        float s=fract(t+d*.23);
        float theta=mod(a+dir*s*1.6+d*.61,TAU/n)-PI/n;
        motes+=crystal(vec2(theta,r-.37-s*.64),vec2(.036,.085))*(1.-s);
    }
    vec3 glow=tint.rgb*(flare+.37*rim(r,.36,6.)+.43*wave*rim(r,.5,4.));
    glow+=vec3(1.,.91,.69)*(facet+1.5*motes+wave*rim(r,inner,120.));
    ALBEDO=glow*.63;
    ALPHA=smoothstep(0.,.10,t)*(1.-smoothstep(.51,1.,t))*(1.-smoothstep(.88,1.,r));
}
