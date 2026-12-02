// A full-screen triangle; globe.frag ray-traces the ocean sphere and the
// atmosphere so the globe stays perfectly round at any zoom.
out vec2 vNdc;

void main() {
    vec2 positions[3] = vec2[3](vec2(-1.0, -1.0), vec2(3.0, -1.0), vec2(-1.0, 3.0));
    vNdc = positions[gl_VertexID];
    gl_Position = vec4(vNdc, 0.0, 1.0);
}
