shader_type spatial;
render_mode unshaded, cull_disabled;
uniform float phase=1.;
varying float distance_along;
void vertex(){distance_along=(VERTEX.x+VERTEX.y)/3.05;}
void fragment(){
    float delta=phase*1.7-.19-distance_along;
    float power=exp(-abs(delta)*(delta<0.?42.:7.));
    if(phase>=1.||power<.045)discard;
    ALBEDO=vec3(.015,.39,.48)*power+vec3(.53,.95,.85)*power*power;
    ALPHA=clamp(4.*power,0.,1.);
}
