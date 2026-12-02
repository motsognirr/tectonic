// Subduction-zone teeth: triangles already in paleo coordinates.
layout(location = 0) in vec3 aPos;
layout(location = 3) in float aKind;

uniform mat4 uViewProj;
uniform vec3 uCamPos;
uniform float uLift;

out float vVisible;
flat out int vKind;

void main() {
    vVisible = dot(aPos, uCamPos) - 1.0;
    vKind = int(aKind + 0.5);
    gl_Position = uViewProj * vec4(aPos * uLift, 1.0);
}
