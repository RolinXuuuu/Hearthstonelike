shader_type spatial;
render_mode unshaded;
uniform sampler2D face : source_color,filter_linear;
uniform float lift = 0.;
void fragment() {
    vec4 c=texture(face,UV);
    if(c.a<.85)discard;
    float a=UV.x*.88+UV.y*.42+NORMAL.x*.7;
    float reflectance=exp(-pow(abs(a-.83)*5.,2.));
    ALBEDO=c.rgb*(.95+.11*lift)+vec3(.24,.19,.11)*reflectance*(.04+lift);
}
