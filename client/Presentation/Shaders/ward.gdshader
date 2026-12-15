shader_type canvas_item;
render_mode unshaded,blend_add;
uniform bool warded;
uniform bool chilled;
uniform bool ready;
varying vec4 tint;
void vertex(){tint=COLOR;}
void fragment(){
    vec2 p=UV*2.-1.;
    float r=length(p),a=atan(p.y,p.x+.0001);
    float rim=exp(-abs(r-.837)*37.);
    float gleam=pow(max(0.,cos(a*2.+TIME*2.)),5.);
    float shell=pow(min(1.,r),6.)*(1.-smoothstep(.83,.97,r));
    vec3 c=vec3(0.);
    if(warded)c+=vec3(1.,.71,.13)*(.39*shell+.8*rim+.32*gleam*shell);
    if(ready)c+=vec3(.22,.94,.39)*(.54+.15*sin(4.*TIME))*exp(-abs(r-.878)*24.);
    if(chilled)c+=vec3(.2,.74,1.)*(rim+(.58+.37*cos(19.*a))*shell);
    COLOR=vec4(c*tint.rgb,tint.a);
}
