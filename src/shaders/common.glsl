// Shared by every shader: plate rotation, noise, ice and colours.
// Prepended after the #version line by GlobeRenderer.

const float PI = 3.14159265359;

uniform sampler2D uRotations;  // one texel per plate: unit quaternion (w, x, y, z)
uniform float uTime;           // Ma
uniform vec4 uIceLimits;       // land north, land south, sea north, sea south (degrees)
uniform float uIceOn;
uniform int uSheetCount;
uniform vec4 uSheetC[16];      // centre (xyz), semi-axis east-west in radians (w)
uniform vec4 uSheetE[16];      // east (xyz), semi-axis north-south in radians (w)
uniform vec4 uSheetN[16];      // north (xyz)
uniform vec3 uLight;           // world-space direction towards the light
uniform float uVegetation;     // 0 barren (before land plants) .. 1 vegetated

vec3 rotateByPlate(vec3 p, float plate) {
    if (plate < -0.5)
        return p;
    vec4 q = texelFetch(uRotations, ivec2(int(plate + 0.5), 0), 0);
    vec3 u = q.yzw;
    return p + 2.0 * cross(u, cross(u, p) + q.x * p);
}

float hash3(vec3 p) {
    p = fract(p * 0.3183099 + vec3(0.1, 0.2, 0.3));
    p *= 17.0;
    return fract(p.x * p.y * p.z * (p.x + p.y + p.z));
}

float noise3(vec3 x) {
    vec3 i = floor(x);
    vec3 f = fract(x);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(mix(hash3(i + vec3(0, 0, 0)), hash3(i + vec3(1, 0, 0)), f.x),
                   mix(hash3(i + vec3(0, 1, 0)), hash3(i + vec3(1, 1, 0)), f.x), f.y),
               mix(mix(hash3(i + vec3(0, 0, 1)), hash3(i + vec3(1, 0, 1)), f.x),
                   mix(hash3(i + vec3(0, 1, 1)), hash3(i + vec3(1, 1, 1)), f.x), f.y), f.z);
}

float fbm(vec3 p, int octaves) {
    float v = 0.0, a = 0.5;
    for (int i = 0; i < octaves; ++i) {
        v += a * noise3(p);
        p = p * 2.03 + vec3(1.7, 9.2, 3.1);
        a *= 0.5;
    }
    return v;
}

float fbm(vec3 p) {
    return fbm(p, 5);
}

#ifdef FRAGMENT
// 0..1 ice cover at paleo position p (unit vector, mantle frame).
float iceCover(vec3 p, bool land) {
    if (uIceOn < 0.5)
        return 0.0;
    // Pixel footprint in radians, taken before any branch: derivatives are
    // undefined inside non-uniform control flow.
    float pw = length(fwidth(p));
    float lat = degrees(asin(clamp(p.z, -1.0, 1.0)));
    float limit = land ? (lat >= 0.0 ? uIceLimits.x : uIceLimits.y)
                       : (lat >= 0.0 ? uIceLimits.z : uIceLimits.w);
    float margin = land ? 4.0 : 3.0;
    float ice = 0.0;
    // The noisy edge only matters within a few degrees of the ice limit;
    // elsewhere the answer is plain ice or plain open ground.
    if (abs(lat) > limit + margin) {
        ice = 1.0;
    } else if (abs(lat) > limit - margin) {
        float n = fbm(p * 6.0) * 2.0 - 1.0;
        float edge = abs(lat) - limit + n * margin;
        float w = degrees(pw) + 0.01;
        ice = smoothstep(-w, w, edge);
    }
    for (int i = 0; i < uSheetCount && ice < 1.0; ++i) {
        vec3 c = uSheetC[i].xyz;
        // Only look near the sheet: far away the scaled distance below grows
        // so steeply that its screen-space derivative smears across the globe.
        if (dot(p, c) < cos(min(1.4, max(uSheetC[i].w, uSheetE[i].w) * 1.6)))
            continue;
        float x = dot(p, uSheetE[i].xyz) / uSheetC[i].w;
        float y = dot(p, uSheetN[i].xyz) / uSheetE[i].w;
        float r = sqrt(x * x + y * y);
        float base = land ? 1.0 : 0.78;
        if (r > base + 0.4)
            continue;
        float threshold = base;
        if (r > base - 0.4) {
            // Noise scaled to the sheet, so small ice caps get lobes too.
            float size = min(uSheetC[i].w, uSheetE[i].w);
            float n = fbm(p * (0.9 / size), 4) * 2.0 - 1.0;
            float lobes = fbm(p * (3.0 / size) + vec3(float(i) * 3.1), 4) - 0.5;
            threshold += n * 0.16 + lobes * 0.22;
        }
        float rw = min(pw / min(uSheetC[i].w, uSheetE[i].w), 0.25) + 0.002;
        ice = max(ice, smoothstep(threshold + rw, threshold - rw, r));
    }
    return ice;
}

#endif

vec3 waterColor(float depth) {
    vec3 lagoon = vec3(0.36, 0.66, 0.70);
    vec3 shelf = vec3(0.20, 0.47, 0.60);
    vec3 deep = vec3(0.055, 0.17, 0.33);
    vec3 c = mix(lagoon, shelf, smoothstep(0.0, 120.0, depth));
    return mix(c, deep, smoothstep(150.0, 3500.0, depth));
}

vec3 barrenColor(float n) {
    return mix(vec3(0.50, 0.40, 0.32), vec3(0.64, 0.53, 0.41), n);
}

// Land colour from paleolatitude: a schematic climate-zone pattern (wet
// tropics, subtropical deserts, temperate and boreal belts, tundra) that
// follows the continents as they drift. Before land plants, bare rock.
vec3 biomeColor(vec3 p, float elevation) {
    float lat = abs(degrees(asin(clamp(p.z, -1.0, 1.0))));
    float n = fbm(p * 11.0, 4);
    float a = lat + (n - 0.5) * 9.0;
    vec3 c = vec3(0.18, 0.36, 0.15);
    c = mix(c, vec3(0.44, 0.46, 0.23), smoothstep(8.0, 14.0, a));
    c = mix(c, vec3(0.78, 0.66, 0.46), smoothstep(16.0, 23.0, a));
    c = mix(c, vec3(0.36, 0.47, 0.22), smoothstep(31.0, 40.0, a));
    c = mix(c, vec3(0.20, 0.33, 0.20), smoothstep(50.0, 57.0, a));
    c = mix(c, vec3(0.50, 0.50, 0.41), smoothstep(63.0, 70.0, a));
    c = mix(barrenColor(n), c, uVegetation);
    c = mix(c, vec3(0.50, 0.45, 0.40), smoothstep(1300.0, 3200.0, elevation));
    c = mix(c, vec3(0.88, 0.89, 0.90), smoothstep(4600.0, 5600.0, elevation));
    return c;
}

vec3 iceColor(bool land) {
    return land ? vec3(0.93, 0.96, 0.99) : vec3(0.82, 0.88, 0.93);
}

float globeLight(vec3 p) {
    return 0.62 + 0.45 * max(dot(normalize(p), uLight), 0.0);
}
