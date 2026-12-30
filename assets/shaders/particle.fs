in vec3 vPos;
in vec2 vUV;
in vec4 vCol;
out vec4 outColor;
uniform sampler2D texture0;
// The whole part of u selects the blend: 0 = lit alpha, n = additive with strength n.
void main() {
    float add = floor(vUV.x);
    vec4 t = texture(texture0, vec2(vUV.x - add, vUV.y));
    vec3 c = pow(vCol.rgb, vec3(2.2)); float a = t.a * vCol.a;
    float fog = fogAmount(uViewPos, vPos);
    if (add > 0.) { outColor = vec4(c * mix(t.rgb, vec3(1), .5) * a * add * (1. - fog), 0); return; }
    vec3 l = c * t.rgb * (uAmbSky * 1.1 + uAmbGround + uSunCol * .35);
    l = mix(l, fogColor(normalize(vPos - uViewPos)), fog);
    outColor = vec4(l * a, a);
}
