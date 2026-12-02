layout(location = 0) in vec3 aPos;
layout(location = 1) in float aPlate;
layout(location = 2) in float aBegin;
layout(location = 3) in float aExtra;

uniform mat4 uViewProj;
uniform float uLift;

out vec3 vPresent;
out vec3 vPaleo;
out float vAlpha;

void main() {
    // Crust that has not formed yet (or a terrane not yet in the model) is
    // collapsed outside the clip volume; it fades in over a few percent of
    // its age so it does not pop.
    float age = aBegin - uTime;
    if (age < 0.0) {
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        vPresent = aPos;
        vPaleo = aPos;
        vAlpha = 0.0;
        return;
    }
    vAlpha = clamp(age / max(2.0, aBegin * 0.03), 0.0, 1.0);
    vec3 p = rotateByPlate(aPos, aPlate);
    vPresent = aPos;
    vPaleo = p;
    gl_Position = uViewProj * vec4(p * uLift, 1.0);
}
