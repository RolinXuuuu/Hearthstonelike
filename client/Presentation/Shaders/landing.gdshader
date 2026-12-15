shader_type canvas_item;
render_mode unshaded,blend_add;
void fragment() {
    vec2 p=UV*2.-1.;
    float r=length(p);
    float a=atan(p.y,p.x+.00001);
    float beat=sin(TIME*4.)*.5+.5;
    float ring=exp(-abs(r-.793)*80.)+exp(-abs(r-.848)*170.);
    float ticks=pow(max(0.,cos(28.*a+TIME*2.)),12.)*exp(-abs(r-.89)*53.);
    float arc=pow(max(0.,cos(2.*a-TIME*3.)),5.);
    float flare=exp(-abs(r-.79)*12.)*(.55+.35*beat+arc);
    vec3 brass=vec3(1.,.78,.37)*ticks;
    vec3 mint=vec3(.19,.97,.81)*(flare+ring*(.5+arc));
    COLOR=vec4(brass+mint,1.);
}
