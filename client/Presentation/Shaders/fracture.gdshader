shader_type canvas_item;
render_mode unshaded,blend_add;

uniform float progress = 0.;
uniform bool restore = false;
uniform vec4 glass : source_color = vec4(.24,.7,1.,1.);

float hash(float n){return fract(sin(n*78.1+141.7)*42153.61);}
float glow(float d,float falloff){return exp(-abs(d)*falloff);}

void fragment(){
    vec2 p=(UV-.5)*2.;
    float r=length(p), a=atan(p.y,p.x+.00001);
    float t=progress;
    float spread=1.-(1.-t)*(1.-t);
    float fade=1.-smoothstep(.34,1.,t);
    float front=restore?.7-.22*spread:.39+.51*spread;
    float lens=glow(r-front,39.)*.34+glow(r-front,110.)*.63;
    vec3 light=glass.rgb*(lens*(.48+.52*pow(abs(cos(a*3.+t)),6.))+.13*glow(r-.45,9.));
    vec2 hex=abs(p);
    float edge=max(hex.y,dot(hex,vec2(.8660254,.5)));
    float boundary=restore?max(.001,.46*spread):.423+.034*spread;
    float facets=pow(min(edge/boundary,1.),4.)*(1.-smoothstep(boundary-.005,boundary+.012,edge));
    light+=glass.rgb*(.55*facets+glow(edge-boundary,149.))*(restore?1.:1.-smoothstep(.05,.42,t));
    for(int j=0;j<2;j++) {
        float n=13.+float(j)*8.;
        float lane=(a/6.2831853+.5)*n+float(j)*.35;
        float seed=floor(lane)+float(j)*37.;
        float v=hash(seed+3.);
        float speed=.18+.33*hash(seed+17.);
        float radial=restore?.81-speed*spread:.38+speed*spread;
        vec2 q=vec2((fract(lane)-.5)*6.2831853*r/n,r-radial);
        float angle=(v-.5)*(3.+t*5.);
        q=mat2(vec2(cos(angle),sin(angle)),vec2(-sin(angle),cos(angle)))*q;
        float blade=abs(q.x)+abs(q.y)*.29;
        float cut=(.008+.025*v)*(1.-t*.74);
        float shard=1.-smoothstep(cut,cut+.005,blade);
        vec3 sheen=mix(glass.rgb,vec3(.96,1.,1.),smoothstep(-.007,.003,q.x));
        light+=sheen*(shard+.23*glow(blade-cut,66.))*smoothstep(0.,.1,t);
    }
    float flare=exp(-abs(p.y+p.x*.18)*72.-r*3.1);
    light+=vec3(.83,.98,1.)*(.84*flare+.41*glow(r,7.))*(1.-smoothstep(0.,.32,t));
    COLOR=vec4(light,fade*(.32+.68*smoothstep(.12,.45,r)));
}
