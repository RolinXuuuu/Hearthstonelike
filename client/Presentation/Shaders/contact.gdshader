shader_type spatial;
render_mode unshaded, cull_disabled, depth_draw_never;

void fragment() {
    vec2 p=UV*2.-1.;
    float soft=1.-smoothstep(.18,1.,length(p));
    float foot=1.-smoothstep(.25,.56,length(p*vec2(.97,2.4)));
    ALBEDO=vec3(.024,.046,.053);
    ALPHA=.53*soft+.35*foot;
}
