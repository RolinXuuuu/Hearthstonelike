shader_type canvas_item;
render_mode unshaded;
uniform float sides = 6.;
uniform vec4 tint : source_color;
varying vec4 light;
void vertex(){light=COLOR;}
void fragment(){
    vec2 p=(UV-.5)*2.;
    float turn=TAU/sides;
    float angle=atan(p.x,p.y+.0001);
    float face=floor(angle/turn)*turn+turn*.5;
    float r=cos(angle-face)*length(p)/cos(turn*.5);
    float key=.45-.52*cos(face-.6);
    float d=fwidth(r);
    float wedge=1.-abs(angle-face)*2./turn;
    vec3 frame=vec3(.29,.12,.065)+vec3(.86,.62,.34)*key;
    frame+=vec3(.66,.56,.39)*exp(-abs(r-.89)*43.);
    frame*=1.-.81*step(.945,r);
    vec3 stone=tint.rgb*(.56+.55*key+.22*wedge);
    stone+=vec3(.62,.67,.68)*pow(max(0.,1.-length(p+vec2(.36,.5))*2.5),2.);
    stone+=.35*tint.rgb*exp(-abs(r-.64)*10.);
    stone=mix(stone,tint.rgb*(.88-.21*p.y),1.-smoothstep(.44,.52,r));
    vec3 rgb=mix(stone,frame,smoothstep(.73,.77,r));
    COLOR=light*vec4(rgb,1.-smoothstep(1.-d,1.,r));
}
