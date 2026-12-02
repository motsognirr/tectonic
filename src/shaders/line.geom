// Expands each line segment into a screen-aligned quad, because core-profile
// OpenGL only guarantees one-pixel lines.
layout(lines) in;
layout(triangle_strip, max_vertices = 4) out;

in float gVisible[];
in float gKind[];
out float vVisible;
flat out int vKind;

uniform vec2 uViewport;
uniform float uWidths[8];

void main() {
    vec4 a = gl_in[0].gl_Position;
    vec4 b = gl_in[1].gl_Position;
    if (a.w <= 0.0 || b.w <= 0.0)
        return;
    if (gVisible[0] < 0.0 && gVisible[1] < 0.0)
        return;
    int kind = int(gKind[0] + 0.5);
    vec2 sa = a.xy / a.w * uViewport * 0.5;
    vec2 sb = b.xy / b.w * uViewport * 0.5;
    vec2 d = sb - sa;
    if (dot(d, d) < 1e-6)
        d = vec2(1.0, 0.0);
    vec2 n = normalize(vec2(-d.y, d.x)) * uWidths[kind] * 0.5;
    vec2 off = n / (uViewport * 0.5);
    vKind = kind;
    vVisible = gVisible[0]; gl_Position = vec4(a.xy + off * a.w, a.z, a.w); EmitVertex();
    vVisible = gVisible[0]; gl_Position = vec4(a.xy - off * a.w, a.z, a.w); EmitVertex();
    vVisible = gVisible[1]; gl_Position = vec4(b.xy + off * b.w, b.z, b.w); EmitVertex();
    vVisible = gVisible[1]; gl_Position = vec4(b.xy - off * b.w, b.z, b.w); EmitVertex();
    EndPrimitive();
}
