// libalas.so — in-process auto-repeat for Azur Lane (JMBQ mod companion)
// Pure il2cpp API: enumerate active UnityEngine.UI.Button, match child Text,
// invoke onClick. No Dobby hooks needed.
#include <jni.h>
#include <android/log.h>
#include <dlfcn.h>
#include <pthread.h>
#include <unistd.h>
#include <string>
#include <vector>
#include <cstring>
#include <cstdio>
#include <atomic>
#include <sys/stat.h>
#include <ctime>
#include <csetjmp>
#include <csignal>

#define LOG_TAG "ALAS"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, LOG_TAG, __VA_ARGS__)

// ---- il2cpp API signatures ----
typedef void* (*il2cpp_domain_get_t)();
typedef void* (*il2cpp_thread_attach_t)(void*);
typedef void** (*il2cpp_domain_get_assemblies_t)(void*, size_t*);
typedef void* (*il2cpp_assembly_get_image_t)(void*);
typedef const char* (*il2cpp_image_get_name_t)(void*);
typedef void* (*il2cpp_class_from_name_t)(void*, const char*, const char*);
typedef const char* (*il2cpp_class_get_name_t)(void*);
typedef void* (*il2cpp_class_get_method_from_name_t)(void*, const char*, int);
typedef void* (*il2cpp_runtime_invoke_t)(void*, void*, void**, void**);
typedef void* (*il2cpp_string_new_t)(const char*);
typedef void* (*il2cpp_class_get_type_t)(void*);
typedef void* (*il2cpp_type_get_object_t)(void*);
typedef void* (*il2cpp_object_new_t)(void*);

// ---- ARCHITECTURE NOTE (learned the hard way) ----
// This game's protection hooks il2cpp exports and ABORTS THE GAME when they
// are called from a thread that didn't run il2cpp_init (foreign thread):
// worker-thread domain_get -> our SIGSEGV handler catches it, but the
// protection has already poisoned state -> il2cpp_init aborts 3s later.
// Therefore: NO dedicated worker thread. All il2cpp work is posted to the
// Android MAIN thread (the same thread that ran il2cpp_init and is a
// legitimate attached il2cpp thread) via Handler.postDelayed from Boot.smali.
typedef void* (*il2cpp_array_new_t)(void*, unsigned long);

static il2cpp_domain_get_t p_domain_get;
static il2cpp_thread_attach_t p_thread_attach;
static il2cpp_domain_get_assemblies_t p_domain_get_assemblies;
static il2cpp_assembly_get_image_t p_assembly_get_image;
static il2cpp_image_get_name_t p_image_get_name;
static il2cpp_class_from_name_t p_class_from_name;
static il2cpp_class_get_name_t p_class_get_name;
static il2cpp_class_get_method_from_name_t p_get_method;
static il2cpp_runtime_invoke_t p_runtime_invoke;
static il2cpp_string_new_t p_string_new;
static il2cpp_class_get_type_t p_class_get_type;
static il2cpp_type_get_object_t p_type_get_object;

static std::atomic<bool> g_running{false};
static std::atomic<bool> g_enabled{true};

// ---------------- config ----------------
struct Config {
    bool enabled = true;
    bool debug = false;
    long interval_ms = 700;
    std::vector<std::string> texts{"再次前往", "再次出击", "确认", "继续"};
} g_cfg;

static std::string ReadConfigFile() {
    // game private files dir is preferable; try both
    const char* paths[] = {
        "/sdcard/Android/data/com.bilibili.azurlane/files/alas_config.txt",
        "/sdcard/KPM/alas_config.txt",
    };
    for (const char* p : paths) {
        FILE* f = fopen(p, "rb");
        if (!f) continue;
        std::string out;
        char buf[512];
        size_t n;
        while ((n = fread(buf, 1, sizeof(buf), f)) > 0) out.append(buf, n);
        fclose(f);
        LOGI("config loaded from %s", p);
        return out;
    }
    return "";
}

static void ApplyConfig(const std::string& raw) {
    if (raw.empty()) return;
    // lines: enabled=1 ; interval=700 ; texts=再次前往|再次出击|确认|继续
    size_t pos = 0;
    while (pos < raw.size()) {
        size_t eol = raw.find('\n', pos);
        if (eol == std::string::npos) eol = raw.size();
        std::string line = raw.substr(pos, eol - pos);
        pos = eol + 1;
        // strip \r
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = line.substr(0, eq), v = line.substr(eq + 1);
        if (k == "enabled") g_cfg.enabled = (v == "1" || v == "true");
        else if (k == "debug") g_cfg.debug = (v == "1" || v == "true");
        else if (k == "interval") g_cfg.interval_ms = atol(v.c_str());
        else if (k == "texts") {
            g_cfg.texts.clear();
            size_t p2 = 0;
            while (p2 <= v.size()) {
                size_t sep = v.find('|', p2);
                if (sep == std::string::npos) sep = v.size();
                std::string t = v.substr(p2, sep - p2);
                if (!t.empty()) g_cfg.texts.push_back(t);
                p2 = sep + 1;
                if (sep == v.size()) break;
            }
        }
    }
    g_enabled = g_cfg.enabled;
    LOGI("config applied: enabled=%d interval=%ld texts=%zu",
         (int)g_cfg.enabled, g_cfg.interval_ms, g_cfg.texts.size());
}

// persist current settings back to the config file (used by the in-menu toggle)
static const char* kConfigPath = "/sdcard/Android/data/com.bilibili.azurlane/files/alas_config.txt";

static void WriteConfigFile() {
    std::string s;
    s += "enabled=";
    s += (g_cfg.enabled ? "1" : "0");
    s += "\ndebug=";
    s += (g_cfg.debug ? "1" : "0");
    char num[64];
    snprintf(num, sizeof(num), "\ninterval=%ld\ntexts=", g_cfg.interval_ms);
    s += num;
    for (size_t i = 0; i < g_cfg.texts.size(); i++) {
        if (i) s += "|";
        s += g_cfg.texts[i];
    }
    s += "\n";
    FILE* f = fopen(kConfigPath, "wb");
    if (!f) { LOGE("cannot write config %s", kConfigPath); return; }
    fwrite(s.data(), 1, s.size(), f);
    fclose(f);
    LOGI("config persisted (enabled=%d)", (int)g_cfg.enabled);
}

static void ReloadConfigIfChanged() {    static time_t last_mtime = 0;
    struct stat st;
    const char* p = "/sdcard/Android/data/com.bilibili.azurlane/files/alas_config.txt";
    if (stat(p, &st) == 0 && st.st_mtime != last_mtime) {
        last_mtime = st.st_mtime;
        ApplyConfig(ReadConfigFile());
    }
}

// ---------------- il2cpp helpers ----------------
static void* FindClass(const char* image_name, const char* ns, const char* name) {
    size_t n = 0;
    void** assemblies = p_domain_get_assemblies(p_domain_get(), &n);
    if (!assemblies) return nullptr;
    for (size_t i = 0; i < n; i++) {
        void* img = p_assembly_get_image(assemblies[i]);
        if (!img) continue;
        const char* nm = p_image_get_name(img);
        if (nm && strstr(nm, image_name)) {
            void* k = p_class_from_name(img, ns, name);
            if (k) return k;
        }
    }
    return nullptr;
}

// invoke static or instance method; returns boxed result (void*), may be null
static void* Invoke(void* method, void* obj, void** args) {
    if (!method) return nullptr;
    return p_runtime_invoke(method, obj, args, nullptr);
}

static bool MatchText(const std::string& s) {
    for (const auto& t : g_cfg.texts)
        if (!t.empty() && s.find(t) != std::string::npos) return true;
    return false;
}

static std::string Il2CppStringToStd(void* strObj) {
    if (!strObj) return "";
    // Il2CppString layout: object header(0x10) + int32 length + chars
    // length at offset 0x10, utf16 data at 0x14
    int32_t len = *(int32_t*)((char*)strObj + 0x10);
    if (len <= 0 || len > 512) return "";
    // convert utf16 -> utf8
    std::string out;
    uint16_t* chars = (uint16_t*)((char*)strObj + 0x14);
    for (int i = 0; i < len; i++) {
        uint32_t c = chars[i];
        if (c < 0x80) out += (char)c;
        else if (c < 0x800) {
            out += (char)(0xC0 | (c >> 6));
            out += (char)(0x80 | (c & 0x3F));
        } else if (c >= 0xD800 && c < 0xDC00 && i + 1 < len) {
            uint32_t lo = chars[++i];
            c = 0x10000 + ((c - 0xD800) << 10) + (lo - 0xDC00);
            out += (char)(0xF0 | (c >> 18));
            out += (char)(0x80 | ((c >> 12) & 0x3F));
            out += (char)(0x80 | ((c >> 6) & 0x3F));
            out += (char)(0x80 | (c & 0x3F));
        } else {
            out += (char)(0xE0 | (c >> 12));
            out += (char)(0x80 | ((c >> 6) & 0x3F));
            out += (char)(0x80 | (c & 0x3F));
        }
    }
    return out;
}

// ---------------- main loop ----------------
struct ClassCache {
    void* btnCls = nullptr;
    void* txtCls = nullptr;
    void* m_findObjectsOfType = nullptr;   // Object.FindObjectsOfType(Type)
    void* m_get_gameObject = nullptr;      // Component.get_gameObject
    void* m_get_name = nullptr;            // Object.get_name
    void* m_get_transform = nullptr;       // Component.get_transform
    void* m_get_childCount = nullptr;      // Transform.get_childCount
    void* m_getChild = nullptr;            // Transform.GetChild(int)
    void* m_getComponent = nullptr;        // Component.GetComponent(Type)
    void* m_get_text = nullptr;            // Text.get_text
    void* m_get_onClick = nullptr;         // Button.get_onClick
    void* m_unityEventInvoke = nullptr;    // UnityEvent.Invoke
    void* m_get_interactable = nullptr;    // Button.get_interactable (Button.base?) fallback
    void* m_get_enabledBehaviour = nullptr;// Behaviour.get_enabled
    void* m_get_activeInHierarchy = nullptr; // GameObject.get_activeInHierarchy
    bool ok = false;
};

static ClassCache g_cache;

// ZERO-CALL leftover removed: CaptureRuntimeViaClass no longer needed (main-thread mode)

static bool InitClasses() {
    if (g_cache.ok) return true;
    if (!p_domain_get()) return false;

    g_cache.btnCls = FindClass("UnityEngine.UI", "UnityEngine.UI", "Button");
    if (!g_cache.btnCls) {
        // some builds: image name may differ
        g_cache.btnCls = FindClass("UnityEngine", "UnityEngine.UI", "Button");
    }
    g_cache.txtCls = FindClass("UnityEngine.UI", "UnityEngine.UI", "Text");
    if (!g_cache.txtCls) {
        // fallback: TextMeshProUGUI (some builds use TMP)
        g_cache.txtCls = FindClass("Unity.TextMeshPro", "TMPro", "TextMeshProUGUI");
        if (g_cache.txtCls)
            g_cache.m_get_text = p_get_method(g_cache.txtCls, "get_text", 0);
    } else {
        g_cache.m_get_text = p_get_method(g_cache.txtCls, "get_text", 0);
    }
    if (!g_cache.btnCls) return false;

    void* objCls = FindClass("mscorlib", "UnityEngine", "Object");
    void* compCls = FindClass("UnityEngine.CoreModule", "UnityEngine", "Component");
    void* goCls = FindClass("UnityEngine.CoreModule", "UnityEngine", "GameObject");
    void* trCls = FindClass("UnityEngine.CoreModule", "UnityEngine", "Transform");
    void* behaviourCls = FindClass("UnityEngine.CoreModule", "UnityEngine", "Behaviour");
    void* unityEventCls = FindClass("UnityEngine.CoreModule", "UnityEngine.Events", "UnityEvent");

    if (objCls) {
        g_cache.m_findObjectsOfType = p_get_method(objCls, "FindObjectsOfType", 1); // Object.FindObjectsOfType(Type)
    }
    if (compCls) {
        g_cache.m_get_gameObject = p_get_method(compCls, "get_gameObject", 0);
        g_cache.m_get_transform = p_get_method(compCls, "get_transform", 0);
        g_cache.m_getComponent = p_get_method(compCls, "GetComponent", 1);
    }
    if (goCls) {
        g_cache.m_get_name = p_get_method(goCls, "get_name", 0);
        g_cache.m_get_activeInHierarchy = p_get_method(goCls, "get_activeInHierarchy", 0);
    }
    if (trCls) {
        g_cache.m_get_childCount = p_get_method(trCls, "get_childCount", 0);
        g_cache.m_getChild = p_get_method(trCls, "GetChild", 1);
    }
    if (behaviourCls)
        g_cache.m_get_enabledBehaviour = p_get_method(behaviourCls, "get_enabled", 0);
    if (g_cache.txtCls)
        g_cache.m_get_text = p_get_method(g_cache.txtCls, "get_text", 0);
    if (g_cache.btnCls) {
        g_cache.m_get_onClick = p_get_method(g_cache.btnCls, "get_onClick", 0);
        // Button.interactable is a property on Selectable (base class)
        void* selectableCls = FindClass("UnityEngine.UI", "UnityEngine.UI", "Selectable");
        if (selectableCls)
            g_cache.m_get_interactable = p_get_method(selectableCls, "get_interactable", 0);
    }
    if (unityEventCls)
        g_cache.m_unityEventInvoke = p_get_method(unityEventCls, "Invoke", 0);

    g_cache.ok = g_cache.m_findObjectsOfType && g_cache.m_get_onClick && g_cache.m_unityEventInvoke;
    return g_cache.ok;
}

// iterate all loaded Buttons, click matched ones
static bool ScanAndClick() {
    void* btnTypeObj = p_type_get_object(p_class_get_type(g_cache.btnCls));
    if (!btnTypeObj) return false;
    void* args[1] = { btnTypeObj };
    void* arr = Invoke(g_cache.m_findObjectsOfType, nullptr, args);
    if (!arr) return false;
    // Il2CppArray: header 0x20, max_length at 0x18, data at 0x20 (64-bit)
    size_t count = *(size_t*)((char*)arr + 0x18);
    void** items = (void**)((char*)arr + 0x20);
    if (count > 512) count = 512;

    for (size_t i = 0; i < count; i++) {
        void* btn = items[i];
        if (!btn) continue;

        // enabled + interactable + active checks
        if (g_cache.m_get_enabledBehaviour) {
            void* en = Invoke(g_cache.m_get_enabledBehaviour, btn, nullptr);
            if (en && !*(bool*)((char*)en + 0x10)) continue; // boxed bool at obj+0x10
        }
        if (g_cache.m_get_interactable) {
            void* it = Invoke(g_cache.m_get_interactable, btn, nullptr);
            if (it && !*(bool*)((char*)it + 0x10)) continue;
        }

        // find child Text
        std::string text, objName;
        if (g_cache.m_get_gameObject && g_cache.m_get_transform && g_cache.m_getChild && g_cache.m_getComponent) {
            void* go = Invoke(g_cache.m_get_gameObject, btn, nullptr);
            if (go) {
                if (g_cache.m_get_activeInHierarchy) {
                    void* act = Invoke(g_cache.m_get_activeInHierarchy, go, nullptr);
                    if (act && !*(bool*)((char*)act + 0x10)) continue;
                }
                if (g_cache.m_get_name) {
                    void* nm = Invoke(g_cache.m_get_name, go, nullptr);
                    objName = Il2CppStringToStd(nm);
                }
                void* tr = Invoke(g_cache.m_get_transform, btn, nullptr);
                if (tr && g_cache.m_get_childCount) {
                    void* cc = Invoke(g_cache.m_get_childCount, tr, nullptr);
                    int32_t n = cc ? *(int32_t*)((char*)cc + 0x10) : 0;
                    void* txtTypeObj = g_cache.txtCls ? p_type_get_object(p_class_get_type(g_cache.txtCls)) : nullptr;
                    for (int32_t c = 0; c < n && c < 16 && text.empty(); c++) {
                        void* cargs[1] = { &c };
                        void* childTr = Invoke(g_cache.m_getChild, tr, cargs);
                        if (!childTr) continue;
                        void* childGo = g_cache.m_get_gameObject ? Invoke(g_cache.m_get_gameObject, childTr, nullptr) : nullptr;
                        void* childComp = childGo ? childGo : nullptr;
                        if (!childComp) continue;
                        if (txtTypeObj) {
                            void* targs[1] = { txtTypeObj };
                            void* txt = Invoke(g_cache.m_getComponent, childComp, targs);
                            if (txt && g_cache.m_get_text) {
                                void* tv = Invoke(g_cache.m_get_text, txt, nullptr);
                                text = Il2CppStringToStd(tv);
                            }
                        }
                    }
                }
            }
        }

        if (!text.empty() && MatchText(text)) {
            LOGI("ALAS: clicking '%s' (text='%s')", objName.c_str(), text.c_str());
            void* ev = Invoke(g_cache.m_get_onClick, btn, nullptr);
            if (ev) {
                Invoke(g_cache.m_unityEventInvoke, ev, nullptr);
                return true; // one click per scan
            }
        } else if (g_cfg.debug && !text.empty()) {
            // debug mode: log visible button texts to help tuning
            static int dbg_count = 0;
            if (dbg_count < 30) { LOGI("ALAS dbg: btn '%s' text='%s'", objName.c_str(), text.c_str()); dbg_count++; }
        }
    }
    return false;
}

// ---- crash containment for the worker thread ----
static sigjmp_buf g_jmp;
static volatile sig_atomic_t g_in_risky = 0;
static struct sigaction g_old_segv;
static struct sigaction g_old_bus;

static void alas_segv_handler(int sig) {
    if (g_in_risky) { g_in_risky = 0; siglongjmp(g_jmp, 1); }
    // not in a guarded region: chain to whatever handler the game installed
    struct sigaction* old = (sig == SIGSEGV) ? &g_old_segv : &g_old_bus;
    if (old->sa_handler && old->sa_handler != SIG_DFL && old->sa_handler != SIG_IGN) {
        old->sa_handler(sig);
        return;
    }
    signal(sig, SIG_DFL);
    raise(sig);
}

static void InstallAlasSignalHandlers() {
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = alas_segv_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_NODEFER;
    sigaction(SIGSEGV, &sa, &g_old_segv);
    sigaction(SIGBUS, &sa, &g_old_bus);
}
#define RISKY_BEGIN(name) \
    g_in_risky = 1; \
    bool crashed_##name = false; \
    if (sigsetjmp(g_jmp, 1) == 0) {
#define RISKY_END(name) \
    } else { crashed_##name = true; } \
    g_in_risky = 0;
#define RISKY_CRASHED(name) crashed_##name
#define RISKY_LOG_CRASH(name) LOGE("ALAS crash caught in " name ", aborting operation")

// ---- main-thread tick state machine ----
// Called from Java (Boot.tick) on the Android MAIN thread = the same thread
// that ran il2cpp_init, so the protection treats us as a legitimate il2cpp
// thread. Any caught crash permanently disables ALAS (g_broken) - never
// retry, retries poison the runtime and kill the game.
static volatile sig_atomic_t g_broken = 0;
static int g_phase = 0;              // 0=wait il2cpp, 1=grace, 2=active
static int g_grace = 0;

static bool LibInMaps(const char* needle) {
    FILE* f = fopen("/proc/self/maps", "r");
    if (!f) return false;
    char line[512];
    bool found = false;
    while (fgets(line, sizeof(line), f)) {
        if (strstr(line, needle)) { found = true; break; }
    }
    fclose(f);
    return found;
}

static bool ResolveSymbols() {
    RISKY_BEGIN(symres)
    void* h = dlopen("libil2cpp.so", RTLD_NOW | RTLD_LAZY);
    if (h) {
        p_domain_get = (il2cpp_domain_get_t)dlsym(h, "il2cpp_domain_get");
        p_thread_attach = (il2cpp_thread_attach_t)dlsym(h, "il2cpp_thread_attach");
        p_domain_get_assemblies = (il2cpp_domain_get_assemblies_t)dlsym(h, "il2cpp_domain_get_assemblies");
        p_assembly_get_image = (il2cpp_assembly_get_image_t)dlsym(h, "il2cpp_assembly_get_image");
        p_image_get_name = (il2cpp_image_get_name_t)dlsym(h, "il2cpp_image_get_name");
        p_class_from_name = (il2cpp_class_from_name_t)dlsym(h, "il2cpp_class_from_name");
        p_class_get_name = (il2cpp_class_get_name_t)dlsym(h, "il2cpp_class_get_name");
        p_get_method = (il2cpp_class_get_method_from_name_t)dlsym(h, "il2cpp_class_get_method_from_name");
        p_runtime_invoke = (il2cpp_runtime_invoke_t)dlsym(h, "il2cpp_runtime_invoke");
        p_string_new = (il2cpp_string_new_t)dlsym(h, "il2cpp_string_new");
        p_class_get_type = (il2cpp_class_get_type_t)dlsym(h, "il2cpp_class_get_type");
        p_type_get_object = (il2cpp_type_get_object_t)dlsym(h, "il2cpp_type_get_object");
    }
    RISKY_END(symres)
    if (RISKY_CRASHED(symres)) { LOGE("dlopen/dlsym crashed, ALAS disabled"); return false; }
    if (!p_domain_get || !p_runtime_invoke) { LOGE("il2cpp symbols missing, ALAS disabled"); return false; }
    LOGI("ALAS il2cpp symbols resolved");
    return true;
}

extern "C" JNIEXPORT void JNICALL
Java_com_alas_Boot_nativeTick(JNIEnv*, jclass) {
    if (g_broken || !g_running) return;
    static int click_times[64] = {0};
    static int click_idx = 0;

    if (g_phase == 0) {
        // wait for Unity to load libil2cpp AND (metadata mapped or enough ticks)
        static int wait_ticks = 0;
        ++wait_ticks;
        if (!LibInMaps("libil2cpp.so")) return;
        if (!LibInMaps("global-metadata.dat") && wait_ticks < 40) return;
        if (wait_ticks >= 40) LOGW("ALAS: metadata map not seen, proceeding on timeout (%d ticks)", wait_ticks);
        LOGI("ALAS: il2cpp + metadata ready (waited %d ticks), grace period starts", wait_ticks);
        g_phase = 1; g_grace = 0;
        return;
    }
    if (g_phase == 1) {
        // let il2cpp_init finish (it registers assemblies during this window)
        if (++g_grace < 15) return;
        if (!ResolveSymbols()) { g_broken = 1; return; }
        g_phase = 2;
        LOGI("ALAS entering active phase (main thread)");
        // fallthrough to first scan attempt
    }

    // phase 2: active scanning
    if (!g_enabled) { ReloadConfigIfChanged(); return; }
    if (!InitClasses()) { ReloadConfigIfChanged(); return; }
    static bool logged_ready = false;
    if (!logged_ready) {
        LOGI("ALAS ready: btn=%s txt=%s", "resolved", g_cache.txtCls ? "yes" : "no-text-class");
        logged_ready = true;
    }
    // anti popup-storm
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    long now_s = ts.tv_sec;
    int recent = 0;
    for (int i = 0; i < 64; i++)
        if (click_times[i] && now_s - click_times[i] < 10) recent++;
    if (recent >= 12) {
        LOGW("ALAS: click rate limit (%d in 10s), pausing", recent);
        memset(click_times, 0, sizeof(click_times));
        ReloadConfigIfChanged();
        return;
    }
    bool clicked = false;
    RISKY_BEGIN(scan)
    clicked = ScanAndClick();
    RISKY_END(scan)
    if (RISKY_CRASHED(scan)) {
        LOGE("ALAS crash caught in ScanAndClick - permanently disabling (retry would kill game)");
        g_broken = 1;
        return;
    }
    if (clicked) {
        click_times[click_idx] = now_s;
        click_idx = (click_idx + 1) % 64;
    }
    ReloadConfigIfChanged();
}

static void* WorkerMain(void*) {
    (void)WorkerMain; // removed: worker threads are fatal on this protected game
    return nullptr;
}

// ---------------- JNI entry ----------------
extern "C" JNIEXPORT void JNICALL
Java_com_alas_Boot_nativeStart(JNIEnv*, jclass) {
    g_running = true;
    ApplyConfig(ReadConfigFile());
    InstallAlasSignalHandlers();
    LOGI("ALAS native started (main-thread tick mode)");
}

extern "C" JNIEXPORT void JNICALL
Java_com_alas_Boot_nativeStop(JNIEnv*, jclass) {
    g_running = false;
}

extern "C" JNIEXPORT void JNICALL
Java_com_alas_Boot_nativeSetEnabled(JNIEnv*, jclass, jboolean en) {
    g_cfg.enabled = (en != 0);
    g_enabled = (en != 0);
    LOGI("ALAS enabled set to %d", (int)g_cfg.enabled);
}

extern "C" JNIEXPORT void JNICALL
Java_com_alas_Boot_nativePersistEnabled(JNIEnv*, jclass, jboolean en) {
    g_cfg.enabled = (en != 0);
    g_enabled = (en != 0);
    WriteConfigFile();
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_alas_Boot_nativeIsEnabled(JNIEnv*, jclass) {
    return (g_cfg.enabled ? JNI_TRUE : JNI_FALSE);
}

// plain C entry for non-JNI startup fallback
extern "C" __attribute__((visibility("default")))
void alas_start() {
    g_running = true;
    ApplyConfig(ReadConfigFile());
}

// resolve il2cpp exports on load — DEFERRED: must not dlopen libil2cpp before
// Unity initializes it (early dlopen + thread_attach on an uninitialized
// runtime corrupts the stack and crash-loops the game).
// The scan itself is driven by Java main-thread ticks (Boot.tick -> nativeTick).
__attribute__((constructor))
static void alas_on_load() {
    LOGI("ALAS lib loaded (main-thread tick mode)");
    alas_start();
}
