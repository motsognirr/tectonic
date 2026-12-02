in vec2 vNdc;
out vec4 fragColor;

uniform mat4 uInvViewProj;
uniform vec3 uCamPos;
uniform vec3 uOceanColor;
uniform vec3 uAirColor;
uniform float uHadean;  // 0..1, scattered protocrust and volcanism of the earliest Earth

void main() {
    vec4 a = uInvViewProj * vec4(vNdc, -1.0, 1.0);
    vec4 b = uInvViewProj * vec4(vNdc, 1.0, 1.0);
    vec3 origin = uCamPos;
    vec3 dir = normalize(b.xyz / b.w - a.xyz / a.w);

    float bq = dot(origin, dir);
    float c = dot(origin, origin) - 1.0;
    float disc = bq * bq - c;
    float closest = length(origin - dir * bq);

    if (disc < 0.0 || bq > 0.0) {
        // Outside the globe: a thin glow of atmosphere above the limb.
        float h = max(closest - 1.0, 0.0);
        float glow = exp(-h * 38.0) * (bq < 0.0 ? 1.0 : 0.0);
        vec3 space = vec3(0.03, 0.035, 0.05);
        fragColor = vec4(mix(space, uAirColor, glow * 0.85), 1.0);
        return;
    }

    float t = -bq - sqrt(disc);
    vec3 p = normalize(origin + dir * t);
    vec3 color = uOceanColor;

    // Long, faint swell pattern so the open ocean is not a flat fill.
    color *= 0.93 + 0.1 * fbm(p * 14.0, 3);

    if (uHadean > 0.0) {
        float n = fbm(p * 7.0 + vec3(uTime * 0.002));
        float islands = smoothstep(0.66, 0.70, n) * uHadean;
        vec3 rock = vec3(0.22, 0.20, 0.19);
        color = mix(color, rock, islands);
        float vents = smoothstep(0.74, 0.76, fbm(p * 23.0 - vec3(uTime * 0.004))) * islands;
        color = mix(color, vec3(1.0, 0.35, 0.08), vents * 0.85);
    }

    float ice = iceCover(p, false);
    color = mix(color, iceColor(false), ice);

    // Lighting, a soft specular glint and the atmosphere's rim.
    float light = globeLight(p);
    vec3 view = -dir;
    vec3 h = normalize(uLight + view);
    float spec = pow(max(dot(p, h), 0.0), 60.0) * 0.25 * (1.0 - ice);
    float rim = pow(1.0 - max(dot(p, view), 0.0), 3.0);
    color = color * light + vec3(spec);
    color = mix(color, uAirColor, rim * 0.55);
    fragColor = vec4(color, 1.0);
}
