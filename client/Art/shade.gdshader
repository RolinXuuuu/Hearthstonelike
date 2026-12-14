shader_type canvas_item;
render_mode unshaded;
uniform bool hall;
varying vec4 tint;
void vertex(){tint=COLOR;}
void fragment() {
    vec3 picture=texture(TEXTURE,UV).rgb;
    float v=1.-smoothstep(.36,.84,length(UV-.5));
    if(hall) {
        picture=mix(picture,vec3(.022,.042,.094),.14+.46*smoothstep(.5,.94,UV.x));
        picture*=1.-.61*smoothstep(.70,1.,UV.y);
    } else picture*=.8;
    COLOR=tint*vec4(picture*(.45+.55*v),1.);
}
