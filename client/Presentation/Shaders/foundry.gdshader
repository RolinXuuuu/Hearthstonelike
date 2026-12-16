shader_type spatial;
render_mode cull_disabled, ambient_light_disabled, specular_disabled;

uniform float hover = 0.0;
uniform float flash = 0.0;
uniform float ash = 0.0;
uniform float ice = 0.0;
uniform float ink = 0.0;
uniform float transmute = 0.0;
uniform float horizon = 0.0;
uniform vec4 prism_color : source_color = vec4(.22,.96,.78,1.);
varying vec2 position_on_table;
uniform bool tabletop = false;
uniform vec4 enamel : source_color = vec4(.18,.28,.32,1.);
uniform bool portrait = false;
uniform sampler2D illustration : source_color,filter_linear_mipmap;
varying vec3 local;

void vertex() {
    local = VERTEX;
    position_on_table=(MODEL_MATRIX*vec4(VERTEX,1.)).xy;
}
float grain(vec2 p) {
    vec3 s=fract(p.xyx*vec3(.1031,.1030,.0973));
    s+=dot(s,s.yzx+33.33);
    return fract((s.x+s.y)*s.z);
}
float noise2(vec2 p) {
    vec2 i=floor(p),f=fract(p);
    f=f*f*(3.-2.*f);
    return mix(mix(grain(i),grain(i+vec2(1,0)),f.x),mix(grain(i+vec2(0,1)),grain(i+1.),f.x),f.y);
}
float band(float a,float loc,float width){return exp(-abs(a-loc)*width);}
void fragment() {
    vec3 n=normalize(FRONT_FACING?NORMAL:-NORMAL);
    vec3 paint=COLOR.rgb;
    if(OUTPUT_IS_SRGB)paint=pow(max(paint,vec3(0.)),vec3(.4545));
    float metal=UV.x;
    float kind=UV.y;
    vec2 p=local.xy+local.z*vec2(.25,.51);
    float tooth=grain(floor(p*167.));
    float patina=noise2(p*8.5)*.6+noise2(p*31.)*.4;
    float scratch=noise2(vec2(p.x*.73+p.y,p.y*202.));
    float bevel=clamp(1.-n.z,0.,1.);
    bool cameo=portrait && metal>1.5;
    if(cameo) {
        paint=texture(illustration,UV-vec2(2.,0.)).rgb;
        metal=.12;
    } else if(kind>6.5) {
        vec2 field=local.xy-vec2(0.,.52);
        float r=length(field*vec2(.154,.245));
        float haze=noise2(p*1.3)*.34+noise2(p*3.8)*.14+noise2(p*13.)*.046;
        float streak=abs(sin(p.y*3.2+p.x*1.3+noise2(p*1.6)*7.3+noise2(p*3.9)));
        paint=mix(vec3(.105,.195,.26),vec3(.49,.56,.62),haze);
        paint+=vec3(.21,.12,.055)*smoothstep(-.7,1.8,field.y)*.73;
        paint*=1.24-.64*smoothstep(.24,1.3,r);
        paint+=.031*tooth+.025*exp(-streak*18.);
        paint+=vec3(.022,.04,.05)*sin(field.y*2.3+TIME*.34+2.*haze);
    } else if(kind>5.5) {
        float edge=max(abs(local.x)*1.04,abs(local.y+.81)*1.45);
        paint*=.93+.048*tooth+.08*patina-.18*smoothstep(.66,1.,edge);
    } else if(kind>4.5) {
        paint=enamel.rgb*(.92+.08*patina+.035*tooth+.1*cos(local.x*3.2));
    } else if(kind>1.5 && kind<2.5) {
        float warped=p.y*29.+noise2(p*vec2(.56,3.9))*2.6+sin(p.x*1.3)*.75;
        float fibre=noise2(vec2(p.x*2.,warped*4.));
        paint*=.60+.26*fibre+.18*sin(warped*1.7+fibre)+.19*scratch+.15*patina;
    } else if(kind>2.5) {
        float pore=noise2(p*117.);
        paint*=.78+.24*patina+.15*pore+.08*tooth;
        paint*=.81+.34*smoothstep(-.54,.14,p.y);
        n.xy+=(vec2(pore,tooth)-.5)*.034;
    } else {
        paint*=.76+.31*patina+.12*tooth+.07*scratch;
    }
    vec3 key=normalize(vec3(-.42,.63,.74));
    vec3 mirror=reflect(vec3(0.,0.,-1.),n);
    float lambert=max(0.,dot(n,key));
    float strip=mirror.y+.19*mirror.x+.08*p.x-.05*p.y;
    float gloss=.10+.82*metal;
    float rim=pow(bevel,2.8);
    vec3 reflection=(vec3(1.,.8,.48)*band(strip,.55,14.)*.57+
        vec3(.38,.78,1.)*band(strip,-.68,12.)*.4+vec3(.37,.22,.15)*band(strip,.30,15.))*gloss;
    reflection+=vec3(.83,.58,.28)*pow(max(0.,dot(mirror,key)),16.)*gloss;
    reflection+=vec3(.14,.28,.35)*rim+vec3(.26,.13,.06)*max(0.,-n.x)*bevel;
    vec3 surface=paint*(.29+lambert*.78+.12*n.y)+reflection*(.4+.65*patina);
    if(cameo)surface=paint*(.57+.47*lambert+.12*n.z)+reflection*.42;
    vec2 uv=SCREEN_UV-.5;
    vec3 bounce=vec3(.10,.175,.25)*max(n.x-.22,0.);
    if(tabletop){
        surface*=1.-.53*smoothstep(.32,.73,length(uv));
        surface*=.89+.15*noise2(p*1.43);
        surface+=vec3(.053,.029,.009)*max(0.,1.-length(uv+vec2(.3,.34))*1.8);
    }
    float crystal=step(.5,kind)*(1.-step(1.5,kind));
    vec3 glow=bounce+paint*crystal*(.37+.17*sin(TIME*2.4+p.y*4.))+hover*vec3(.22,.13,.055);
    if(transmute!=0.) {
        float edge=position_on_table.y-horizon+.09*(noise2(position_on_table*28.)-.5);
        if(edge*transmute<0.)discard;
        glow+=prism_color.rgb*band(edge,0.,13.)*1.4+vec3(.98,.98,.91)*band(edge,0.,56.);
    }
    float breakup=(local.y+2.)*.25+patina*.22;
    if(ash>0. && breakup<ash)discard;
    if(ash>0. && breakup<ash+.055)glow+=vec3(.87,.42,.04);
    surface=mix(surface,vec3(.16,.81,1.)*(.84+rim),ice*.48);
    surface*=1.-ink*.45;
    ALBEDO=surface;
    EMISSION=glow+surface*.47+vec3(1.,.88,.65)*flash;
}
void light() { DIFFUSE_LIGHT+=vec3(.55,.53,.50)*ATTENUATION; }
