in vec2 uv;
out vec4 outColor;
uniform mat4 uInvVP;
uniform vec4 uSkyFx;   // clouds, stars, ridge height, aurora of the bell
#ifdef LITE
void main() { // gradient, sun and one ridge
    vec4 a = uInvVP * vec4(uv * 2. - 1., 1, 1); vec3 d = normalize(a.xyz / a.w - uViewPos), c = skyGradient(d);
    c += uSunCol * smoothstep(.9988, .9997, dot(d, uSunDir)) * 4.;
    if (uSkyFx.x > 0.) c = mix(c, uSkyHorizon * 1.1, uSkyFx.x * .35);
    if (uSkyFx.z > 0.) { float n = atan(d.x, d.z), r = .5 + .22 * sin(n * 5.) + .14 * sin(n * 11. + 1.) + .08 * sin(n * 23. + 2.), h = uSkyFx.z * r * r * 1.2; c = mix(c, mix(uFogCol, uAmbGround * .35, .4), smoothstep(h + .004, h - .004, d.y)); }
    if (d.y < 0.) c = mix(c, uFogCol, sat(-d.y * 12.));
    outColor = vec4(mix(c, fogColor(d), sat(uFog.x * 26.) * exp(-max(d.y, 0.) * 9.)), 1);
}
#else
void main() {
    vec4 a = uInvVP * vec4(uv * 2. - 1., 1, 1); vec3 d = normalize(a.xyz / a.w - uViewPos);
    vec3 c = skyGradient(d);
    float s = dot(d, uSunDir);
    float up = max(d.y, 0.);
    if (uSkyFx.y > 0. && d.y > 0.) {
        vec3 q = d * 190.; vec3 i = floor(q);
        float h = fract(sin(dot(i, vec3(12.99, 78.23, 37.7))) * 43758.5453);
        vec3 f = fract(q) - .5;
        c += uSkyFx.y * step(.9965, h) * smoothstep(.42, .0, length(f)) * (.6 + .4 * sin(uTime * 2. + h * 900.)) * vec3(.8, .9, 1.) * smoothstep(0., .25, d.y);
    }
    c += uSunCol * smoothstep(.99935, .9997, s) * 5.;
    if (uSkyFx.x > 0. && d.y > .01) {
        vec2 p = d.xz / (d.y + .12);
        float n = fbm(p * 1.1 + uTime * .008), m = fbm(p * 2.3 - uTime * .012 + n * 1.5);
        float k = smoothstep(.62 - uSkyFx.x * .45, .95 - uSkyFx.x * .3, n * .6 + m * .55);
        vec3 lit = mix(uSkyHorizon * .9 + uSkyTop * .4, uSkyHorizon * 1.5 + uSunCol * (.05 + .35 * pow(max(s, 0.), 4.)), sat(m * 1.5 - .35));
        c = mix(c, lit, k * smoothstep(.01, .16, d.y) * .92);
    }
    if (uSkyFx.z > 0.) {
        float an = atan(d.x, d.z), el = d.y;
        for (int i = 0; i < 3; i++) {
            float fi = float(i), x = an * (3. + fi * 2.) + fi * 11.3;
            // Blend across the seam at +-PI so the ridge line is continuous.
            float r0 = fbm(vec2(x, fi)), r1 = fbm(vec2(x - 2. * PI * (3. + fi * 2.), fi));
            float r = mix(r0, r1, smoothstep(2.6, 3.14159, an));
            float h = uSkyFx.z * (r * r * (1.25 - fi * .32) - fi * .05);
            float w = smoothstep(h + .0025, h - .0025, el);
            c = mix(c, mix(uFogCol, uAmbGround * .35, .22 + fi * .22), w);
        }
    }
    if (d.y < 0.) c = mix(c, uFogCol, sat(-d.y * 12.));
    c = mix(c, fogColor(d), sat(uFog.x * 26.) * exp(-up * 9.));
    outColor = vec4(c, 1);
}
#endif
