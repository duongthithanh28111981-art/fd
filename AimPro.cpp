#include <jni.h>
#include <dlfcn.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <stdint.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <string>
#include <fstream>
#include <android/log.h>

#define LOG_TAG "AimPro"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define PI_F 3.14159265358979323846f
#define R2D  (180.0f / PI_F)

// ============================================================
// CONFIG STRUCT
// ============================================================
struct Settings {
    bool  on = true;
    bool  aimbot = true;
    bool  aimlock = true;
    bool  noRecoil = true;     // Chống rung tâm
    bool  straightBullet = true; // Đạn thẳng (dự đoán)
    
    float fov = 120.0f;
    float smooth = 5.0f;
    float maxDist = 250.0f;
    float bulletSpeed = 700.0f;
    float bulletGrav = 9.8f;
    int   myTeam = 0;
    int   tickMs = 5;

    // Camera Base
    uint64_t camAddr = 0;
    uint32_t oCamPos = 0;
    uint32_t oCamPitch = 0;
    uint32_t oCamYaw = 0;
    uint32_t oCamRecoil = 0;

    // Player Base
    uint64_t entBase = 0;
    uint64_t entCount = 0;
    uint32_t oEntHead = 0;
    uint32_t oEntVel = 0;
    uint32_t oEntTeam = 0;
    uint32_t oEntHp = 0;
};

static Settings C;
static const char* CFG_PATH = "/sdcard/AimPro.json";

// ============================================================
// JSON PARSER
// ============================================================
static std::string Field(const std::string& s, const char* k) {
    std::string key = "\"" + std::string(k) + "\"";
    size_t p = s.find(key);
    if (p == std::string::npos) return "";
    p = s.find(':', p);
    if (p == std::string::npos) return "";
    p++;
    while (p < s.size() && strchr(" \t\r\n", s[p])) p++;
    size_t e = p;
    if (s[p] == '"') {
        e++;
        while (e < s.size() && s[e] != '"') e++;
        return s.substr(p + 1, e - p - 1);
    }
    while (e < s.size() && s[e] != ',' && s[e] != '}' && s[e] != '\n' && s[e] != '\r') e++;
    std::string v = s.substr(p, e - p);
    while (!v.empty() && strchr(" \t\r\n", v.back())) v.pop_back();
    return v;
}

static void LoadCfg() {
    std::ifstream f(CFG_PATH);
    if (!f.is_open()) { LOGI("No config at %s", CFG_PATH); return; }
    std::string all((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    f.close();
    auto S = [&](const char* k){ return Field(all, k); };

    if (!S("on").empty()) C.on = (S("on") == "true");
    if (!S("aimbot").empty()) C.aimbot = (S("aimbot") == "true");
    if (!S("aimlock").empty()) C.aimlock = (S("aimlock") == "true");
    if (!S("noRecoil").empty()) C.noRecoil = (S("noRecoil") == "true");
    if (!S("straightBullet").empty()) C.straightBullet = (S("straightBullet") == "true");
    if (!S("fov").empty()) C.fov = std::stof(S("fov"));
    if (!S("smooth").empty()) C.smooth = std::stof(S("smooth"));
    if (!S("maxDist").empty()) C.maxDist = std::stof(S("maxDist"));
    if (!S("bulletSpeed").empty()) C.bulletSpeed = std::stof(S("bulletSpeed"));
    if (!S("bulletGrav").empty()) C.bulletGrav = std::stof(S("bulletGrav"));
    if (!S("myTeam").empty()) C.myTeam = std::stoi(S("myTeam"));
    if (!S("tickMs").empty()) C.tickMs = std::stoi(S("tickMs"));

    if (!S("camAddr").empty()) C.camAddr = std::stoull(S("camAddr"));
    if (!S("oCamPos").empty()) C.oCamPos = std::stoul(S("oCamPos"));
    if (!S("oCamPitch").empty()) C.oCamPitch = std::stoul(S("oCamPitch"));
    if (!S("oCamYaw").empty()) C.oCamYaw = std::stoul(S("oCamYaw"));
    if (!S("oCamRecoil").empty()) C.oCamRecoil = std::stoul(S("oCamRecoil"));

    if (!S("entBase").empty()) C.entBase = std::stoull(S("entBase"));
    if (!S("entCount").empty()) C.entCount = std::stoull(S("entCount"));
    if (!S("oEntHead").empty()) C.oEntHead = std::stoul(S("oEntHead"));
    if (!S("oEntVel").empty()) C.oEntVel = std::stoul(S("oEntVel"));
    if (!S("oEntTeam").empty()) C.oEntTeam = std::stoul(S("oEntTeam"));
    if (!S("oEntHp").empty()) C.oEntHp = std::stoul(S("oEntHp"));

    LOGI("Config Loaded. Aimbot=%d, AimLock=%d, NoRecoil=%d", C.aimbot, C.aimlock, C.noRecoil);
}

// ============================================================
// MATH & MEMORY
// ============================================================
struct V3 { float x, y, z; };
static inline V3 Sub(V3 a, V3 b) { return {a.x-b.x, a.y-b.y, a.z-b.z}; }
static inline V3 Add(V3 a, V3 b) { return {a.x+b.x, a.y+b.y, a.z+b.z}; }
static inline V3 Mul(V3 a, float s) { return {a.x*s, a.y*s, a.z*s}; }
static inline float Len(V3 v) { return sqrtf(v.x*v.x + v.y*v.y + v.z*v.z); }
static inline float NormA(float a) { while (a > 180.f) a -= 360.f; while (a < -180.f) a += 360.f; return a; }

static uintptr_t GetBase(const char* lib) {
    void* h = dlopen(lib, RTLD_NOW);
    if (!h) return 0;
    Dl_info i{};
    if (dladdr(dlsym(h, "JNI_OnLoad"), &i) && i.dli_fbase)
        return (uintptr_t)i.dli_fbase;
    return 0;
}

static void WrF(uint64_t a, float v) {
    uintptr_t ps = sysconf(_SC_PAGESIZE);
    uintptr_t pg = a & ~(ps - 1);
    mprotect((void*)pg, ps * 2, PROT_READ | PROT_WRITE | PROT_EXEC);
    *(float*)a = v;
    __builtin___clear_cache((char*)a, (char*)(a + 4));
}

static void CalcAng(V3 src, V3 dst, float& p, float& y) {
    V3 d = Sub(dst, src);
    float hyp = sqrtf(d.x*d.x + d.y*d.y);
    p = atan2f(-d.z, hyp) * R2D;
    y = atan2f(d.x, d.y) * R2D;
    if (y < 0) y += 360.f;
}

// ============================================================
// STRAIGHT BULLET (Dự đoán & Bù trọng lực)
// ============================================================
static V3 PredictTarget(V3 camPos, V3 tgtPos, V3 tgtVel) {
    if (!C.straightBullet) return tgtPos;
    
    // Thời gian đạn bay tới (t = khoảng cách / tốc độ)
    float dist = Len(Sub(tgtPos, camPos));
    float t = dist / C.bulletSpeed;

    // Dự đoán vị trí tương lai
    V3 lead = Add(tgtPos, Mul(tgtVel, t));

    // Bù trọng lực (drop = 0.5 * g * t^2)
    float drop = 0.5f * C.bulletGrav * t * t;
    lead.z += drop; 

    return lead;
}

// ============================================================
// FIND & AIM
// ============================================================
static void ApplyAim(uint64_t cam, V3 aimPt) {
    V3 camPos = *(V3*)(cam + C.oCamPos);
    float wP, wY;
    CalcAng(camPos, aimPt, wP, wY);

    uint64_t pA = cam + C.oCamPitch;
    uint64_t yA = cam + C.oCamYaw;

    float cP = *(float*)pA;
    float cY = *(float*)yA;

    float nP = cP + (NormA(wP - cP) / C.smooth);
    float nY = cY + (NormA(wY - cY) / C.smooth);

    if (nP >  89.f) nP =  89.f;
    if (nP < -89.f) nP = -89.f;

    WrF(pA, nP);
    WrF(yA, NormA(nY));
}

static uint64_t PickTarget(uintptr_t base, uint64_t cam) {
    int cnt = *(int*)(base + C.entCount);
    if (cnt <= 0 || cnt > 128) return 0;

    uint64_t list = base + C.entBase;
    V3 camPos = *(V3*)(cam + C.oCamPos);
    float cP = *(float*)(cam + C.oCamPitch);
    float cY = *(float*)(cam + C.oCamYaw);

    uint64_t best = 0;
    float bestA = C.fov;

    for (int i = 0; i < cnt; i++) {
        uint64_t ent = *(uint64_t*)(list + (i * 8));
        if (!ent) continue;

        int hp = *(int*)(ent + C.oEntHp);
        int team = *(int*)(ent + C.oEntTeam);
        if (hp <= 0 || team == C.myTeam) continue;

        V3 hPos = *(V3*)(ent + C.oEntHead);
        if (hPos.x == 0 && hPos.y == 0 && hPos.z == 0) continue;

        float dist = Len(Sub(hPos, camPos));
        if (dist < 1.f || dist > C.maxDist) continue;

        float wP, wY;
        CalcAng(camPos, hPos, wP, wY);
        float dP = NormA(wP - cP);
        float dY = NormA(wY - cY);
        float angle = sqrtf(dP*dP + dY*dY);

        if (angle < bestA) {
            bestA = angle;
            best = ent;
        }
    }
    return best;
}

// ============================================================
// MAIN LOOP
// ============================================================
static void* Worker(void*) {
    sleep(15); // Wait for game load

    uintptr_t base = GetBase("libil2cpp.so");
    if (!base) { LOGI("libil2cpp.so not found"); return nullptr; }
    LOGI("Base: 0x%lx", base);

    while (true) {
        if (!C.on) { usleep(200000); continue; }

        uint64_t cam = *(uint64_t*)(base + C.camAddr);
        if (!cam) { usleep(50000); continue; }

        // 1. CHỐNG RUNG TÂM (No Recoil)
        if (C.noRecoil && C.oCamRecoil != 0) {
            WrF(cam + C.oCamRecoil, 0.0f);
        }

        // 2. TÌM MỤC TIÊU
        uint64_t tgt = PickTarget(base, cam);
        
        if (tgt && (C.aimbot || C.aimlock)) {
            V3 hPos = *(V3*)(tgt + C.oEntHead);
            V3 vel = *(V3*)(tgt + C.oEntVel);

            // 3. ĐẠN THẲNG (Prediction)
            V3 aimPt = PredictTarget(*(V3*)(cam + C.oCamPos), hPos, vel);
            
            // 4. KÉO TÂM (Aimbot / Aimlock)
            ApplyAim(cam, aimPt);
        }

        usleep(C.tickMs * 1000);
    }
    return nullptr;
}

__attribute__((constructor))
void Init() {
    LOGI("AimPro Loaded");
    LoadCfg();
    pthread_t t;
    pthread_create(&t, nullptr, Worker, nullptr);
    pthread_detach(t);
}