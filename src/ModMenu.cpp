#include <Headers/ModMenu.hpp>
#include <Headers/Drawing.hpp>
#include <Headers/Utility.hpp>
#include "imgui.h"
#include <cmath>
#include <cstring>
#include <cstdint>

namespace O {
    constexpr uintptr_t FACADE        = 0x08A12340;
    constexpr uintptr_t STATIC_FIELDS = 0xB8;
    constexpr uintptr_t MATCH         = 0x00;
    constexpr uintptr_t LOCAL_PLAYER  = 0x44;
    constexpr uintptr_t DICT          = 0x98;
    constexpr uintptr_t DICT_ENTRIES  = 0x18;
    constexpr uintptr_t DICT_COUNT    = 0x20;
    constexpr uintptr_t CAM_INST      = 0x08B56780;
    constexpr uintptr_t CAM_PTR       = 0x10;
    constexpr uintptr_t VIEW_MATRIX   = 0xDC;
    constexpr uintptr_t IS_DEAD       = 0x4C;
    constexpr uintptr_t TEAM_ID       = 0x24C;
    constexpr uintptr_t NICKNAME      = 0x250;
    constexpr uintptr_t DATA_POOL     = 0x58;
    constexpr uintptr_t DATA_HP       = 0x10;
    constexpr uintptr_t DATA_MAX_HP   = 0x14;
    constexpr uintptr_t HEAD_POS      = 0x3B0;
    constexpr uintptr_t ROOT_POS      = 0x3BC;
}

struct Vec3 { float x, y, z; };
struct Vec2 { float x, y; };

static uintptr_t g_base = 0;
static float     g_view[16];
static Vec3      g_aimTarget;
static bool      g_hasAim = false;
static bool      g_crossOnTarget = false;
static bool      g_trigState = false;

struct Cfg {
    bool  esp = true, box = true, line = true, dist = true, name = true, hp = true;
    bool  aim = false;
    bool  trigger = false, aimOnFire = false, trigByte = true;
    float fov = 200.f, smooth = 0.4f, eye = 1.5f, yawCorr = 0.f, crossPx = 40.f;
    int   aimOff = 0x0;
    int   trigOff = 0x0, trigVal = 1;
} cfg;

template <typename T> static inline T rd(uintptr_t a) {
    if (a < 0x10000) return T{};
    return *(T*)a;
}

static bool W2S(const Vec3& w, float sw, float sh, Vec2& o) {
    const float* m = g_view;
    float cw = m[3]*w.x + m[7]*w.y + m[11]*w.z + m[15];
    if (cw < 0.01f) return false;
    float cx = m[0]*w.x + m[4]*w.y + m[8]*w.z  + m[12];
    float cy = m[1]*w.x + m[5]*w.y + m[9]*w.z  + m[13];
    o.x = (sw * 0.5f) * (1.f + cx / cw);
    o.y = (sh * 0.5f) * (1.f - cy / cw);
    return true;
}

static void ReadName(uintptr_t p, char* out, size_t max) {
    memset(out, 0, max);
    int32_t len = rd<int32_t>(p + 0x10);
    if (len <= 0 || len > 24) return;
    uint16_t buf[26]{};
    memcpy(buf, (void*)(p + 0x14), len * 2);
    for (int i = 0; i < len && (size_t)i < max - 1; i++)
        out[i] = (buf[i] >= 32 && buf[i] < 128) ? (char)buf[i] : '?';
}

static void Collect(float sw, float sh) {
    g_hasAim = false;
    g_crossOnTarget = false;
    if (!g_base) return;

    uintptr_t facade = rd<uintptr_t>(g_base + O::FACADE);
    uintptr_t sf     = rd<uintptr_t>(facade + O::STATIC_FIELDS);
    uintptr_t match  = rd<uintptr_t>(sf + O::MATCH);
    if (!match) return;
    uintptr_t local = rd<uintptr_t>(match + O::LOCAL_PLAYER);
    if (!local) return;

    uintptr_t camClass = rd<uintptr_t>(g_base + O::CAM_INST);
    uintptr_t camObj   = rd<uintptr_t>(camClass + O::CAM_PTR);
    if (!camObj) return;
    memcpy(g_view, (void*)(camObj + O::VIEW_MATRIX), sizeof(g_view));

    int32_t localTeam = rd<int32_t>(local + O::TEAM_ID);
    Vec3 localPos = rd<Vec3>(local + O::ROOT_POS);

    uintptr_t dict = rd<uintptr_t>(match + O::DICT);
    uintptr_t entries = rd<uintptr_t>(dict + O::DICT_ENTRIES);
    int32_t total = rd<int32_t>(dict + O::DICT_COUNT);
    if (!entries || total <= 0 || total > 64) return;

    float best = cfg.fov;
    auto* dl = ImGui::GetBackgroundDrawList();

    for (int i = 0; i < total; i++) {
        uintptr_t e = rd<uintptr_t>(entries + 0x20 + i * 0x18 + 0x10);
        if (!e || e == local) continue;
        if (rd<bool>(e + O::IS_DEAD)) continue;
        if (rd<int32_t>(e + O::TEAM_ID) == localTeam) continue;

        Vec3 head = rd<Vec3>(e + O::HEAD_POS);
        Vec3 root = rd<Vec3>(e + O::ROOT_POS);
        Vec2 sH, sR;
        if (!W2S(head, sw, sh, sH)) continue;
        if (!W2S(root, sw, sh, sR)) continue;

        uintptr_t pool = rd<uintptr_t>(e + O::DATA_POOL);
        int32_t hp = rd<int32_t>(pool + O::DATA_HP);
        int32_t mx = rd<int32_t>(pool + O::DATA_MAX_HP);
        if (hp <= 0) continue;
        if (mx <= 0) mx = 200;

        if (cfg.esp) {
            float h = sR.y - sH.y, w = h * 0.45f;
            if (cfg.box)
                dl->AddRect({sH.x-w/2, sH.y}, {sH.x+w/2, sR.y},
                            IM_COL32(0,255,120,220), 0.f, 0, 1.5f);
            if (cfg.line)
                dl->AddLine({sw/2, sh}, {sH.x, sH.y}, IM_COL32(255,255,255,130), 1.f);
            if (cfg.hp) {
                float f = (float)hp / (float)mx;
                dl->AddRectFilled({sH.x-w/2-6, sH.y}, {sH.x-w/2-2, sR.y},
                                  IM_COL32(30,30,30,180));
                dl->AddRectFilled({sH.x-w/2-6, sR.y - (sR.y-sH.y)*f},
                                  {sH.x-w/2-2, sR.y}, IM_COL32(0,220,60,230));
            }
            if (cfg.dist) {
                char b[32];
                float dx = root.x-localPos.x, dz = root.z-localPos.z;
                snprintf(b, 32, "%.0fm", sqrtf(dx*dx + dz*dz));
                dl->AddText({sH.x-w/2, sH.y-18}, IM_COL32(255,255,0,255), b);
            }
            if (cfg.name) {
                char nm[26];
                ReadName(rd<uintptr_t>(e + O::NICKNAME), nm, sizeof(nm));
                dl->AddText({sH.x-w/2, sH.y-34}, IM_COL32(200,220,255,255), nm);
            }
        }

        if (cfg.aim) {
            float dx = sH.x - sw/2, dy = sH.y - sh/2;
            float d = sqrtf(dx*dx + dy*dy);
            if (d < cfg.crossPx) g_crossOnTarget = true;
            if (d < best) { best = d; g_aimTarget = head; g_hasAim = true; }
        }
    }
}

static uintptr_t Local() {
    uintptr_t facade = rd<uintptr_t>(g_base + O::FACADE);
    uintptr_t sf     = rd<uintptr_t>(facade + O::STATIC_FIELDS);
    uintptr_t match  = rd<uintptr_t>(sf + O::MATCH);
    if (!match) return 0;
    return rd<uintptr_t>(match + O::LOCAL_PLAYER);
}

static bool Firing(uintptr_t local) {
    if (!cfg.trigOff) return false;
    uintptr_t a = local + cfg.trigOff;
    if (a < 0x10000) return false;
    return cfg.trigByte ? (*(uint8_t*)a != 0) : (*(int32_t*)a != 0);
}

static void ApplyAim() {
    if (!cfg.aim) return;
    uintptr_t local = Local();
    if (!local) return;
    if (cfg.aimOnFire && !Firing(local)) return;
    if (!g_hasAim) return;

    Vec3 lp = rd<Vec3>(local + O::ROOT_POS);
    float dx = g_aimTarget.x - lp.x;
    float dy = g_aimTarget.y - (lp.y + cfg.eye);
    float dz = g_aimTarget.z - lp.z;

    float yaw   = atan2f(dx, dz) * 57.29578f + cfg.yawCorr;
    float pitch = -atan2f(dy, sqrtf(dx*dx + dz*dz)) * 57.29578f;
    while (yaw > 180.f) yaw -= 360.f;
    while (yaw < -180.f) yaw += 360.f;

    float* rot = (float*)(local + cfg.aimOff);
    if ((uintptr_t)rot < 0x10000) return;
    rot[0] += (pitch - rot[0]) * cfg.smooth;
    rot[1] += (yaw   - rot[1]) * cfg.smooth;
}

static void ApplyTrigger() {
    if (!cfg.trigger) { g_trigState = false; return; }
    uintptr_t local = Local();
    if (!local) return;
    uintptr_t a = local + cfg.trigOff;
    if (a < 0x10000) return;

    if (g_crossOnTarget && !g_trigState) {
        if (cfg.trigByte) *(uint8_t*)a = (uint8_t)cfg.trigVal;
        else              *(int32_t*)a = cfg.trigVal;
        g_trigState = true;
    } else if (!g_crossOnTarget && g_trigState) {
        if (cfg.trigByte) *(uint8_t*)a = 0;
        else              *(int32_t*)a = 0;
        g_trigState = false;
    }
}

static void Probe(uintptr_t local) {
    if (!local) { ImGui::Text("local: 0 (fora da partida)"); return; }
    float* rot = (float*)(local + cfg.aimOff);
    ImGui::Text("addr: %p", (void*)rot);
    ImGui::Text("f0=%.3f  f1=%.3f  f2=%.3f", rot[0], rot[1], rot[2]);
    uintptr_t t = local + cfg.trigOff;
    ImGui::Text("fire=%.0f", (float)(cfg.trigByte ? *(uint8_t*)t : *(int32_t*)t));
}

void ModMenu::DrawMenu(int, int) {
    ImGui::Begin("FF Menu");
    if (ImGui::CollapsingHeader("ESP", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Checkbox("Ligar ESP", &cfg.esp);
        ImGui::Checkbox("Caixa", &cfg.box);
        ImGui::Checkbox("Linha", &cfg.line);
        ImGui::Checkbox("Distancia", &cfg.dist);
        ImGui::Checkbox("Nome", &cfg.name);
        ImGui::Checkbox("Vida", &cfg.hp);
    }
    if (ImGui::CollapsingHeader("Aimbot", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Checkbox("Ligar aim", &cfg.aim);
        ImGui::SliderFloat("FOV", &cfg.fov, 20.f, 600.f);
        ImGui::SliderFloat("Smooth", &cfg.smooth, 0.05f, 1.f);
        ImGui::SliderFloat("Altura olho", &cfg.eye, 0.5f, 2.f);
        ImGui::SliderFloat("Corr. yaw", &cfg.yawCorr, -180.f, 180.f);
        ImGui::InputInt("Offset rotacao", &cfg.aimOff, 4, 0x10);
        ImGui::Checkbox("Aim so atirando", &cfg.aimOnFire);
        ImGui::Separator();
        ImGui::Checkbox("Trigger bot", &cfg.trigger);
        ImGui::SliderFloat("Raio da mira", &cfg.crossPx, 5.f, 150.f);
        ImGui::InputInt("Offset fire", &cfg.trigOff, 4, 0x10);
        ImGui::InputInt("Valor fire", &cfg.trigVal);
        ImGui::Checkbox("Fire como byte", &cfg.trigByte);
        Probe(Local());
    }
    ImGui::End();
}

static void Frame(int w, int h) {
    Collect((float)w, (float)h);
    ModMenu::DrawMenu(w, h);
    ApplyAim();
    ApplyTrigger();
}

void ModMenu::HackThread() {
    Drawing::InitMenu(Frame);
    while (!Utility::IsLibraryLoaded("libil2cpp.so")) sleep(1);
    g_base = Utility::GetBaseAddress("libil2cpp.so");
    LOGI("base: 0x%lx", g_base);
}
