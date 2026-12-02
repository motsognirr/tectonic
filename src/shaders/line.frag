in float vVisible;
flat in int vKind;
out vec4 fragColor;

uniform vec4 uColors[8];
uniform float uAlpha;

void main() {
    if (vVisible < 0.0)
        discard;
    vec4 c = uColors[vKind];
    fragColor = vec4(c.rgb, c.a * uAlpha);
}
