layout(location = 0) in vec3 aPos;
layout(location = 1) in float aPlate;
layout(location = 2) in float aBegin;
layout(location = 3) in float aKind;

uniform mat4 uViewProj;
uniform vec3 uCamPos;
uniform float uLift;

out float gVisible;
out float gKind;

void main() {
    vec3 p = aPos;
    float visible = aBegin - uTime;  // lines without a begin time carry a large one
    p = rotateByPlate(p, aPlate);
    // Points beyond the horizon are hidden in the fragment shader.
    gVisible = min(visible, (dot(p, uCamPos) - 1.0) * 1000.0);
    gKind = aKind;
    gl_Position = uViewProj * vec4(p * uLift, 1.0);
}
