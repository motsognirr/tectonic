in vec3 vPresent;
in vec3 vPaleo;
in float vAlpha;

out vec4 fragColor;

uniform sampler2D uRelief;      // present-day elevation, R16 snorm, north row first
uniform vec2 uReliefSize;
uniform float uReliefMetres;    // metres per unit of the normalised texture
uniform float uReliefWeight;    // how strongly present-day relief shows (fades in deep time)
uniform float uSeaLevel;        // metres relative to today
uniform float uSeaLevelOn;
uniform int uMode;              // 0 continental crust, 1 land, 2 lake
uniform float uLayerAlpha;
uniform float uDeepTime;        // 0..1: before the plate model, crust is drawn as bare land
uniform float uExaggeration;

vec2 reliefUv(vec3 p) {
    float lon = atan(p.y, p.x);
    float lat = asin(clamp(p.z, -1.0, 1.0));
    return vec2((lon + PI) / (2.0 * PI), (0.5 * PI - lat) / PI);
}

float elevationAt(vec2 uv, float lod) {
    return textureLod(uRelief, uv, lod).r * uReliefMetres;
}

void main() {
    vec3 p = normalize(vPresent);
    vec2 uv = reliefUv(p);
    // Mip level from how fast the present-day position changes across the
    // pixel; derivatives of uv itself jump at the antimeridian.
    float footprint = max(length(dFdx(p)), length(dFdy(p)));
    float lod = max(0.0, log2(footprint * uReliefSize.x / (2.0 * PI)));
    float elevation = elevationAt(uv, lod);

    // Hillshade from the elevation gradient, lit from the north-west.
    vec2 texel = exp2(lod) / uReliefSize;
    float lat = asin(clamp(p.z, -1.0, 1.0));
    float hE = elevationAt(uv + vec2(texel.x, 0.0), lod);
    float hW = elevationAt(uv - vec2(texel.x, 0.0), lod);
    float hN = elevationAt(uv - vec2(0.0, texel.y), lod);
    float hS = elevationAt(uv + vec2(0.0, texel.y), lod);
    float dx = 2.0 * texel.x * 2.0 * PI * 6371000.0 * max(cos(lat), 0.05);
    float dy = 2.0 * texel.y * PI * 6371000.0;
    vec3 normal = normalize(vec3(-(hE - hW) / dx * uExaggeration, -(hN - hS) / dy * uExaggeration, 1.0));
    vec3 sun = normalize(vec3(-0.6, 0.6, 0.9));
    float hill = clamp(dot(normal, sun) / sun.z, 0.35, 1.5);
    float shade = mix(1.0, hill, uReliefWeight);

    vec3 paleo = normalize(vPaleo);
    float light = globeLight(paleo);
    vec3 color;
    float alpha = vAlpha * uLayerAlpha;
    bool land = false;

    if (uMode == 2) {
        color = vec3(0.16, 0.33, 0.46);
        land = true;  // lakes freeze with the land
    } else if (uMode == 1) {
        if (uSeaLevelOn > 0.5 && uSeaLevel > 0.0 && elevation < uSeaLevel) {
            // A high sea floods today's lowlands.
            color = waterColor(uSeaLevel - elevation) * mix(1.0, shade, 0.25);
        } else {
            color = biomeColor(paleo, mix(300.0, elevation, uReliefWeight)) * shade;
            land = true;
        }
    } else {
        float sea = uSeaLevelOn > 0.5 ? uSeaLevel : 0.0;
        if (elevation < 0.0 && elevation > sea) {
            // A low sea exposes the continental shelves.
            color = biomeColor(paleo, 0.0) * shade;
            land = true;
        } else {
            float depth = elevation >= 0.0 ? 25.0 : sea - elevation;
            color = waterColor(max(depth, 0.0)) * mix(1.0, shade, 0.35);
        }
        if (uDeepTime > 0.0) {
            float n = fbm(paleo * 9.0, 4);
            vec3 bare = barrenColor(n) * mix(1.0, hill, 0.5 * uReliefWeight + 0.15);
            color = mix(color, bare, uDeepTime);
            land = land || uDeepTime > 0.5;
        }
    }

    float ice = iceCover(paleo, land);
    color = mix(color, iceColor(land) * mix(1.0, shade, 0.5), ice);
    fragColor = vec4(color * light, alpha);
}
