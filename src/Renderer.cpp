#include "Renderer.h"
#include "EmbeddedShaders.h"
#include "Particles.h"
#include "TextureFactory.h"
#include <GLES3/gl3.h>
#include <cstring>

static const float kNear = 0.05f, kFar = 700.0f;
static const QualityPreset kPresets[5] = {
    {0, 400, 512, 4, 0, false, false, false, false, true}, // very low
    {0, 540, 1024, 6, 0, false, false, false, false, false}, // scale: lines of the 3D picture; the interface is always sharp
    {1, 720, 1024, 10, 0, true, true, false, true, false},
    {2, 900, 2048, 14, 8, true, true, false, true, false},
    {3, 1080, 2048, 20, 14, true, true, true, true, false},
};

// ------------------------------------------------------------------ Program
static std::string ShaderText(const char* name) {
    std::string path = Paths::Asset(std::string("shaders/") + name);
    if (Paths::Exists(path)) {
        if (char* t = LoadFileText(path.c_str())) { std::string s = t; UnloadFileText(t); return s; }
    }
    TraceLog(LOG_WARNING, "SHADER: %s not found on disk, using the built-in copy", name);
    for (auto& e : kEmbeddedShaders) if (!strcmp(e.name, name)) return e.text;
    return "";
}
static const std::string kHead = "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\n";
void Program::Load(const char* vs, const char* fs, bool lite) {
    static const std::string common = ShaderText("common.glsl");
    const std::string head = kHead + (lite ? "#define LITE\n" : "");
    std::string v = head + common + "\n#line 1\n" + ShaderText(vs);
    std::string f = head + common + "\n#line 1\n" + ShaderText(fs);
    Pump(); sh = LoadShaderFromMemory(v.c_str(), f.c_str());
    if (sh.id == rlGetShaderIdDefault()) TraceLog(LOG_ERROR, "SHADER: %s / %s failed to build", vs, fs);
}
int Program::Loc(const char* n) {
    auto it = loc.find(n);
    if (it != loc.end()) return it->second;
    return loc[n] = rlGetLocationUniform(sh.id, n);
}
void Program::F(const char* n, float v) { int l = Loc(n); if (l >= 0) rlSetUniform(l, &v, RL_SHADER_UNIFORM_FLOAT, 1); }
void Program::I(const char* n, int v) { int l = Loc(n); if (l >= 0) rlSetUniform(l, &v, RL_SHADER_UNIFORM_INT, 1); }
void Program::V3f(const char* n, Vector3 v) { int l = Loc(n); if (l >= 0) rlSetUniform(l, &v, RL_SHADER_UNIFORM_VEC3, 1); }
void Program::V4(const char* n, Vector4 v) { int l = Loc(n); if (l >= 0) rlSetUniform(l, &v, RL_SHADER_UNIFORM_VEC4, 1); }
void Program::V4v(const char* n, const Vector4* v, int c) { int l = Loc(n); if (l >= 0 && c > 0) rlSetUniform(l, v, RL_SHADER_UNIFORM_VEC4, c); }
void Program::M(const char* n, const Matrix& m) { int l = Loc(n); if (l >= 0) rlSetUniformMatrix(l, m); }
void Program::Mv(const char* n, const Matrix* m, int c) { // raylib sends matrix arrays untransposed on OpenGL ES
    int l = Loc(n); if (l < 0) return; static std::vector<float16> f; f.resize(c); for (int i = 0; i < c; i++) f[i] = MatrixToFloatV(m[i]); glUniformMatrix4fv(l, c, GL_FALSE, f[0].v);
}
void Program::Tex(const char* n, int slot, unsigned id) {
    int l = Loc(n);
    if (l < 0) return;
    rlActiveTextureSlot(slot);
    rlEnableTexture(id);
    rlSetUniform(l, &slot, RL_SHADER_UNIFORM_INT, 1);
    rlActiveTextureSlot(0);
}

// ------------------------------------------------------------------ targets
Renderer::Target Renderer::MakeTarget(int w, int h, bool hdr, bool dep, bool linear) {
    Target t; t.w = std::max(1, w); t.h = std::max(1, h);
    t.fbo = rlLoadFramebuffer();
    t.tex = rlLoadTexture(nullptr, t.w, t.h, hdr ? RL_PIXELFORMAT_UNCOMPRESSED_R16G16B16A16 : RL_PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, 1);
    int f = linear ? RL_TEXTURE_FILTER_LINEAR : RL_TEXTURE_FILTER_NEAREST;
    rlTextureParameters(t.tex, RL_TEXTURE_MIN_FILTER, f);
    rlTextureParameters(t.tex, RL_TEXTURE_MAG_FILTER, f);
    rlTextureParameters(t.tex, RL_TEXTURE_WRAP_S, RL_TEXTURE_WRAP_CLAMP);
    rlTextureParameters(t.tex, RL_TEXTURE_WRAP_T, RL_TEXTURE_WRAP_CLAMP);
    rlFramebufferAttach(t.fbo, t.tex, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_TEXTURE2D, 0);
    if (dep) {
        t.depth = rlLoadTextureDepth(t.w, t.h, false);
        rlFramebufferAttach(t.fbo, t.depth, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0);
    }
    bool good = rlFramebufferComplete(t.fbo); rlDisableFramebuffer();
    if (!good && hdr) { TraceLog(LOG_WARNING, "RENDER: this GPU cannot draw into 16-bit float textures, using 8 bit"); Free(t); return MakeTarget(w, h, false, dep, linear); }
    if (!good) TraceLog(LOG_ERROR, "RENDER: framebuffer %dx%d incomplete", w, h);
    return t;
}
void Renderer::Free(Target& t) {
    // rlUnloadFramebuffer also deletes the attached depth texture.
    if (t.tex) rlUnloadTexture(t.tex);
    if (t.fbo) rlUnloadFramebuffer(t.fbo);
    t = {};
}
void Renderer::Bind(const Target& t) {
    rlEnableFramebuffer(t.fbo);
    rlViewport(0, 0, t.w, t.h);
}

void Renderer::UseFast(bool on) {
    fast = on;
    if (on && !litFast.sh.id) { litFast.Load("lit.vs", "lit.fs", true); skyFast.Load("quad.vs", "sky.fs", true); compositeFast.Load("quad.vs", "composite.fs", true); }
    if (!on && !litFull.sh.id) {
        litFull.Load("lit.vs", "lit.fs"); skyFull.Load("quad.vs", "sky.fs"); ssao.Load("quad.vs", "ssao.fs"); volume.Load("quad.vs", "volume.fs");
        down.Load("quad.vs", "down.fs"); up.Load("quad.vs", "up.fs"); composite.Load("quad.vs", "composite.fs"); fxaa.Load("quad.vs", "fxaa.fs");
    }
    for (auto& m : mats) if (m.maps) m.shader = Lit().sh;
}
bool Renderer::Init(TextureFactory* tf, bool lite) {
    tex = tf;
    rlSetClipPlanes(kNear, kFar);
    depth.Load("lit.vs", "depth.fs");
    particle.Load("particle.vs", "particle.fs");
    blur.Load("quad.vs", "blur.fs");
    UseFast(lite);
    for (int i = 0; i < M_COUNT; i++) {
        mats[i] = LoadMaterialDefault();
        mats[i].shader = Lit().sh;
        mats[i].maps[MATERIAL_MAP_DIFFUSE].texture = tex->surf[i].albedo;
        mats[i].maps[MATERIAL_MAP_NORMAL].texture = tex->surf[i].normal;
    }
    depthMat = LoadMaterialDefault();
    depthMat.shader = depth.sh; depthMat.maps[MATERIAL_MAP_DIFFUSE].texture.id = 0;
    unsigned char w[4] = {255, 255, 255, 255}, b[4] = {0, 0, 0, 255};
    whiteTex = rlLoadTexture(w, 1, 1, RL_PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, 1);
    blackTex = rlLoadTexture(b, 1, 1, RL_PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, 1);
    SetOcclusionAtlas(std::vector<float>(512 * 512, 1000.0f));
    return Lit().sh.id != rlGetShaderIdDefault();
}
void Renderer::Shutdown() {
    for (auto* p : {&litFull, &litFast, &depth, &skyFull, &skyFast, &particle, &ssao, &blur, &volume, &down, &up, &composite, &compositeFast, &fxaa}) p->Unload();
    for (auto& m : mats) { MemFree(m.maps); m = {}; } // textures belong to TextureFactory
    MemFree(depthMat.maps);
    for (auto* t : {&scene[0], &scene[1], &aoRaw, &aoBlur, &vol, &volBlur, &ldr, &shadow[0], &shadow[1]}) Free(*t);
    for (auto& t : bloom) Free(t);
    for (unsigned t : {octTex, whiteTex, blackTex}) if (t) rlUnloadTexture(t);
}
void Renderer::Resize(int w, int h, int quality) {
    w = std::max(w, 320); h = std::max(h, 180);
    if (w == outW && h == outH && quality == builtQuality && save == builtSave && dense == builtDense && adapt == builtAdapt && scene[0].fbo) return;
    builtDense = dense; builtAdapt = adapt; builtSave = save; builtQuality = quality;
    for (auto* t : {&scene[0], &scene[1], &aoRaw, &aoBlur, &vol, &volBlur, &ldr, &shadow[0], &shadow[1]}) Free(*t);
    for (auto& t : bloom) Free(t);
    q = kPresets[std::clamp(quality, 0, 4)];
    if (save >= 1) { q.ssao = false; q.volSteps = 0; q.lights = std::min(q.lights, 8); }
    if (save >= 2) { q.reflections = q.farShadows = false; q.shadowSize = 1024; q.lights = std::min(q.lights, 6); }
    if (save >= 3) { q.level = 0; q.lights = std::min(q.lights, 4); }
    if (save >= 4) { q.lite = true; q.fxaa = false; q.shadowSize = 512; }
    static const float tiny[5] = {0.0035f, 0.006f, 0.010f, 0.016f, 0.020f}; smallest = tiny[std::clamp(std::max(save, quality == 0 ? 3 : quality == 1 ? 1 : 0), 0, 4)];
    if (q.lite != fast) UseFast(q.lite);
    outW = w; outH = h;
    q.scale = std::min(1.0f, q.scale / h) * adapt; if (dense) q.scale *= 0.9f; // forests cost more per pixel
    int rw = (int)(w * q.scale), rh = (int)(h * q.scale);
    scene[0] = MakeTarget(rw, rh, true, true);
    if (q.reflections) scene[1] = MakeTarget(rw, rh, true, true);
    for (int i = 0; i < 2; i++) shadow[i] = MakeTarget(i && q.lite ? 16 : q.shadowSize, i && q.lite ? 16 : q.shadowSize, false, true);
    cur = 0; havePrev = false; if (q.lite) return; // the rest is for post-processing
    aoRaw = MakeTarget(rw / 2, rh / 2, false, false);
    aoBlur = MakeTarget(rw / 2, rh / 2, false, false);
    vol = MakeTarget(rw / 2, rh / 2, true, false);
    volBlur = MakeTarget(rw / 2, rh / 2, true, false);
    ldr = MakeTarget(rw, rh, false, false);
    for (int i = 0; i < 6; i++) bloom[i] = MakeTarget(rw >> (i + 1), rh >> (i + 1), true, false);
}
void Renderer::SetOcclusionAtlas(const std::vector<float>& d) {
    if (octTex) rlUnloadTexture(octTex);
    octTex = rlLoadTexture(d.data(), 512, 512, RL_PIXELFORMAT_UNCOMPRESSED_R32, 1);
}

// ------------------------------------------------------------------ frame
void Renderer::Begin(const Camera3D& c, const Environment& e, float t) {
    cam = c; env = e; time = t;
    env.sunDir = Norm(env.sunDir);
    items.clear(); viewItems.clear(); lights.clear();
    view = MatrixLookAt(cam.position, cam.target, cam.up);
    proj = MatrixPerspective(cam.fovy * DEG2RAD, (float)outW / outH, kNear, kFar);
    vp = MatrixMultiply(view, proj);
    invVP = MatrixInvert(vp);
    const Matrix& m = vp;
    Vector4 r0{m.m0, m.m4, m.m8, m.m12}, r1{m.m1, m.m5, m.m9, m.m13}, r2{m.m2, m.m6, m.m10, m.m14}, r3{m.m3, m.m7, m.m11, m.m15};
    auto add = [](Vector4 a, Vector4 b, float s) { return Vector4{a.x + b.x * s, a.y + b.y * s, a.z + b.z * s, a.w + b.w * s}; };
    planes[0] = add(r3, r0, 1); planes[1] = add(r3, r0, -1); planes[2] = add(r3, r1, 1);
    planes[3] = add(r3, r1, -1); planes[4] = add(r3, r2, 1); planes[5] = add(r3, r2, -1);
}
static bool InPlanes(const Vector4* p, int n, const BoundingBox& b) {
    for (int i = 0; i < n; i++) {
        Vector3 v{p[i].x > 0 ? b.max.x : b.min.x, p[i].y > 0 ? b.max.y : b.min.y, p[i].z > 0 ? b.max.z : b.min.z};
        if (p[i].x * v.x + p[i].y * v.y + p[i].z * v.z + p[i].w < 0) return false;
    }
    return true;
}
// Too small on screen to matter. People, weapons and pickups are always drawn.
static bool Tiny(const DrawItem& d, Vector3 eye, float limit) { return !d.bones && !d.movable && Len(d.box.max - d.box.min) * 0.5f < limit * Dist((d.box.min + d.box.max) * 0.5f, eye); }
bool Renderer::Visible(const BoundingBox& b) const { return InPlanes(planes, 6, b); }

void Renderer::SetScene(Program& p) {
    p.V3f("uViewPos", cam.position); p.V3f("uSunDir", env.sunDir); p.V3f("uSunCol", env.sunCol);
    p.V3f("uAmbSky", env.ambSky * 1.15f); p.V3f("uAmbGround", env.ambGround);
    p.V3f("uSkyTop", env.skyTop); p.V3f("uSkyHorizon", env.skyHorizon); p.V3f("uFogCol", env.fogCol);
    p.V4("uFog", {env.fogDensity * 0.6f, env.fogFalloff, env.fogBase, env.volumetric * 0.8f});
    p.F("uTime", time);
}
RenderTexture2D Renderer::Icon(int w, int h, const std::function<void()>& submit, Vector3 c, float width) {
    Target big = MakeTarget(w * 2, h * 2, false, true); items.clear(); viewItems.clear(); submit(); std::vector<DrawItem> list; list.swap(viewItems); Target keep = big;
    env = Environment{}; env.sunDir = Norm(V3(0.6f, 0.75f, 0.35f)); env.sunCol = {2.6f, 2.5f, 2.3f}; env.ambSky = {0.9f, 0.95f, 1.05f}; env.ambGround = {0.35f, 0.33f, 0.3f}; env.fogDensity = 0; env.skyTop = {0.5f, 0.55f, 0.65f}; env.skyHorizon = {0.7f, 0.7f, 0.7f};
    cam.position = c + V3(3, 0.35f, 0); cam.target = c; cam.up = {0, 1, 0}; cam.fovy = 40; float hw = width / 2, hh = hw * h / w; Program& lit = Lit();
    rlDrawRenderBatchActive(); Bind(keep); rlEnableDepthMask(); rlClearColor(0, 0, 0, 0); rlClearScreenBuffers(); rlDisableColorBlend(); rlEnableDepthTest();
    rlSetMatrixProjection(MatrixOrtho(-hw, hw, -hh, hh, 0.1, 10)); rlSetMatrixModelview(MatrixLookAt(cam.position, cam.target, cam.up));
    rlEnableShader(lit.sh.id); SetScene(lit); lightCount = 0; SetLights(lit, Torch{}); lit.Tex("uOct", 10, octTex); lit.Tex("uPrevColor", 11, blackTex); lit.Tex("uPrevDepth", 12, blackTex); lit.I("uQuality", 0); lit.I("uDetail", 1); lit.F("uWet", 0); lit.F("uSnow", 0); lit.I("uRoofCount", 0); lit.I("uIcon", 1);
    std::vector<DrawItem> v2 = std::move(list); for (auto& d : v2) d.movable = true; DrawList(v2, lit, false); rlEnableShader(lit.sh.id); lit.I("uIcon", 0); rlDisableShader();
    RenderTexture2D out = LoadRenderTexture(w, h); rlEnableFramebuffer(out.id); rlViewport(0, 0, w, h); rlClearScreenBuffers(); rlDisableDepthTest(); // halve it for clean edges
    rlEnableShader(blur.sh.id); blur.Tex("uTex", 0, big.tex); rlDisableDepthMask(); rlDisableBackfaceCulling(); rlLoadDrawQuad(); rlDisableShader(); rlDisableFramebuffer();
    rlClearColor(0, 0, 0, 255); rlEnableColorBlend(); rlEnableBackfaceCulling(); rlEnableDepthMask(); rlActiveTextureSlot(0); rlViewport(0, 0, GetRenderWidth(), GetRenderHeight());
    rlMatrixMode(RL_PROJECTION); rlLoadIdentity(); rlOrtho(0, GetRenderWidth(), GetRenderHeight(), 0, 0, 1); rlMatrixMode(RL_MODELVIEW); rlLoadIdentity(); Free(big); return out;
}
void Renderer::PickLights() {
    // Nearest-edge-first keeps the lights that matter and hides changes at the far end of the list.
    std::vector<std::pair<float, int>> o;
    o.reserve(lights.size());
    for (int i = 0; i < (int)lights.size(); i++) {
        auto& l = lights[i];
        if (l.col.x + l.col.y + l.col.z < 0.01f) continue;
        Vector3 r{l.range, l.range, l.range};
        if (!Visible({l.pos - r, l.pos + r})) continue;
        o.push_back({Dist(l.pos, cam.position) - l.range, i});
    }
    std::sort(o.begin(), o.end());
    lightCount = std::min((int)o.size(), q.lights);
    for (int i = 0; i < lightCount; i++) {
        auto& l = lights[o[i].second];
        // Fade the last slots so lights do not pop as the player moves.
        float k = 1;
        if ((int)o.size() > q.lights && i >= q.lights - 3) k = Sat((o[q.lights].first - o[i].first) / 3.0f);
        lp[i] = {l.pos.x, l.pos.y, l.pos.z, l.range};
        lc[i] = {l.col.x * k, l.col.y * k, l.col.z * k, (float)l.tile};
    }
    stats.lights = lightCount;
}
void Renderer::SetLights(Program& p, const Torch& t) {
    p.I("uLightCount", lightCount);
    p.V4v("uLightPos", lp, lightCount); p.V4v("uLightCol", lc, lightCount);
    p.V4("uTorchPos", {t.pos.x, t.pos.y, t.pos.z, t.on}); p.V3f("uTorchDir", t.dir);
    p.M("uShadowMat0", shadowMat[0]); p.M("uShadowMat1", shadowMat[1]);
    p.Tex("uShadow0", 8, shadow[0].depth); p.Tex("uShadow1", 9, shadow[1].depth);
}

void Renderer::DrawList(std::vector<DrawItem>& list, Program& p, bool isShadow) {
    int mode = -1, scan = -1; float glow = -1, pom = -1;
    // Relief depth in metres for parallax mapping of the level's surfaces.
    auto relief = [](int m) { switch (m) { case M_BRICK: return 0.022f; case M_ROCK: return 0.07f; case M_PAVING: return 0.014f; case M_GROUND: return 0.035f; case M_SNOW: return 0.05f; case M_WOOD: return 0.012f; case M_PANEL: return 0.012f; case M_PLASTER: return 0.008f; case M_CONCRETE: return 0.012f; case M_ASPHALT: return 0.010f; case M_TILE: return 0.005f; case M_BARK: return 0.03f; default: return 0.0f; } };
    for (auto& d : list) {
        int m = d.bones ? 1 : (d.foliage ? 2 : (&list == &viewItems ? 3 : (d.movable ? 4 : 0)));
        if (m != mode) {
            mode = m; p.I("uMode", m);
            if (m == 2) rlDisableBackfaceCulling(); else rlEnableBackfaceCulling();
        }
        if (d.bones) p.Mv("uBones", d.bones, d.boneCount);
        bool cut = m == 2 || d.scan;
        if (isShadow) {
            Texture2D& t = depthMat.maps[MATERIAL_MAP_DIFFUSE].texture; t.id = !cut ? 0 : d.scan ? d.scan->albedo.id : mats[d.mat].maps[MATERIAL_MAP_DIFFUSE].texture.id;
            int s = m == 2 ? 1 : d.scan ? 2 : 0; if (s != scan) { scan = s; p.I("uCut", s); }
            DrawMesh(d.far ? *d.far : *d.mesh, depthMat, d.xf); rlEnableShader(p.sh.id); continue;
        }
        if ((int)(d.scan != nullptr) != scan) { scan = d.scan != nullptr; p.I("uScan", scan); }
        float pm = m == 0 && !d.scan && q.level > 0 ? relief(d.mat) / TileMetres(d.mat) : 0; if (pm != pom) { pom = pm; p.F("uPom", pm); }
        if (d.glow != glow) { glow = d.glow; p.F("uEmissive", glow); }
        mats[d.mat].maps[MATERIAL_MAP_DIFFUSE].color = {(unsigned char)(Sat(d.tint.x) * 255), (unsigned char)(Sat(d.tint.y) * 255), (unsigned char)(Sat(d.tint.z) * 255), 255};
        Texture2D& alb = mats[d.mat].maps[MATERIAL_MAP_DIFFUSE].texture; Texture2D& nrm = mats[d.mat].maps[MATERIAL_MAP_NORMAL].texture;
        unsigned keep = alb.id, keepN = nrm.id; if (d.scan) { alb.id = d.scan->albedo.id; nrm.id = d.scan->normal.id; }
        if (d.texOverride) alb.id = d.texOverride;
        Vector3 half = (d.box.max - d.box.min) * 0.5f; bool dist = d.far && Dist((d.box.min + d.box.max) * 0.5f, cam.position) > 26 * std::max({half.x, half.y, half.z, 0.3f});
        DrawMesh(dist ? *d.far : *d.mesh, mats[d.mat], d.xf);
        alb.id = keep; nrm.id = keepN;
        rlEnableShader(p.sh.id); // DrawMesh leaves no program bound
    }
    rlEnableBackfaceCulling();
}

void Renderer::ShadowPass() {
    stats.shadow = 0;
    bool sun = env.sunCol.x + env.sunCol.y + env.sunCol.z > 0.002f;
    float ext[2] = {26, 110};
    Vector3 fwd = Norm(Flat(cam.target - cam.position));
    tick++;
    for (int c = 0; c < 2; c++) {
        if ((c == 1 || q.lite) && havePrev && (tick & 1)) continue; // distant shadows are redrawn every other frame; map and matrix stay a pair
        Bind(shadow[c]);
        rlEnableDepthMask();
        rlClearScreenBuffers();
        float e = ext[c];
        Vector3 centre = cam.position + fwd * (e * 0.62f);
        Vector3 up = fabsf(env.sunDir.y) > 0.98f ? V3(1, 0, 0) : V3(0, 1, 0);
        Matrix lv = MatrixLookAt(env.sunDir * 1.0f, V3(0, 0, 0), up);
        // Snap to whole texels, otherwise shadow edges shimmer as the player moves.
        Vector3 ls = XformPoint(centre, lv);
        float texel = 2 * e / q.shadowSize;
        ls.x = floorf(ls.x / texel) * texel; ls.y = floorf(ls.y / texel) * texel;
        float depthR = c ? 260.0f : 120.0f;
        Matrix lp2 = MatrixOrtho(ls.x - e, ls.x + e, ls.y - e, ls.y + e, -ls.z - depthR, -ls.z + depthR);
        shadowMat[c] = MatrixMultiply(lv, lp2);
        if (!sun || (c == 1 && !q.farShadows)) continue;
        const Matrix& m = shadowMat[c];
        Vector4 r[4] = {{m.m0, m.m4, m.m8, m.m12}, {m.m1, m.m5, m.m9, m.m13}};
        Vector4 pl[4] = {{r[0].x, r[0].y, r[0].z, r[0].w + 1}, {-r[0].x, -r[0].y, -r[0].z, 1 - r[0].w},
                         {r[1].x, r[1].y, r[1].z, r[1].w + 1}, {-r[1].x, -r[1].y, -r[1].z, 1 - r[1].w}};
        std::vector<DrawItem> vis;
        for (auto& d : items)
            if (d.castsShadow && InPlanes(pl, 4, d.box) && !(c == 1 && d.bones) && !Tiny(d, cam.position, smallest * 2)) vis.push_back(d);
        rlSetMatrixProjection(lp2);
        rlSetMatrixModelview(lv);
        rlEnableDepthTest();
        rlColorMask(false, false, false, false);
        rlEnableShader(depth.sh.id);
        SetScene(depth);
        DrawList(vis, depth, true);
        rlColorMask(true, true, true, true);
        const GLenum unused = GL_COLOR_ATTACHMENT0; glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, &unused); // only the depth is read: spares phones the copy to memory
        stats.shadow += (int)vis.size();
    }
}

void Renderer::Pass(Program&, const Target* dst, unsigned fbo, bool keep) {
    if (dst) Bind(*dst); else { if (fbo) rlEnableFramebuffer(fbo); else rlDisableFramebuffer(); rlViewport(0, 0, outW, outH); }
    if (dst && !keep) { const GLenum old = GL_COLOR_ATTACHMENT0; glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, &old); } // every pixel is replaced, so the old picture need not be loaded
    rlDisableDepthTest(); rlDisableDepthMask(); rlDisableBackfaceCulling();
    rlLoadDrawQuad();
}

void Renderer::Render(Particles& fx, const Torch& torch, const PostFx& post, float viewFov, unsigned targetFbo) {
    rlDrawRenderBatchActive();
    rlDisableColorBlend();
    rlClearColor(0, 0, 0, 255);
    PickLights();
    ShadowPass();

    int prev = q.reflections ? 1 - cur : 0;
    Target& sc = scene[q.reflections ? cur : 0];
    Bind(sc);
    rlEnableDepthMask();
    rlClearScreenBuffers();

    Program& lit = Lit(); Program& sky = q.lite ? skyFast : skyFull;
    auto skySetup = [&] { rlEnableShader(sky.sh.id); SetScene(sky); sky.M("uInvVP", invVP); sky.V4("uSkyFx", {env.clouds, env.stars, env.ridge, 0}); };
    if (!q.lite) { skySetup(); Pass(sky, &sc, 0, true); }

    rlEnableDepthTest(); rlEnableDepthMask(); rlEnableBackfaceCulling();
    rlSetMatrixProjection(proj);
    rlSetMatrixModelview(view);
    // Front to back, so the depth test rejects hidden pixels early.
    static std::vector<std::pair<float, int>> order; static std::vector<DrawItem> vis, leaves; order.clear(); vis.clear(); leaves.clear();
    for (int i = 0; i < (int)items.size(); i++) { auto& d = items[i]; if (!Visible(d.box) || Tiny(d, cam.position, smallest)) continue; float dist = Dist((d.box.min + d.box.max) * 0.5f, cam.position); if (q.lite && d.mat == M_GRASS && dist - Len(d.box.max - d.box.min) * 0.5f > 20) continue; order.push_back({dist, i}); }
    std::sort(order.begin(), order.end());
    // Leaves first write depth only. The lit pass then shades just the front-most leaf instead of every layer.
    for (auto& [dist, i] : order) (items[i].foliage && !q.lite ? leaves : vis).push_back(items[i]);
    stats.drawn = (int)order.size(); stats.culled = (int)(items.size() - order.size());
    if (!leaves.empty()) { rlColorMask(false, false, false, false); rlEnableShader(depth.sh.id); SetScene(depth); DrawList(leaves, depth, true); rlColorMask(true, true, true, true); }
    rlEnableShader(lit.sh.id);
    SetScene(lit);
    SetLights(lit, torch);
    lit.Tex("uOct", 10, octTex);
    bool refl = q.reflections && havePrev;
    lit.Tex("uPrevColor", 11, refl ? scene[prev].tex : blackTex);
    lit.Tex("uPrevDepth", 12, refl ? scene[prev].depth : blackTex);
    lit.M("uPrevVP", prevVP);
    lit.I("uQuality", refl ? 2 : std::min(q.level, 1)); lit.I("uDetail", q.level);
    lit.F("uWet", env.wet); lit.F("uSnow", env.snow);
    Vector4 roof[8], top[8]; int roofs = env.snow > 0 ? std::min(8, (int)env.roofs.size()) : 0; for (int i = 0; i < roofs; i++) { roof[i] = env.roofs[i].area; top[i] = {env.roofs[i].top, 0, 0, 0}; }
    lit.I("uRoofCount", roofs); lit.V4v("uRoof", roof, roofs); lit.V4v("uRoofTop", top, roofs);
    DrawList(vis, lit, false);
    if (!leaves.empty()) { rlDisableDepthMask(); DrawList(leaves, lit, false); rlEnableDepthMask(); } // depth is already there

    if (q.lite) { skySetup(); rlEnableDepthTest(); rlDisableDepthMask(); rlDisableBackfaceCulling(); rlLoadDrawQuad(); } // last, so that only the visible part is computed

    // Transparent particles: depth-tested, not depth-written, premultiplied alpha.
    rlDisableDepthMask();
    rlDisableBackfaceCulling();
    rlEnableColorBlend();
    rlSetBlendFactors(1, 0x0303 /*GL_ONE_MINUS_SRC_ALPHA*/, 0x8006 /*GL_FUNC_ADD*/);
    BeginShaderMode(particle.sh);
    rlEnableShader(particle.sh.id);
    SetScene(particle);
    rlSetBlendMode(RL_BLEND_CUSTOM);
    rlSetMatrixProjection(proj); rlSetMatrixModelview(view); fx.Draw(cam, tex->particleAtlas);
    EndShaderMode();
    rlDrawRenderBatchActive();
    rlSetBlendMode(RL_BLEND_ALPHA);
    rlDisableColorBlend();
    rlEnableDepthMask();

    if (!viewItems.empty()) {
        rlSetMatrixProjection(MatrixPerspective(viewFov * DEG2RAD, (float)outW / outH, 0.01, 20));
        rlSetMatrixModelview(view);
        rlEnableDepthTest();
        rlEnableShader(lit.sh.id);
        DrawList(viewItems, lit, false);
    }
    rlDisableShader();

    // ---- post ----
    if (q.lite) {
        Program& c = compositeFast; rlEnableShader(c.sh.id); c.Tex("uTex", 0, sc.tex); c.V4("uGrade", {env.tint.x, env.tint.y, env.tint.z, env.saturation}); c.V4("uTone", {env.exposure * 1.08f, env.contrast * 1.05f, 0.45f, 0});
        c.V4("uFx", {post.damage, post.lowHealth, post.chroma, post.flash}); Pass(c, nullptr, targetFbo);
    } else {
    if (q.ssao) {
        rlEnableShader(ssao.sh.id);
        ssao.Tex("uDepth", 0, sc.depth);
        float ty = tanf(cam.fovy * DEG2RAD * 0.5f);
        ssao.V4("uProj", {ty * outW / outH, ty, kNear, kFar});
        Pass(ssao, &aoRaw);
        rlEnableShader(blur.sh.id);
        blur.Tex("uTex", 0, aoRaw.tex);
        Pass(blur, &aoBlur);
    }
    rlEnableShader(volume.sh.id);
    SetScene(volume);
    SetLights(volume, torch);
    volume.Tex("uDepth", 0, sc.depth);
    volume.M("uInvVP", invVP);
    volume.I("uSteps", q.volSteps);
    Pass(volume, &vol);
    // Average one period of the ray-march dither.
    rlEnableShader(blur.sh.id);
    blur.Tex("uTex", 0, vol.tex);
    Pass(blur, &volBlur);
    for (int i = 0; i < 6; i++) {
        rlEnableShader(down.sh.id);
        down.Tex("uTex", 0, i ? bloom[i - 1].tex : sc.tex);
        down.F("uFirst", i == 0);
        Pass(down, &bloom[i]);
    }
    rlEnableColorBlend();
    rlSetBlendMode(RL_BLEND_ADD_COLORS);
    for (int i = 4; i >= 0; i--) {
        rlEnableShader(up.sh.id);
        up.Tex("uTex", 0, bloom[i + 1].tex);
        Pass(up, &bloom[i], 0, true);
    }
    rlSetBlendMode(RL_BLEND_ALPHA);
    rlDisableColorBlend();

    rlEnableShader(composite.sh.id);
    composite.Tex("uTex", 0, sc.tex);
    composite.Tex("uAO", 1, q.ssao ? aoBlur.tex : whiteTex);
    composite.Tex("uVol", 2, volBlur.tex);
    composite.Tex("uDepth", 4, sc.depth);
    composite.Tex("uBloom", 3, bloom[0].tex);
    composite.V4("uGrade", {env.tint.x, env.tint.y, env.tint.z, env.saturation});
    composite.V4("uTone", {env.exposure * 1.08f, env.contrast * 1.05f, 0.45f, 0.016f});
    composite.V4("uFx", {post.damage, post.lowHealth, post.chroma, post.flash});
    composite.F("uBloomAmt", env.bloom);
    composite.F("uTime", time);
    Pass(composite, &ldr);

    rlEnableShader(fxaa.sh.id);
    fxaa.Tex("uTex", 0, ldr.tex);
    fxaa.F("uAmount", q.fxaa ? 1.0f : 0.0f); fxaa.F("uSharp", q.level >= 2 ? 0.55f : q.level == 1 ? 0.35f : 0.0f);
    Pass(fxaa, nullptr, targetFbo);

    }
    // Leave rlgl ready for 2D drawing.
    rlDisableShader();
    for (int i = 0; i < 13; i++) { rlActiveTextureSlot(i); rlDisableTexture(); }
    rlActiveTextureSlot(0);
    rlEnableColorBlend();
    rlEnableBackfaceCulling();
    rlEnableDepthMask();
    rlDisableDepthTest();
    rlMatrixMode(RL_PROJECTION);
    rlLoadIdentity();
    rlOrtho(0, outW, outH, 0, 0, 1);
    rlMatrixMode(RL_MODELVIEW);
    rlLoadIdentity();
    prevVP = vp;
    havePrev = true;
    if (q.reflections) cur = 1 - cur;
}
