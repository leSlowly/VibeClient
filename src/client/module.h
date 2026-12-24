#pragma once

// ---------------------------------------------------------------------------
// Modules and settings.
//
// Threads:
//   * input thread  (pad hooks)        GUI toggles `enabled`, edits settings
//   * client thread (LocalPlayer tick) onEnable/onDisable/onPreTick/onPostTick
//   * server thread (ServerPlayer tick, host only) onServer*
//   * render thread                     onRender2D/onRender3D
// Enable/disable callbacks always run on the thread that owns the game
// objects, never on the input thread.
// ---------------------------------------------------------------------------

namespace cl {

enum Category {
    CAT_CHAT,
    CAT_COMBAT,
    CAT_MISC,
    CAT_MOVEMENT,
    CAT_PLAYER,
    CAT_RENDER,
    CAT_WORLD,
    CAT_CLIENT,
    CAT_GAMES,
    CAT_SETTINGS,
    CAT_COUNT
};

inline const char* const CATEGORY_NAMES[CAT_COUNT] = {
    "Admin", "Combat", "Miscellaneous", "Movement", "Player", "Render", "World", "Client", "Games", "Settings"};

struct Module;

// ------------------------------------------------------------------ settings

enum SettingKind { SK_BOOL, SK_INT, SK_FLOAT, SK_ENUM, SK_ACTION };

struct Setting {
    const char* name;
    Module*     owner;

    Setting(Module* m, const char* n);
    virtual ~Setting() {}
    virtual void change(int dir) = 0;   // D-Pad left/right
    virtual void press() = 0;           // A
    virtual void reset() = 0;           // Y
    virtual void valueText(char* out, int size) const = 0;
    virtual void save(const char* key) const = 0;
    virtual void load(const char* key) = 0;
    virtual SettingKind kind() const = 0;
};

struct BoolSetting : Setting {
    SettingKind kind() const override { return SK_BOOL; }
    volatile bool value;
    bool          def;
    BoolSetting(Module* m, const char* n, bool d) : Setting(m, n), value(d), def(d) {}
    void change(int) override { value = !value; }
    void press() override { value = !value; }
    void reset() override { value = def; }
    void valueText(char* out, int size) const override { fmt(out, size, "%s", value ? "On" : "Off"); }
    void save(const char* key) const override { WUPSStorageAPI_StoreBool(nullptr, key, value); }
    void load(const char* key) override {
        bool v = def;
        if (WUPSStorageAPI_GetBool(nullptr, key, &v) == WUPS_STORAGE_ERROR_SUCCESS) value = v;
    }
    operator bool() const { return value; }
};

struct IntSetting : Setting {
    SettingKind kind() const override { return SK_INT; }
    volatile int value;
    int          def, min, max, step;
    const char*  unit;
    IntSetting(Module* m, const char* n, int d, int mn, int mx, int st = 1, const char* u = "")
        : Setting(m, n), value(d), def(d), min(mn), max(mx), step(st), unit(u) {}
    void change(int dir) override { value = clampi(value + dir * step, min, max); }
    void press() override { value = (value + step > max) ? min : value + step; }
    void reset() override { value = def; }
    void valueText(char* out, int size) const override { fmt(out, size, "%d%s", value, unit); }
    void save(const char* key) const override { WUPSStorageAPI_StoreInt(nullptr, key, value); }
    void load(const char* key) override {
        int32_t v = def;
        if (WUPSStorageAPI_GetInt(nullptr, key, &v) == WUPS_STORAGE_ERROR_SUCCESS) value = clampi(v, min, max);
    }
    operator int() const { return value; }
};

struct FloatSetting : Setting {
    SettingKind kind() const override { return SK_FLOAT; }
    volatile float value;
    float          def, min, max, step;
    int            decimals;
    FloatSetting(Module* m, const char* n, float d, float mn, float mx, float st, int dec = 1)
        : Setting(m, n), value(d), def(d), min(mn), max(mx), step(st), decimals(dec) {}
    void change(int dir) override {
        float v = value + dir * step;
        // snap to the step grid to avoid 0.30000001
        v     = roundf(v / step) * step;
        value = clampf(v, min, max);
    }
    void press() override { change(1); }
    void reset() override { value = def; }
    void valueText(char* out, int size) const override { fmt(out, size, "%.*f", decimals, (double) value); }
    void save(const char* key) const override { WUPSStorageAPI_StoreFloat(nullptr, key, value); }
    void load(const char* key) override {
        float v = def;
        if (WUPSStorageAPI_GetFloat(nullptr, key, &v) == WUPS_STORAGE_ERROR_SUCCESS) value = clampf(v, min, max);
    }
    operator float() const { return value; }
};

struct EnumSetting : Setting {
    SettingKind kind() const override { return SK_ENUM; }
    volatile int       value;
    int                def;
    const char* const* names;
    int                count;
    EnumSetting(Module* m, const char* n, int d, const char* const* nm, int c)
        : Setting(m, n), value(d), def(d), names(nm), count(c) {}
    void change(int dir) override { value = (value + dir + count) % count; }
    void press() override { change(1); }
    void reset() override { value = def; }
    void valueText(char* out, int size) const override { fmt(out, size, "%s", names[clampi(value, 0, count - 1)]); }
    void save(const char* key) const override { WUPSStorageAPI_StoreInt(nullptr, key, value); }
    void load(const char* key) override {
        int32_t v = def;
        if (WUPSStorageAPI_GetInt(nullptr, key, &v) == WUPS_STORAGE_ERROR_SUCCESS) value = clampi(v, 0, count - 1);
    }
    operator int() const { return value; }
};

// A button in the settings list. The owning module polls `take()` on its
// own thread.
struct ActionSetting : Setting {
    SettingKind kind() const override { return SK_ACTION; }
    volatile bool requested = false;
    ActionSetting(Module* m, const char* n) : Setting(m, n) {}
    void change(int) override {}
    void press() override { requested = true; }
    void reset() override {}
    void valueText(char* out, int size) const override { fmt(out, size, "%s", requested ? "..." : "Run"); }
    void save(const char*) const override {}
    void load(const char*) override {}
    bool take() {
        if (!requested) return false;
        requested = false;
        return true;
    }
};

// ------------------------------------------------------------------- module

constexpr int MAX_SETTINGS = 14;
constexpr int MAX_MODULES  = 160;

struct Module {
    const char* name;
    const char* desc;
    Category    cat;
    bool        hostOnly;       // needs the integrated server (your own world)
    bool        persistEnabled; // restore on/off at startup
    bool        toggleable;     // false: settings-only entry (ClickGUI, Config)

    volatile bool enabled = false;
    bool clientActive     = false;
    bool serverActive     = false;
    bool hidden           = false; // locked baseline fix: never shown in the ClickGUI

    Setting* settings[MAX_SETTINGS];
    int      settingCount = 0;

    Module(const char* n, Category c, const char* d, bool host = false, bool persist = true, bool toggle = true);
    virtual ~Module() {}

    void addSetting(Setting* s) {
        if (settingCount < MAX_SETTINGS) settings[settingCount++] = s;
    }

    void setEnabled(bool on) {
        if (toggleable) enabled = on;
    }
    void toggle() { setEnabled(!enabled); }

    // client thread
    virtual void onEnable(mc::LocalPlayer*) {}
    virtual void onDisable(mc::LocalPlayer*) {}
    virtual void onPreTick(mc::LocalPlayer*) {}   // before the game's LocalPlayer::tick
    virtual void onPostTick(mc::LocalPlayer*) {}  // after it
    // server thread (host only)
    virtual void onServerEnable(mc::ServerPlayer*) {}
    virtual void onServerDisable(mc::ServerPlayer*) {}
    virtual void onServerTick(mc::ServerPlayer*) {}
    // render thread
    virtual void onRender3D(float) {}
    virtual void onRender2D() {}
    // short text next to the name in the HUD list ("Vanilla", "4.0", ...)
    virtual void info(char* out, int size) { out[0] = 0; (void) size; }
};

// ----------------------------------------------------------------- registry

inline Module* g_modules[MAX_MODULES];
inline int     g_moduleCount = 0;

inline Setting::Setting(Module* m, const char* n) : name(n), owner(m) {
    if (m) m->addSetting(this);
}

inline Module::Module(const char* n, Category c, const char* d, bool host, bool persist, bool toggle)
    : name(n), desc(d), cat(c), hostOnly(host), persistEnabled(persist), toggleable(toggle) {
    if (g_moduleCount < MAX_MODULES) g_modules[g_moduleCount++] = this;
}

inline int ciCompare(const char* a, const char* b) {
    while (*a && *b) {
        char ca = (*a >= 'A' && *a <= 'Z') ? *a + 32 : *a;
        char cb = (*b >= 'A' && *b <= 'Z') ? *b + 32 : *b;
        if (ca != cb) return ca - cb;
        a++;
        b++;
    }
    return *a - *b;
}

// Sort by category, then alphabetically (like the screenshot)
inline void sortModules() {
    for (int i = 1; i < g_moduleCount; i++) {
        Module* m = g_modules[i];
        int     j = i - 1;
        while (j >= 0 && (g_modules[j]->cat > m->cat ||
                          (g_modules[j]->cat == m->cat && ciCompare(g_modules[j]->name, m->name) > 0))) {
            g_modules[j + 1] = g_modules[j];
            j--;
        }
        g_modules[j + 1] = m;
    }
}

inline Module* findModule(const char* name) {
    for (int i = 0; i < g_moduleCount; i++)
        if (ciCompare(g_modules[i]->name, name) == 0) return g_modules[i];
    return nullptr;
}

// ------------------------------------------------------------------ config

inline void keyFor(char* out, int size, const Module* m, const Setting* s) {
    if (s) fmt(out, size, "s_%s_%s", m->name, s->name);
    else   fmt(out, size, "m_%s", m->name);
    for (char* p = out; *p; p++)
        if (*p == ' ' || *p == '.' || *p == '-' || *p == ':' || *p == '(' || *p == ')') *p = '_';
}

inline void loadConfig() {
    char key[96];
    for (int i = 0; i < g_moduleCount; i++) {
        Module* m = g_modules[i];
        for (int j = 0; j < m->settingCount; j++) {
            keyFor(key, sizeof(key), m, m->settings[j]);
            m->settings[j]->load(key);
        }
        if (m->toggleable && m->persistEnabled) {
            bool on = m->enabled;
            keyFor(key, sizeof(key), m, nullptr);
            if (WUPSStorageAPI_GetBool(nullptr, key, &on) == WUPS_STORAGE_ERROR_SUCCESS) m->enabled = on;
        }
    }
}

// Baseline fixes that are always on and hidden from the ClickGUI: forced
// enabled, non-toggleable and non-persistent so neither the menu nor the config
// file can turn them off. Call after loadConfig() so it overrides stored state.
inline void applyLockedModules() {
    static const char* const kLocked[] = {
        "NoMobCap",     "WorldChat",  "Uncensor",    "Timestamps", "BetterSigns",
        "HostOnlyKick", "UnlockDLC",  "SeeInvisible", "ItemInfo",  "JoinMidGame",
        "LongNames",    "HostLeave",  "HealthTags",   "ArmorBar",
        // minigame protections: always on, hidden from the menu
        "NoReadyCrash", "NoVoteCrash", "BlockMGCreative", "BlockMGCraft",
        // AntiCrash: keep its protections on, just hide it from the menu
        "AntiCrash",
    };
    for (const char* nm : kLocked) {
        Module* m = findModule(nm);
        if (!m) continue;
        m->enabled        = true;
        m->hidden         = true;
        m->toggleable     = false;
        m->persistEnabled = false;
    }

    // Shelved for release: code kept, but forced OFF, hidden, and non-toggleable
    // so neither the menu nor a stored config can switch them on. Re-enable as
    // after-patches once fixed.
    //   CustomSky   - skybox still crashes on hardware
    //   BreakBedrock- bedrock still won't break on hardware
    static const char* const kShelved[] = {"CustomSky", "BreakBedrock"};
    for (const char* nm : kShelved) {
        Module* m = findModule(nm);
        if (!m) continue;
        m->enabled        = false;
        m->hidden         = true;
        m->toggleable     = false;
        m->persistEnabled = false;
    }
}

inline void saveConfig() {
    char key[96];
    for (int i = 0; i < g_moduleCount; i++) {
        Module* m = g_modules[i];
        for (int j = 0; j < m->settingCount; j++) {
            keyFor(key, sizeof(key), m, m->settings[j]);
            m->settings[j]->save(key);
        }
        if (m->toggleable && m->persistEnabled) {
            keyFor(key, sizeof(key), m, nullptr);
            WUPSStorageAPI_StoreBool(nullptr, key, m->enabled);
        }
    }
    WUPSStorageAPI_SaveStorage(false);
}

inline volatile bool g_saveRequested = false;

} // namespace cl
