#pragma once

/*
    GLSL for the trippy visualiser. Written in GLSL 1.10/1.20 style (attribute / varying /
    gl_FragColor / texture2D) without precision qualifiers, which every desktop GL
    compatibility context accepts (macOS legacy 2.1, Windows, Linux Mesa).

    Pass 1 (sceneFragment) renders into an off-screen framebuffer and blends with the
    previous frame (feedback) for motion blur / trails and chromatic shimmer.
    Pass 2 (blitFragment) draws that texture into the inner circle with a soft edge.
*/
namespace Shaders
{

inline const char* const vertex = R"GLSL(
attribute vec2 aPosition;
varying vec2 vUv;
void main()
{
    vUv = aPosition * 0.5 + 0.5;
    gl_Position = vec4 (aPosition, 0.0, 1.0);
}
)GLSL";

inline const char* const sceneFragment = R"GLSL(
uniform float uTime;
uniform float uRMS;
uniform float uPeak;
uniform float uBands[64];
uniform float uPitchHue;
uniform float uHasPitch;
uniform float uCents;
uniform float uCorrection;
uniform vec4  uRipples;
uniform float uMode;
uniform float uIntensity;
uniform float uActive;
uniform float uRetro;
uniform vec3 uBaseCentre;
uniform vec3 uBaseEdge;
uniform vec3 uAccent;
uniform vec3 uAccent2;
uniform sampler2D uPrev;
varying vec2 vUv;

const float TAU = 6.28318530718;

vec3 hsv2rgb (vec3 c)
{
    vec3 p = abs (fract (c.xxx + vec3 (0.0, 2.0 / 3.0, 1.0 / 3.0)) * 6.0 - 3.0);
    return c.z * mix (vec3 (1.0), clamp (p - 1.0, 0.0, 1.0), c.y);
}

float hash (vec2 p)  { return fract (sin (dot (p, vec2 (127.1, 311.7))) * 43758.5453); }

float noise (vec2 p)
{
    vec2 i = floor (p);
    vec2 f = fract (p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix (mix (hash (i), hash (i + vec2 (1.0, 0.0)), u.x),
                mix (hash (i + vec2 (0.0, 1.0)), hash (i + vec2 (1.0, 1.0)), u.x), u.y);
}

float fbm (vec2 p)
{
    float v = 0.0;
    float a = 0.5;
    for (int i = 0; i < 5; i++)
    {
        v += a * noise (p);
        p = p * 2.03 + vec2 (1.7, 9.2);
        a *= 0.5;
    }
    return v;
}

float band (float x)
{
    float fi = clamp (x, 0.0, 1.0) * 63.0;
    float f0 = floor (fi);
    int i0 = int (f0);
    int i1 = int (min (f0 + 1.0, 63.0));
    return mix (uBands[i0], uBands[i1], fi - f0);
}

void main()
{
    vec2 p = vUv * 2.0 - 1.0;
    float r = length (p);
    float a = atan (p.y, p.x);

    // Resting state: the theme's radial gradient (default #0E3A55 -> #0A1F2E)
    vec3 base = mix (uBaseCentre, uBaseEdge, smoothstep (0.0, 1.0, r));

    float act = uActive * uIntensity;
    float energy = clamp (uRMS * 5.0, 0.0, 1.0);
    float dir = uCents < 0.0 ? -1.0 : 1.0;                         // flat = counter-clockwise
    float spin = uTime * (0.08 + 0.55 * abs (uCents)) * dir;
    float warp = 0.2 + 1.3 * uCorrection;

    // Each note gets its own hue; flat leans orange, sharp leans cyan.
    vec3 noteColour = hsv2rgb (vec3 (fract (0.54 + uPitchHue), 0.72, 1.0));
    vec3 tint = mix (uAccent, uAccent2, smoothstep (0.0, -0.7, uCents));
    vec3 pal = mix (tint, noteColour, 0.55 * uHasPitch);

    float zoom = 1.0 - 0.10 * uPeak * act;
    vec2 q = p * zoom;
    float qr = length (q);

    vec3 col = base;

    if (uMode < 0.5)
    {
        // ---- KALEIDO: 8-fold mirrored, domain-warped plasma + spectrum petals ----
        float seg = TAU / 8.0;
        float ka = mod (a + spin, seg);
        ka = abs (ka - seg * 0.5);
        vec2 kp = vec2 (cos (ka), sin (ka)) * qr * 3.2;
        float n1 = fbm (kp + vec2 (uTime * 0.18, -uTime * 0.07));
        float n2 = fbm (kp * 1.6 + warp * vec2 (n1, -n1) * 2.2 + uTime * 0.12);
        float plasma = 0.5 + 0.5 * sin (7.0 * n2 + qr * 9.0 - uTime * (1.2 + 2.0 * energy));
        float bx = ka / (seg * 0.5);
        float len = 0.14 + 0.78 * band (bx);
        float petal = smoothstep (0.03, 0.0, qr - len) * (0.4 + 0.6 * smoothstep (0.0, len, qr));
        vec3 field = mix (pal * 0.18, pal, plasma * (0.45 + 0.55 * energy));
        col = mix (base, field, act * (0.35 + 0.65 * energy));
        col += petal * pal * act * 0.45;
    }
    else if (uMode < 1.5)
    {
        // ---- SPECTRAL BLOOM: 6-fold radial FFT bars with glowing tips ----
        float u = fract ((a + spin) / TAU);
        float bx = abs (fract (u * 3.0) * 2.0 - 1.0);              // mirrored -> 6 lobes
        float len = 0.10 + 0.86 * band (bx);
        float bars = smoothstep (0.35, 0.65, abs (sin ((a + spin) * 48.0)));
        float inside = smoothstep (0.015, 0.0, qr - len);
        float tip = exp (-abs (qr - len) * 26.0);
        float swirl = fbm (q * 2.5 + vec2 (spin, uTime * 0.1)) * warp;
        vec3 barCol = mix (pal * 0.35, pal, smoothstep (0.0, len, qr));
        col = mix (base, barCol, inside * bars * act);
        col += tip * pal * act * (0.35 + 0.65 * energy);
        col += swirl * pal * act * 0.25;
    }
    else if (uMode < 2.5)
    {
        // ---- TUNNEL: rings rushing outward, spectrum mapped around the walls ----
        float z = 0.32 / (qr + 0.04);
        float tx = (a + spin) / TAU;
        float ty = z + uTime * (0.5 + 1.8 * energy);
        float rings = smoothstep (0.6, 1.0, sin (ty * TAU));
        float b = band (abs (fract (tx * 2.0) * 2.0 - 1.0));
        float checker = sin (tx * TAU * 12.0 + warp * sin (ty * 3.0)) * sin (ty * TAU * 0.5);
        float wall = clamp (rings * (0.4 + b) + abs (checker) * 0.35 * warp, 0.0, 1.2);
        col = mix (base, pal * (0.35 + 0.65 * b), act * wall * smoothstep (0.02, 0.3, qr));
    }
    else
    {
        // ---- OFF / CLASSIC: the calm resting gradient with a gentle breath ----
        col = base * (1.0 + 0.25 * energy * uIntensity);
    }

    // ---- RETRO (Daft Punk theme): synthwave sun over a perspective grid ----------------
    if (uRetro > 0.5)
    {
        float horizon = -0.2;
        vec2 sunCentre = vec2 (0.0, 0.52);
        float sunR = 0.34 + 0.05 * uPeak * act;
        float sd = length (p - sunCentre);
        float slices = step (0.42, fract ((p.y - sunCentre.y) * 13.0 - uTime * 0.5));
        float sliceMask = p.y < sunCentre.y ? slices : 1.0;
        float sun = smoothstep (sunR, sunR - 0.012, sd) * sliceMask * step (horizon, p.y);
        vec3 sunCol = mix (uAccent2, uAccent, smoothstep (sunCentre.y - sunR, sunCentre.y + sunR, p.y));
        float sunGlow = exp (-max (sd - sunR, 0.0) * 9.0) * step (horizon, p.y) * 0.35;

        float grid = 0.0;
        if (p.y < horizon)
        {
            float depth = horizon - p.y;
            float z = 0.22 / max (depth, 0.002);
            float gx = p.x * z;
            float gz = z + uTime * (0.9 + 2.2 * energy);
            float lx = smoothstep (0.07, 0.0, abs (fract (gx + 0.5) - 0.5));
            float lz = smoothstep (0.09, 0.0, abs (fract (gz + 0.5) - 0.5));
            float b = band (clamp (abs (p.x) * 1.2, 0.0, 1.0));
            grid = (lx + lz) * (0.35 + 0.9 * b) * clamp (depth * 5.0, 0.0, 1.0);
        }
        vec3 retroCol = base * 0.7 + sunCol * (sun * (0.75 + 0.35 * energy) + sunGlow) + uAccent2 * grid;
        col = mix (col, max (col, retroCol), 0.85);
    }

    // ---- ripples on transients ------------------------------------------------------
    for (int i = 0; i < 4; i++)
    {
        float age = uRipples[i];
        float ringR = age * 0.85;
        float ring = exp (-pow ((r - ringR) * 16.0, 2.0)) * exp (-age * 2.2);
        col += ring * pal * act * 0.7 * step (age, 2.5);
    }

    // ---- feedback: motion blur trail with a slight zoom / twist + chromatic shimmer ----
    float twist = 0.012 * dir * (0.3 + abs (uCents));
    mat2 rot = mat2 (cos (twist), -sin (twist), sin (twist), cos (twist));
    vec2 pp = (rot * p) * 0.986;
    vec2 puv = pp * 0.5 + 0.5;
    vec2 radial = p / max (r, 0.0001);
    float ca = 0.006 * energy * act;
    vec3 prev = vec3 (texture2D (uPrev, puv + radial * ca).r,
                      texture2D (uPrev, puv).g,
                      texture2D (uPrev, puv - radial * ca).b);
    float trail = uMode < 2.5 ? 0.88 * act : 0.0;
    col = mix (col, max (col, prev * 0.94), trail);

    // ---- bloom on highlights at high energy ----
    float lum = dot (col, vec3 (0.299, 0.587, 0.114));
    col += col * smoothstep (0.45, 1.0, lum) * 0.7 * energy * act;

    gl_FragColor = vec4 (clamp (col, 0.0, 1.0), 1.0);
}
)GLSL";

inline const char* const blitFragment = R"GLSL(
uniform sampler2D uTexture;
uniform float uEdge;
varying vec2 vUv;
void main()
{
    vec2 p = vUv * 2.0 - 1.0;
    float r = length (p);
    float alpha = 1.0 - smoothstep (1.0 - uEdge, 1.0, r);
    vec3 c = texture2D (uTexture, vUv).rgb;
    c *= mix (1.0, 0.72, smoothstep (0.72, 1.0, r));      // darken towards the rim
    gl_FragColor = vec4 (c * alpha, alpha);
}
)GLSL";

} // namespace Shaders
