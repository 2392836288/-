#include "WhizKid.h"

#include <algorithm>
#include <fstream>
#include <filesystem>
#include <unordered_set>
#include <wincrypt.h>

using json = nlohmann::json;

namespace fs = std::filesystem;

static std::string WhizDeviceToString(WhizDeviceType t) {
    switch (t) {
    case WhizDeviceType::SendInput: return "SendInput";
    case WhizDeviceType::MAKCU: return "MAKCU";
    case WhizDeviceType::Net: return "Net";
    case WhizDeviceType::DhzBox: return "DhzBox";
    default: return "SendInput";
    }
}

static WhizDeviceType WhizDeviceFromString(const std::string& s) {
    if (s == "MAKCU") return WhizDeviceType::MAKCU;
    if (s == "Net") return WhizDeviceType::Net;
    if (s == "DhzBox") return WhizDeviceType::DhzBox;
    // 旧版 CatBox 已移除，配置里若仍为 CatBox 则回退为 SendInput
    if (s == "CatBox") return WhizDeviceType::SendInput;
    return WhizDeviceType::SendInput;
}

static void loadIntVectorFromJson(const nlohmann::json& j, const char* key, std::vector<int>& out) {
    out.clear();
    if (!j.contains(key) || !j[key].is_array()) return;
    for (const auto& it : j[key]) {
        try {
            out.push_back(it.get<int>());
        } catch (...) {}
    }
}

static void saveIntVectorToJson(nlohmann::json& j, const char* key, const std::vector<int>& v) {
    j[key] = nlohmann::json::array();
    for (int x : v) j[key].push_back(x);
}

static std::string dpapiProtectToBase64(const std::string& plain) {
    if (plain.empty()) return std::string();
    DATA_BLOB in{};
    DATA_BLOB out{};
    in.pbData = reinterpret_cast<BYTE*>(const_cast<char*>(plain.data()));
    in.cbData = static_cast<DWORD>(plain.size());
    if (!CryptProtectData(&in, L"WhizKidLicense", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) {
        return std::string();
    }
    DWORD b64Len = 0;
    if (!CryptBinaryToStringA(out.pbData, out.cbData, CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, nullptr, &b64Len) || b64Len == 0) {
        LocalFree(out.pbData);
        return std::string();
    }
    std::string b64(static_cast<size_t>(b64Len), '\0');
    if (!CryptBinaryToStringA(out.pbData, out.cbData, CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, b64.data(), &b64Len)) {
        LocalFree(out.pbData);
        return std::string();
    }
    LocalFree(out.pbData);
    if (!b64.empty() && b64.back() == '\0') b64.pop_back();
    return b64;
}

static std::string dpapiUnprotectFromBase64(const std::string& b64) {
    if (b64.empty()) return std::string();
    DWORD binLen = 0;
    if (!CryptStringToBinaryA(b64.c_str(), static_cast<DWORD>(b64.size()), CRYPT_STRING_BASE64, nullptr, &binLen, nullptr, nullptr) || binLen == 0) {
        return std::string();
    }
    std::vector<BYTE> enc(static_cast<size_t>(binLen));
    if (!CryptStringToBinaryA(b64.c_str(), static_cast<DWORD>(b64.size()), CRYPT_STRING_BASE64, enc.data(), &binLen, nullptr, nullptr)) {
        return std::string();
    }
    DATA_BLOB in{};
    DATA_BLOB out{};
    in.pbData = enc.data();
    in.cbData = binLen;
    if (!CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) {
        return std::string();
    }
    std::string plain(reinterpret_cast<char*>(out.pbData), reinterpret_cast<char*>(out.pbData) + out.cbData);
    LocalFree(out.pbData);
    return plain;
}

static size_t plbTripletCountCfg(const std::vector<int>& x, const std::vector<int>& y, const std::vector<int>& ms) {
    return std::min({ x.size(), y.size(), ms.size() });
}

static json plbRecoilToStandaloneJson(const WhizPlbRecoilConfig& r) {
    json j;
    j["enabled"] = r.enabled;
    saveIntVectorToJson(j, "recoilX", r.recoilX);
    saveIntVectorToJson(j, "recoilY", r.recoilY);
    saveIntVectorToJson(j, "recoilMs", r.recoilMs);
    return j;
}

/// 从独立武器 JSON 或 noDetect/detected 格式合并为单套曲线
static void applyPlbRecoilFromJson(const json& j, WhizPlbRecoilConfig& r) {
    const json* whiz = &j;
    if (j.is_object() && j.contains("plbRecoil") && j["plbRecoil"].is_object()) whiz = &j["plbRecoil"];
    const json& o = *whiz;
    if (o.is_object() && o.contains("recoilX") && o["recoilX"].is_array()) {
        r.enabled = o.value("enabled", r.enabled);
        loadIntVectorFromJson(o, "recoilX", r.recoilX);
        loadIntVectorFromJson(o, "recoilY", r.recoilY);
        loadIntVectorFromJson(o, "recoilMs", r.recoilMs);
        if (plbTripletCountCfg(r.recoilX, r.recoilY, r.recoilMs) == 0) {
            std::vector<int> xd, yd, md;
            loadIntVectorFromJson(o, "recoilXDetected", xd);
            loadIntVectorFromJson(o, "recoilYDetected", yd);
            loadIntVectorFromJson(o, "recoilMsDetected", md);
            if (plbTripletCountCfg(xd, yd, md) > 0) {
                r.recoilX = std::move(xd);
                r.recoilY = std::move(yd);
                r.recoilMs = std::move(md);
            }
        }
        return;
    }
    if (j.is_array()) {
        r.recoilX.clear();
        r.recoilY.clear();
        r.recoilMs.clear();
        for (const auto& el : j) {
            r.recoilX.push_back(el.value("x", 0));
            r.recoilY.push_back(el.value("y", 0));
            r.recoilMs.push_back(el.value("delay", 0));
        }
        return;
    }
    if (o.is_object() && (o.contains("noDetect") || o.contains("detected"))) {
        r.recoilX.clear();
        r.recoilY.clear();
        r.recoilMs.clear();
        if (o.contains("noDetect") && o["noDetect"].is_array()) {
            for (const auto& el : o["noDetect"]) {
                r.recoilX.push_back(el.value("x", 0));
                r.recoilY.push_back(el.value("y", 0));
                r.recoilMs.push_back(el.value("delay", 0));
            }
        }
        if (plbTripletCountCfg(r.recoilX, r.recoilY, r.recoilMs) == 0 && o.contains("detected") && o["detected"].is_array()) {
            for (const auto& el : o["detected"]) {
                r.recoilX.push_back(el.value("x", 0));
                r.recoilY.push_back(el.value("y", 0));
                r.recoilMs.push_back(el.value("delay", 0));
            }
        }
        if (o.contains("enabled")) {
            try {
                r.enabled = o["enabled"].get<bool>();
            } catch (...) {}
        }
    }
}

static std::unordered_map<int, WhizClassConfig> loadExternalClassTemplate(const std::string& pluginDir) {
    auto tryLoad = [](const std::string& p) -> std::unordered_map<int, WhizClassConfig> {
        std::unordered_map<int, WhizClassConfig> out;
        try {
            if (!fs::exists(p)) return out;
            std::ifstream in(p, std::ios::binary);
            if (!in.is_open()) return out;
            json j; in >> j;
            if (!j.is_array()) return out;
            for (const auto& it : j) {
                WhizClassConfig cc;
                cc.classId = it.value("classId", 0);
                cc.className = it.value("className", std::string("class"));
                cc.enabled = it.value("enabled", true);
                cc.priority = it.value("priority", 0);
                cc.enableForButton1 = it.value("enableForButton1", true);
                cc.enableForButton2 = it.value("enableForButton2", true);
                cc.enableForButton3 = it.value("enableForButton3", true);
                cc.enableForButton4 = it.value("enableForButton4", true);
                cc.enableForButton5 = it.value("enableForButton5", true);
                out[cc.classId] = cc;
            }
        } catch (...) {}
        return out;
    };

    // 优先尝试 Plugins 配置文件（DeviceControlPlugin 的 AimConfig JSON 结构）
    try {
        const fs::path pluginCfgDir = fs::path(pluginDir) / ".." / "Plugins" / "DeviceControlPlugin" / "config";
        if (fs::exists(pluginCfgDir) && fs::is_directory(pluginCfgDir)) {
            for (const auto& it : fs::directory_iterator(pluginCfgDir)) {
                if (!it.is_regular_file() || it.path().extension() != ".json") continue;
                std::ifstream in(it.path(), std::ios::binary);
                if (!in.is_open()) continue;
                json root; in >> root;
                if (!root.contains("ModelClassConfigs") || !root["ModelClassConfigs"].is_object()) continue;
                for (auto modelIt = root["ModelClassConfigs"].begin(); modelIt != root["ModelClassConfigs"].end(); ++modelIt) {
                    if (!modelIt.value().is_object()) continue;
                    std::unordered_map<int, WhizClassConfig> out;
                    for (auto classIt = modelIt.value().begin(); classIt != modelIt.value().end(); ++classIt) {
                        if (!classIt.value().is_object()) continue;
                        const auto& v = classIt.value();
                        WhizClassConfig cc;
                        cc.classId = v.value("ClassId", 0);
                        cc.className = v.value("ClassName", std::string("class"));
                        cc.enabled = v.value("Enabled", true);
                        cc.priority = v.value("Priority", 0);
                        cc.enableForButton1 = v.value("EnableForButton1", true);
                        cc.enableForButton2 = v.value("EnableForButton2", true);
                        cc.enableForButton3 = v.value("EnableForButton3", true);
                        cc.enableForButton4 = v.value("EnableForButton4", true);
                        cc.enableForButton5 = v.value("EnableForButton5", true);
                        out[cc.classId] = cc;
                    }
                    if (!out.empty()) return out;
                }
            }
        }
    } catch (...) {}

    // 其次尝试 Plugins 根目录的简单模板
    auto fromPlugins = tryLoad(pluginDir + "\\..\\Plugins\\AimbotLib\\class_config.json");
    if (!fromPlugins.empty()) return fromPlugins;

    // 最后回退 include 里的直接模板
    auto fromInclude = tryLoad(pluginDir + "\\..\\include\\class_config.json");
    if (!fromInclude.empty()) return fromInclude;
    return {};
}

static int NormalizeAimKey(int v) {
    // 新格式：0..6（无/左/右/中/侧1/侧2/Shift）
    if (v >= 0 && v <= 6) return v;
    // 兼容旧 VK 配置
    if (v == VK_LBUTTON) return 1;
    if (v == VK_RBUTTON) return 2;
    if (v == VK_MBUTTON) return 3;
    if (v == VK_XBUTTON1) return 4;
    if (v == VK_XBUTTON2) return 5;
    if (v == VK_SHIFT) return 6;
    return 2;
}

static void loadComplexAxisConfigJson(const nlohmann::json* jo, WhizComplexPidAxisConfig& o, const WhizComplexPidAxisConfig& fallback) {
    if (!jo || !jo->is_object()) {
        o = fallback;
        return;
    }
    const auto& j = *jo;
    o.kpMin = j.value("kpMin", fallback.kpMin);
    o.kpMax = j.value("kpMax", fallback.kpMax);
    o.ki = j.value("ki", fallback.ki);
    o.kd = j.value("kd", fallback.kd);
    o.iMax = j.value("iMax", fallback.iMax);
    o.curveP = j.value("curveP", fallback.curveP);
    o.dynamicTimeMs = j.value("dynamicTimeMs", fallback.dynamicTimeMs);
    o.timeDynamic = j.value("timeDynamic", fallback.timeDynamic);
    if (o.kpMax < o.kpMin) o.kpMax = o.kpMin;
}

static void saveComplexAxisConfigJson(nlohmann::json& j, const WhizComplexPidAxisConfig& c) {
    j["kpMin"] = c.kpMin;
    j["kpMax"] = c.kpMax;
    j["ki"] = c.ki;
    j["kd"] = c.kd;
    j["iMax"] = c.iMax;
    j["curveP"] = c.curveP;
    j["dynamicTimeMs"] = c.dynamicTimeMs;
    j["timeDynamic"] = c.timeDynamic;
}

static void ensureButtonParams(WhizConfig& c) {
    for (int id : {1, 2, 3, 4, 5, 6}) {
        if (c.buttonParams.find(id) == c.buttonParams.end()) {
            WhizButtonAimParams p;
            p.pidEnabled = c.pidEnabled; p.pidAlgorithm = c.pidAlgorithm; p.pX = c.pX; p.iX = c.iX; p.dX = c.dX;
            p.pY = c.pY; p.iY = c.iY; p.dY = c.dY; p.adaptiveStrength = c.adaptiveStrength; p.velocityGain = c.velocityGain;
            p.dynamicThresholdPid = c.dynamicThresholdPid;
            p.diffPredictPid = c.diffPredictPid;
            p.openSourcePid = c.openSourcePid;
            p.maxPixels = c.maxPixels; p.aimRangePercent = c.aimRangePercent;
            p.dynamicRangeEnabled = c.dynamicRangeEnabled;
            p.dynamicRangeMaxXPercent = c.dynamicRangeMaxXPercent;
            p.dynamicRangeMaxYPercent = c.dynamicRangeMaxYPercent;
            p.dynamicRangeMinXPercent = c.dynamicRangeMinXPercent;
            p.dynamicRangeMinYPercent = c.dynamicRangeMinYPercent;
            p.dynamicRangeRecoverDelayMs = c.dynamicRangeRecoverDelayMs;
            p.targetStickiness = c.targetStickiness;
            p.targetSwitchCooldownMs = c.plbTrack.targetSwitchCooldownMs;
            p.targetSwitchLeadPercent = c.plbTrack.targetSwitchLeadPercent;
            p.preferNearestCrosshair = c.plbTrack.preferNearestCrosshair;
            p.maxMissFrames = c.plbTrack.maxMissFrames;
            p.keepLockedMiss = c.plbTrack.keepLockedMiss;
            p.minIou = c.plbTrack.minIou;
            p.maxNormDist = c.plbTrack.maxNormDist;
            p.trackBackend = c.plbTrack.trackBackend;
            p.refGenerate = c.plbTrack.refGenerate;
            p.refTerminate = c.plbTrack.refTerminate;
            p.refVxNoise = c.plbTrack.refVxNoise;
            p.refVyNoise = c.plbTrack.refVyNoise;
            p.refWNoise = c.plbTrack.refWNoise;
            p.refHNoise = c.plbTrack.refHNoise;
            p.refRStd = c.plbTrack.refRStd;
            p.lockOnEnabled = c.lockOnEnabled; p.lockOnDistance = c.lockOnDistance; p.lockOnMultiplier = c.lockOnMultiplier;
            p.debounceEnabled = c.debounceEnabled; p.debounceSize = c.debounceSize; p.subPixelEnabled = c.subPixelEnabled; p.trackEnabled = c.plbTrack.enabled;
            p.complexPid = c.complexPid;
            p.kalman = c.kalman;
            p.delayComp = c.delayComp;
            p.pipeline = c.pipeline;
            p.deadzone = c.deadzone;
            p.humanize = c.humanize;
            c.buttonParams[id] = p;
        }
        if (c.triggerByButton.find(id) == c.triggerByButton.end()) {
            c.triggerByButton[id] = c.trigger;
        }
        if (c.recoilByButton.find(id) == c.recoilByButton.end()) {
            WhizRecoilParams rp;
            rp.plbRecoil = c.plbRecoil;
            rp.ballisticRecoilUseFile = c.ballisticRecoilUseFile;
            rp.plbRecoilWeaponFile = c.plbRecoilWeaponFile;
            rp.simpleRecoilTotalPx = c.simpleRecoilTotalPx;
            rp.simpleRecoilStartDelayMs = c.simpleRecoilStartDelayMs;
            rp.simpleRecoilStepPx = c.simpleRecoilStepPx;
            rp.simpleRecoilOnlyWhenLocked = c.simpleRecoilOnlyWhenLocked;
            rp.blockYWhileFiring = c.blockYWhileFiring;
            rp.blockYDelayMs = c.blockYDelayMs;
            rp.aimXOffsetPx = c.aimXOffsetPx;
            c.recoilByButton[id] = rp;
        }
        if (c.macroByButton.find(id) == c.macroByButton.end()) {
            c.macroByButton[id] = c.macro;
        }
    }
}

static void syncGlobalRecoilFromButton(WhizConfig& c, int buttonId) {
    auto it = c.recoilByButton.find(buttonId);
    if (it == c.recoilByButton.end()) return;
    const auto& r = it->second;
    c.plbRecoil = r.plbRecoil;
    c.ballisticRecoilUseFile = r.ballisticRecoilUseFile;
    c.plbRecoilWeaponFile = r.plbRecoilWeaponFile;
    c.simpleRecoilTotalPx = r.simpleRecoilTotalPx;
    c.simpleRecoilStartDelayMs = r.simpleRecoilStartDelayMs;
    c.simpleRecoilStepPx = r.simpleRecoilStepPx;
    c.simpleRecoilOnlyWhenLocked = r.simpleRecoilOnlyWhenLocked;
    c.blockYWhileFiring = r.blockYWhileFiring;
    c.blockYDelayMs = r.blockYDelayMs;
    c.aimXOffsetPx = r.aimXOffsetPx;
}

WhizConfig WhizKidPlugin::defaultConfig() {
    WhizConfig cfg;
    cfg.modelClassConfigs["default"] = {};
    cfg.currentModelName = "default";
    ensureButtonParams(cfg);
    // MAKCU 示例默认（与 WhizConfig 成员初值一致）；实际设备请在设备页改为自己的 COM/波特。
    cfg.serialPort.clear();
    cfg.baudRate = 115200;
    cfg.makcuUpgrade4MBaud = false;
    cfg.crosshairFinder.segments.push_back({
        "默认色段", true,
        0.0f, 360.0f,
        0.0f, 255.0f,
        0.0f, 255.0f
    });
    return cfg;
}

void WhizKidPlugin::refreshConfigList() {
    m_configNames.clear();
    try {
        fs::create_directories(m_configDir);
        std::unordered_set<std::string> seen;
        for (const auto& entry : fs::directory_iterator(m_configDir)) {
            if (!entry.is_regular_file()) continue;
            const auto p = entry.path();
            if (p.extension() == ".ini") {
                const std::string stem = p.stem().string();
                seen.insert(stem);
                m_configNames.push_back(stem);
            }
        }
        for (const auto& entry : fs::directory_iterator(m_configDir)) {
            if (!entry.is_regular_file()) continue;
            const auto p = entry.path();
            if (p.extension() == ".json") {
                const std::string stem = p.stem().string();
                if (seen.find(stem) == seen.end()) {
                    seen.insert(stem);
                    m_configNames.push_back(stem);
                }
            }
        }
        std::sort(m_configNames.begin(), m_configNames.end());
    } catch (...) {
    }
    if (m_configNames.empty()) m_configNames.push_back("main");
}

void WhizKidPlugin::loadConfig() {
    bool rewriteLegacyConfig = false;
    bool migratedFromDefaultProfile = false;
    try {
        fs::create_directories(m_configDir);
        std::string pathToRead = m_configPath;
        if (!fs::exists(pathToRead)) {
            // 默认配置名从 default 切换到 main 后，做一次无感迁移：
            // 当 main 不存在但 default 存在时，先读取 default，再保存为 main。
            const fs::path curPath(pathToRead);
            if (curPath.filename() == "main.ini") {
                const std::string oldIni = (curPath.parent_path() / "default.ini").string();
                const std::string oldJson = (curPath.parent_path() / "default.json").string();
                if (fs::exists(oldIni)) {
                    pathToRead = oldIni;
                    migratedFromDefaultProfile = true;
                } else if (fs::exists(oldJson)) {
                    pathToRead = oldJson;
                    migratedFromDefaultProfile = true;
                }
            }
        }
        if (!fs::exists(pathToRead)) {
            const std::string legacyJson =
                m_configDir + "\\" + fs::path(m_configPath).stem().string() + ".json";
            if (fs::exists(legacyJson)) pathToRead = legacyJson;
        }
        if (!fs::exists(pathToRead)) {
            std::lock_guard<std::mutex> lk(m_cfgMutex);
            m_cfg = defaultConfig();
            return;
        }
        std::ifstream in(pathToRead, std::ios::binary);
        if (!in.is_open()) return;
        json j;
        in >> j;
        const int configVersion = j.value("configVersion", 1);
        rewriteLegacyConfig = configVersion < 2 || j.contains("dynamicScope") || j.contains("hotkeyGroups") || j.contains("activeHotkeyGroup");
        if (j.contains("modelClassConfigs") && j["modelClassConfigs"].is_object()) {
            for (auto modelIt = j["modelClassConfigs"].begin(); modelIt != j["modelClassConfigs"].end(); ++modelIt) {
                if (!modelIt.value().is_object()) continue;
                for (auto classIt = modelIt.value().begin(); classIt != modelIt.value().end(); ++classIt) {
                    if (!classIt.value().is_object()) continue;
                    const auto& v = classIt.value();
                    if (v.contains("useButtonLocations") || v.contains("buttonLocations")) {
                        rewriteLegacyConfig = true;
                        break;
                    }
                }
                if (rewriteLegacyConfig) break;
            }
        }
        if (!rewriteLegacyConfig && j.contains("buttonParams") && j["buttonParams"].is_object()) {
            for (auto it = j["buttonParams"].begin(); it != j["buttonParams"].end(); ++it) {
                if (it.value().is_object() && it.value().contains("dynamicScope")) {
                    rewriteLegacyConfig = true;
                    break;
                }
            }
        }

        WhizConfig def = defaultConfig();
        WhizConfig c = def;
        c.aimEnabled = j.value("aimEnabled", c.aimEnabled);
        c.manualModeEnabled = j.value("manualModeEnabled", c.manualModeEnabled);
        c.manualContinuousAim = j.value("manualContinuousAim", c.manualContinuousAim);
        c.manualContinuousTrigger = j.value("manualContinuousTrigger", c.manualContinuousTrigger);
        c.manualRecoil = j.value("manualRecoil", c.manualRecoil);
        c.manualRequireCrosshairHit = j.value("manualRequireCrosshairHit", c.manualRequireCrosshairHit);
        c.aimButton = NormalizeAimKey(j.value("aimButton", j.value("aimKey", c.aimButton)));
        c.aimButton2 = NormalizeAimKey(j.value("aimButton2", c.aimButton2));
        c.aimButton3 = NormalizeAimKey(j.value("aimButton3", c.aimButton3));
        c.aimButton4 = NormalizeAimKey(j.value("aimButton4", c.aimButton4));
        c.aimButton5 = NormalizeAimKey(j.value("aimButton5", c.aimButton5));
        c.aimMultiKeyPriorityMode = j.value("aimMultiKeyPriorityMode", c.aimMultiKeyPriorityMode);
        c.useUnifiedParams = j.value("useUnifiedParams", c.useUnifiedParams);
        c.showFov = j.value("showFov", c.showFov);
        c.showCrosshairScanRange = j.value("showCrosshairScanRange", c.showCrosshairScanRange);
        c.showCrosshairHitMarker = j.value("showCrosshairHitMarker", c.showCrosshairHitMarker);
        c.aimRangePercent = j.value("aimRangePercent", j.value("effectiveRangePercent", c.aimRangePercent));
        c.dynamicRangeEnabled = j.value("dynamicRangeEnabled", c.dynamicRangeEnabled);
        c.dynamicRangeMaxXPercent = j.value("dynamicRangeMaxXPercent", c.dynamicRangeMaxXPercent);
        c.dynamicRangeMaxYPercent = j.value("dynamicRangeMaxYPercent", c.dynamicRangeMaxYPercent);
        c.dynamicRangeMinXPercent = j.value("dynamicRangeMinXPercent", c.dynamicRangeMinXPercent);
        c.dynamicRangeMinYPercent = j.value("dynamicRangeMinYPercent", c.dynamicRangeMinYPercent);
        c.dynamicRangeRecoverDelayMs = j.value("dynamicRangeRecoverDelayMs", c.dynamicRangeRecoverDelayMs);
        c.aimDelayMs = j.value("aimDelayMs", c.aimDelayMs);
        c.dynamicDelayEnabled = j.value("dynamicDelayEnabled", c.dynamicDelayEnabled);
        c.pidEnabled = j.value("pidEnabled", c.pidEnabled);
        c.pidAlgorithm = j.value("pidAlgorithm", c.pidAlgorithm);
        c.pidAlgorithm = std::clamp(c.pidAlgorithm, 0, 6);
        c.pX = j.value("pX", c.pX); c.iX = j.value("iX", c.iX); c.dX = j.value("dX", c.dX);
        c.pY = j.value("pY", c.pY); c.iY = j.value("iY", c.iY); c.dY = j.value("dY", c.dY);
        c.adaptiveStrength = j.value("adaptiveStrength", c.adaptiveStrength);
        c.velocityGain = j.value("velocityGain", c.velocityGain);

        c.dynamicThresholdPid.autoParams = j.value("dynamicThresholdAutoParams", c.dynamicThresholdPid.autoParams);
        c.dynamicThresholdPid.xyIndependent = j.value("dynamicThresholdXyIndependent", c.dynamicThresholdPid.xyIndependent);
        c.dynamicThresholdPid.kp = j.value("dynamicThresholdKp", c.dynamicThresholdPid.kp);
        c.dynamicThresholdPid.ki = j.value("dynamicThresholdKi", c.dynamicThresholdPid.ki);
        c.dynamicThresholdPid.kd = j.value("dynamicThresholdKd", c.dynamicThresholdPid.kd);
        c.dynamicThresholdPid.smooth = j.value("dynamicThresholdSmooth", c.dynamicThresholdPid.smooth);
        c.dynamicThresholdPid.speedScale = j.value("dynamicThresholdSpeedScale", c.dynamicThresholdPid.speedScale);
        c.dynamicThresholdPid.hitThreshold = j.value("dynamicThresholdHitThreshold", c.dynamicThresholdPid.hitThreshold);
        c.dynamicThresholdPid.minFactor = j.value("dynamicThresholdMinFactor", c.dynamicThresholdPid.minFactor);
        c.dynamicThresholdPid.maxFactor = j.value("dynamicThresholdMaxFactor", c.dynamicThresholdPid.maxFactor);
        c.dynamicThresholdPid.transitionSharpness = j.value("dynamicThresholdTransitionSharpness", c.dynamicThresholdPid.transitionSharpness);
        c.dynamicThresholdPid.transitionMidpoint = j.value("dynamicThresholdTransitionMidpoint", c.dynamicThresholdPid.transitionMidpoint);
        c.dynamicThresholdPid.minStableFrames = j.value("dynamicThresholdMinStableFrames", c.dynamicThresholdPid.minStableFrames);
        c.dynamicThresholdPid.errorTolerance = j.value("dynamicThresholdErrorTolerance", c.dynamicThresholdPid.errorTolerance);
        c.dynamicThresholdPid.xKp = j.value("dynamicThresholdXKp", c.dynamicThresholdPid.xKp);
        c.dynamicThresholdPid.xKi = j.value("dynamicThresholdXKi", c.dynamicThresholdPid.xKi);
        c.dynamicThresholdPid.xKd = j.value("dynamicThresholdXKd", c.dynamicThresholdPid.xKd);
        c.dynamicThresholdPid.xSpeedScale = j.value("dynamicThresholdXSpeedScale", c.dynamicThresholdPid.xSpeedScale);
        c.dynamicThresholdPid.xHitThreshold = j.value("dynamicThresholdXHitThreshold", c.dynamicThresholdPid.xHitThreshold);
        c.dynamicThresholdPid.xMinFactor = j.value("dynamicThresholdXMinFactor", c.dynamicThresholdPid.xMinFactor);
        c.dynamicThresholdPid.xMaxFactor = j.value("dynamicThresholdXMaxFactor", c.dynamicThresholdPid.xMaxFactor);
        c.dynamicThresholdPid.xTransitionSharpness = j.value("dynamicThresholdXTransitionSharpness", c.dynamicThresholdPid.xTransitionSharpness);
        c.dynamicThresholdPid.xTransitionMidpoint = j.value("dynamicThresholdXTransitionMidpoint", c.dynamicThresholdPid.xTransitionMidpoint);
        c.dynamicThresholdPid.xMinStableFrames = j.value("dynamicThresholdXMinStableFrames", c.dynamicThresholdPid.xMinStableFrames);
        c.dynamicThresholdPid.xErrorTolerance = j.value("dynamicThresholdXErrorTolerance", c.dynamicThresholdPid.xErrorTolerance);
        c.dynamicThresholdPid.yKp = j.value("dynamicThresholdYKp", c.dynamicThresholdPid.yKp);
        c.dynamicThresholdPid.yKi = j.value("dynamicThresholdYKi", c.dynamicThresholdPid.yKi);
        c.dynamicThresholdPid.yKd = j.value("dynamicThresholdYKd", c.dynamicThresholdPid.yKd);
        c.dynamicThresholdPid.ySpeedScale = j.value("dynamicThresholdYSpeedScale", c.dynamicThresholdPid.ySpeedScale);
        c.dynamicThresholdPid.yHitThreshold = j.value("dynamicThresholdYHitThreshold", c.dynamicThresholdPid.yHitThreshold);
        c.dynamicThresholdPid.yMinFactor = j.value("dynamicThresholdYMinFactor", c.dynamicThresholdPid.yMinFactor);
        c.dynamicThresholdPid.yMaxFactor = j.value("dynamicThresholdYMaxFactor", c.dynamicThresholdPid.yMaxFactor);
        c.dynamicThresholdPid.yTransitionSharpness = j.value("dynamicThresholdYTransitionSharpness", c.dynamicThresholdPid.yTransitionSharpness);
        c.dynamicThresholdPid.yTransitionMidpoint = j.value("dynamicThresholdYTransitionMidpoint", c.dynamicThresholdPid.yTransitionMidpoint);
        c.dynamicThresholdPid.yMinStableFrames = j.value("dynamicThresholdYMinStableFrames", c.dynamicThresholdPid.yMinStableFrames);
        c.dynamicThresholdPid.yErrorTolerance = j.value("dynamicThresholdYErrorTolerance", c.dynamicThresholdPid.yErrorTolerance);

        c.diffPredictPid.autoParams = j.value("diffPredictAutoParams", c.diffPredictPid.autoParams);
        c.diffPredictPid.kp = j.value("diffPredictKp", c.diffPredictPid.kp);
        c.diffPredictPid.ki = j.value("diffPredictKi", c.diffPredictPid.ki);
        c.diffPredictPid.kd = j.value("diffPredictKd", c.diffPredictPid.kd);
        c.diffPredictPid.predWeightX = j.value("diffPredictWeightX", c.diffPredictPid.predWeightX);
        c.diffPredictPid.predWeightY = j.value("diffPredictWeightY", c.diffPredictPid.predWeightY);
        c.diffPredictPid.initScale = j.value("diffPredictInitScale", c.diffPredictPid.initScale);
        c.diffPredictPid.rampTime = j.value("diffPredictRampTime", c.diffPredictPid.rampTime);
        c.diffPredictPid.outputMax = j.value("diffPredictOutputMax", c.diffPredictPid.outputMax);
        c.diffPredictPid.iMax = j.value("diffPredictIMax", c.diffPredictPid.iMax);
        c.diffPredictPid.dMax = j.value("diffPredictDMax", c.diffPredictPid.dMax);
        c.diffPredictPid.alphaVel = j.value("diffPredictAlphaVel", c.diffPredictPid.alphaVel);
        c.diffPredictPid.alphaAcc = j.value("diffPredictAlphaAcc", c.diffPredictPid.alphaAcc);
        c.diffPredictPid.maxVel = j.value("diffPredictMaxVel", c.diffPredictPid.maxVel);
        c.diffPredictPid.maxAcc = j.value("diffPredictMaxAcc", c.diffPredictPid.maxAcc);

        // 锁死PID（V2PID锁死模式复刻）
        c.lockPid.syncXY = j.value("lockPidSyncXY", c.lockPid.syncXY);
        c.lockPid.axisX.kp = j.value("lockPidXKp", c.lockPid.axisX.kp);
        c.lockPid.axisX.ki = j.value("lockPidXKi", c.lockPid.axisX.ki);
        c.lockPid.axisX.kd = j.value("lockPidXKd", c.lockPid.axisX.kd);
        c.lockPid.axisX.predict = j.value("lockPidXPredict", c.lockPid.axisX.predict);
        c.lockPid.axisX.rate = j.value("lockPidXRate", c.lockPid.axisX.rate);
        c.lockPid.axisY.kp = j.value("lockPidYKp", c.lockPid.axisY.kp);
        c.lockPid.axisY.ki = j.value("lockPidYKi", c.lockPid.axisY.ki);
        c.lockPid.axisY.kd = j.value("lockPidYKd", c.lockPid.axisY.kd);
        c.lockPid.axisY.predict = j.value("lockPidYPredict", c.lockPid.axisY.predict);
        c.lockPid.axisY.rate = j.value("lockPidYRate", c.lockPid.axisY.rate);

        c.lockPid.baseX.kpLimit = j.value("lockPidXKpLimit", c.lockPid.baseX.kpLimit);
        c.lockPid.baseX.kiLimit = j.value("lockPidXKiLimit", c.lockPid.baseX.kiLimit);
        c.lockPid.baseX.kdLimit = j.value("lockPidXKdLimit", c.lockPid.baseX.kdLimit);
        c.lockPid.baseX.limit = j.value("lockPidXLimit", c.lockPid.baseX.limit);
        c.lockPid.baseX.kiRate = j.value("lockPidXKiRate", c.lockPid.baseX.kiRate);
        c.lockPid.baseX.kiDeadband = j.value("lockPidXKiDeadband", c.lockPid.baseX.kiDeadband);

        c.lockPid.baseY.kpLimit = j.value("lockPidYKpLimit", c.lockPid.baseY.kpLimit);
        c.lockPid.baseY.kiLimit = j.value("lockPidYKiLimit", c.lockPid.baseY.kiLimit);
        c.lockPid.baseY.kdLimit = j.value("lockPidYKdLimit", c.lockPid.baseY.kdLimit);
        c.lockPid.baseY.limit = j.value("lockPidYLimit", c.lockPid.baseY.limit);
        c.lockPid.baseY.kiRate = j.value("lockPidYKiRate", c.lockPid.baseY.kiRate);
        c.lockPid.baseY.kiDeadband = j.value("lockPidYKiDeadband", c.lockPid.baseY.kiDeadband);

        // Axiom 控制器（默认关闭）
        c.axiomPid.enabled = j.value("axiomPidEnabled", c.axiomPid.enabled);
        c.axiomPid.kpX = j.value("axiomPidKpX", c.axiomPid.kpX);
        c.axiomPid.kiX = j.value("axiomPidKiX", c.axiomPid.kiX);
        c.axiomPid.kdX = j.value("axiomPidKdX", c.axiomPid.kdX);
        c.axiomPid.kpY = j.value("axiomPidKpY", c.axiomPid.kpY);
        c.axiomPid.kiY = j.value("axiomPidKiY", c.axiomPid.kiY);
        c.axiomPid.kdY = j.value("axiomPidKdY", c.axiomPid.kdY);
        c.axiomPid.integralClampX = j.value("axiomPidIntegralClampX", c.axiomPid.integralClampX);
        c.axiomPid.integralClampY = j.value("axiomPidIntegralClampY", c.axiomPid.integralClampY);
        c.axiomPid.dynamicKpEnabled = j.value("axiomPidDynamicKpEnabled", c.axiomPid.dynamicKpEnabled);
        c.axiomPid.dynamicKpStrength = j.value("axiomPidDynamicKpStrength", c.axiomPid.dynamicKpStrength);
        c.axiomPid.yAxisZeroEnabled = j.value("axiomPidYAxisZeroEnabled", c.axiomPid.yAxisZeroEnabled);
        c.axiomPid.yAxisZeroDelaySec = j.value("axiomPidYAxisZeroDelaySec", c.axiomPid.yAxisZeroDelaySec);

        c.openSourcePid.kpX = j.value("openPidKpX", c.openSourcePid.kpX);
        c.openSourcePid.kiX = j.value("openPidKiX", c.openSourcePid.kiX);
        c.openSourcePid.kdX = j.value("openPidKdX", c.openSourcePid.kdX);
        c.openSourcePid.kpY = j.value("openPidKpY", c.openSourcePid.kpY);
        c.openSourcePid.kiY = j.value("openPidKiY", c.openSourcePid.kiY);
        c.openSourcePid.kdY = j.value("openPidKdY", c.openSourcePid.kdY);
        c.openSourcePid.outputLimit = j.value("openPidOutputLimit", c.openSourcePid.outputLimit);
        c.openSourcePid.integralLimit = j.value("openPidIntegralLimit", c.openSourcePid.integralLimit);
        c.openSourcePid.deadZone = j.value("openPidDeadZone", c.openSourcePid.deadZone);
        c.openSourcePid.integralDeadzone = j.value("openPidIntegralDeadzone", c.openSourcePid.integralDeadzone);
        c.openSourcePid.integralGainThreshold = j.value("openPidIntegralGainThreshold", c.openSourcePid.integralGainThreshold);
        c.openSourcePid.integralGainRate = j.value("openPidIntegralGainRate", c.openSourcePid.integralGainRate);

        // 兼容旧字段：预测控制 -> 微分预测
        c.diffPredictPid.kp = j.value("predictiveKp", c.diffPredictPid.kp);
        c.diffPredictPid.predWeightX = j.value("predictivePredict", c.diffPredictPid.predWeightX);
        c.diffPredictPid.predWeightY = j.value("predictiveSmooth", c.diffPredictPid.predWeightY);

        c.maxPixels = j.value("maxPixels", c.maxPixels);
        if (j.contains("complexPid") && j["complexPid"].is_object()) {
            const auto& cp = j["complexPid"];
            loadComplexAxisConfigJson(cp.contains("axisX") ? &cp["axisX"] : nullptr, c.complexPid.axisX, c.complexPid.axisX);
            loadComplexAxisConfigJson(cp.contains("axisY") ? &cp["axisY"] : nullptr, c.complexPid.axisY, c.complexPid.axisY);
        }
        c.targetStickiness = j.value("targetStickiness", c.targetStickiness);
        c.lockOnEnabled = j.value("lockOnEnabled", c.lockOnEnabled);
        c.lockOnDistance = j.value("lockOnDistance", c.lockOnDistance);
        c.lockOnMultiplier = j.value("lockOnMultiplier", c.lockOnMultiplier);
        c.debounceEnabled = j.value("debounceEnabled", c.debounceEnabled);
        c.debounceSize = j.value("debounceSize", c.debounceSize);
        c.subPixelEnabled = j.value("subPixelEnabled", c.subPixelEnabled);
        if (j.contains("dynamicScope") && j["dynamicScope"].is_object()) {
            const auto& dj = j["dynamicScope"];
            // dynamicScope 已移除：保留读取兼容但不再生效
            (void)dj;
        }
        if (j.contains("kalman") && j["kalman"].is_object()) {
            const auto& kj = j["kalman"];
            c.kalman.enabled = kj.value("enabled", c.kalman.enabled);
            c.kalman.processNoise = kj.value("processNoise", c.kalman.processNoise);
            c.kalman.measureNoise = kj.value("measureNoise", c.kalman.measureNoise);
            c.kalman.initialCovariance = kj.value("initialCovariance", c.kalman.initialCovariance);
            c.kalman.maxDtMs = kj.value("maxDtMs", c.kalman.maxDtMs);
        }
        if (j.contains("delayComp") && j["delayComp"].is_object()) {
            const auto& dj = j["delayComp"];
            c.delayComp.enabled = dj.value("enabled", c.delayComp.enabled);
            c.delayComp.extraLatencyMs = dj.value("extraLatencyMs", c.delayComp.extraLatencyMs);
            c.delayComp.queueLatencyWeight = dj.value("queueLatencyWeight", c.delayComp.queueLatencyWeight);
            c.delayComp.deviceLatencyWeight = dj.value("deviceLatencyWeight", c.delayComp.deviceLatencyWeight);
            c.delayComp.maxCompensateMs = dj.value("maxCompensateMs", c.delayComp.maxCompensateMs);
        }
        if (j.contains("pipeline") && j["pipeline"].is_object()) {
            const auto& pj = j["pipeline"];
            c.pipeline.enabled = pj.value("enabled", c.pipeline.enabled);
            c.pipeline.stage2SleepMs = pj.value("stage2SleepMs", c.pipeline.stage2SleepMs);
            c.pipeline.stage3SleepMs = pj.value("stage3SleepMs", c.pipeline.stage3SleepMs);
        }
        if (j.contains("deadzone") && j["deadzone"].is_object()) {
            const auto& dz = j["deadzone"];
            c.deadzone.enabled = dz.value("enabled", c.deadzone.enabled);
            c.deadzone.mode = dz.value("mode", c.deadzone.mode);
            c.deadzone.rangePercent = dz.value("rangePercent", c.deadzone.rangePercent);
            c.deadzone.timeDelayMs = dz.value("timeDelayMs", c.deadzone.timeDelayMs);
        }
        if (j.contains("humanize") && j["humanize"].is_object()) {
            const auto& hz = j["humanize"];
            c.humanize.enabled = hz.value("enabled", c.humanize.enabled);
            c.humanize.xOffset = hz.value("xOffset", c.humanize.xOffset);
            c.humanize.yOffset = hz.value("yOffset", c.humanize.yOffset);
            c.humanize.durationMs = hz.value("durationMs", c.humanize.durationMs);
            c.humanize.dualFreq = hz.value("dualFreq", c.humanize.dualFreq);
            c.humanize.randomJitter = hz.value("randomJitter", c.humanize.randomJitter);
            c.humanize.shortDistanceStraightPx = hz.value("shortDistanceStraightPx", c.humanize.shortDistanceStraightPx);
            c.humanize.adaptiveScale = hz.value("adaptiveScale", c.humanize.adaptiveScale);
        }
        c.autoCaptureEnabled = j.value("autoCaptureEnabled", c.autoCaptureEnabled);
        c.autoCaptureDelayMs = j.value("autoCaptureDelayMs", c.autoCaptureDelayMs);
        c.autoCaptureCropSize = j.value("autoCaptureCropSize", c.autoCaptureCropSize);
        c.autoCaptureDir = j.value("autoCaptureDir", c.autoCaptureDir);
        if (j.contains("autoCaptureClassIds") && j["autoCaptureClassIds"].is_array()) {
            c.autoCaptureClassIds.clear();
            for (const auto& el : j["autoCaptureClassIds"]) {
                if (el.is_number_integer()) c.autoCaptureClassIds.push_back(el.get<int>());
            }
        }

        c.crosshairFinder.enabled = j.value("crosshairEnabled", c.crosshairFinder.enabled);
        c.crosshairFinder.scanRadius = j.value("crosshairScanRadius", c.crosshairFinder.scanRadius);
        c.crosshairFinder.scanRangeX = j.value("crosshairScanRangeX", c.crosshairFinder.scanRangeX);
        c.crosshairFinder.scanRangeYUp = j.value("crosshairScanRangeYUp", c.crosshairFinder.scanRangeYUp);
        c.crosshairFinder.scanRangeYDown = j.value("crosshairScanRangeYDown", c.crosshairFinder.scanRangeYDown);
        c.crosshairFinder.pickToleranceH = j.value("crosshairPickToleranceH", c.crosshairFinder.pickToleranceH);
        c.crosshairFinder.pickToleranceS = j.value("crosshairPickToleranceS", c.crosshairFinder.pickToleranceS);
        c.crosshairFinder.pickToleranceV = j.value("crosshairPickToleranceV", c.crosshairFinder.pickToleranceV);
        c.crosshairFinder.useAsAimCenter = j.value("crosshairUseAsAimCenter", c.crosshairFinder.useAsAimCenter);
        c.crosshairFinder.smoothFactor = j.value("crosshairSmoothFactor", c.crosshairFinder.smoothFactor);
        c.crosshairFinder.minMatchPixels = j.value("crosshairMinMatchPixels", c.crosshairFinder.minMatchPixels);
        c.crosshairFinder.scopeCheckEnabled = j.value("crosshairScopeCheckEnabled", c.crosshairFinder.scopeCheckEnabled);
        if (c.crosshairFinder.scanRangeX <= 0) c.crosshairFinder.scanRangeX = c.crosshairFinder.scanRadius;
        if (c.crosshairFinder.scanRangeYUp <= 0) c.crosshairFinder.scanRangeYUp = c.crosshairFinder.scanRadius;
        if (c.crosshairFinder.scanRangeYDown <= 0) c.crosshairFinder.scanRangeYDown = c.crosshairFinder.scanRadius;

        c.priorityClassId = j.value("priorityClassId", c.priorityClassId);
        c.priorityYMin = j.value("priorityYMin", c.priorityYMin);
        c.priorityYMax = j.value("priorityYMax", c.priorityYMax);
        c.priorityMinConf = j.value("priorityMinConf", c.priorityMinConf);
        c.lagClassId = j.value("lagClassId", c.lagClassId);
        c.lagYMin = j.value("lagYMin", c.lagYMin);
        c.lagYMax = j.value("lagYMax", c.lagYMax);
        c.lagMinConf = j.value("lagMinConf", c.lagMinConf);
        c.otherClassId = j.value("otherClassId", c.otherClassId);
        c.otherYMin = j.value("otherYMin", c.otherYMin);
        c.otherYMax = j.value("otherYMax", c.otherYMax);
        c.otherMinConf = j.value("otherMinConf", c.otherMinConf);
        c.headFreezeMs = j.value("headFreezeMs", c.headFreezeMs);

        c.priorityYMin = std::clamp(c.priorityYMin, 0.0f, 1.0f);
        c.priorityYMax = std::clamp(c.priorityYMax, 0.0f, 1.0f);
        if (c.priorityYMin > c.priorityYMax) std::swap(c.priorityYMin, c.priorityYMax);
        c.lagYMin = std::clamp(c.lagYMin, 0.0f, 1.0f);
        c.lagYMax = std::clamp(c.lagYMax, 0.0f, 1.0f);
        if (c.lagYMin > c.lagYMax) std::swap(c.lagYMin, c.lagYMax);
        c.otherYMin = std::clamp(c.otherYMin, 0.0f, 1.0f);
        c.otherYMax = std::clamp(c.otherYMax, 0.0f, 1.0f);
        if (c.otherYMin > c.otherYMax) std::swap(c.otherYMin, c.otherYMax);
        c.priorityMinConf = std::clamp(c.priorityMinConf, 0.0f, 1.0f);
        c.lagMinConf = std::clamp(c.lagMinConf, 0.0f, 1.0f);
        c.otherMinConf = std::clamp(c.otherMinConf, 0.0f, 1.0f);
        c.headFreezeMs = std::clamp(c.headFreezeMs, 0, 2000);
        c.autoCaptureDelayMs = std::clamp(c.autoCaptureDelayMs, 100, 10000);
        c.autoCaptureCropSize = std::clamp(c.autoCaptureCropSize, 128, 1536);
        if (c.autoCaptureDir.empty()) c.autoCaptureDir = "D:/caiji/";
        std::sort(c.autoCaptureClassIds.begin(), c.autoCaptureClassIds.end());
        c.autoCaptureClassIds.erase(std::unique(c.autoCaptureClassIds.begin(), c.autoCaptureClassIds.end()), c.autoCaptureClassIds.end());
        c.autoCaptureClassIds.erase(std::remove_if(c.autoCaptureClassIds.begin(), c.autoCaptureClassIds.end(), [](int v) { return v < 0 || v > 200; }), c.autoCaptureClassIds.end());
        if (c.autoCaptureClassIds.empty()) c.autoCaptureClassIds = {0, 1, 2, 3, 4};

        if (j.contains("deviceType")) {
            const auto& dt = j["deviceType"];
            if (dt.is_number_integer()) {
                const int di = dt.get<int>();
                // 旧枚举 4 = CatBox，已移除
                if (di == 4) c.deviceType = WhizDeviceType::SendInput;
                else c.deviceType = static_cast<WhizDeviceType>(std::clamp(di, 0, 3));
            } else if (dt.is_string()) {
                c.deviceType = WhizDeviceFromString(dt.get<std::string>());
            }
        }
        c.serialPort = j.value("serialPort", c.serialPort);
        c.baudRate = j.value("baudRate", c.baudRate);
        c.makcuUpgrade4MBaud = j.value("makcuUpgrade4MBaud", c.makcuUpgrade4MBaud);
        c.netHost = j.value("netHost", c.netHost);
        c.netPort = j.value("netPort", c.netPort);
        c.netUuid = j.value("netUuid", c.netUuid);
        c.dhzHost = j.value("dhzHost", c.dhzHost);
        c.dhzPort = j.value("dhzPort", c.dhzPort);
        c.dhzRandom = j.value("dhzRandom", c.dhzRandom);

        if (j.contains("plbRecoil") && j["plbRecoil"].is_object()) {
            const auto& r = j["plbRecoil"];
            c.plbRecoil.enabled = r.value("enabled", c.plbRecoil.enabled);
            loadIntVectorFromJson(r, "recoilX", c.plbRecoil.recoilX);
            loadIntVectorFromJson(r, "recoilY", c.plbRecoil.recoilY);
            loadIntVectorFromJson(r, "recoilMs", c.plbRecoil.recoilMs);
            if (plbTripletCountCfg(c.plbRecoil.recoilX, c.plbRecoil.recoilY, c.plbRecoil.recoilMs) == 0) {
                std::vector<int> xd, yd, md;
                loadIntVectorFromJson(r, "recoilXDetected", xd);
                loadIntVectorFromJson(r, "recoilYDetected", yd);
                loadIntVectorFromJson(r, "recoilMsDetected", md);
                if (plbTripletCountCfg(xd, yd, md) > 0) {
                    c.plbRecoil.recoilX = std::move(xd);
                    c.plbRecoil.recoilY = std::move(yd);
                    c.plbRecoil.recoilMs = std::move(md);
                }
            }
        }
        c.plbRecoilWeaponFile = j.value("plbRecoilWeaponFile", c.plbRecoilWeaponFile);
        c.ballisticRecoilUseFile = j.value("ballisticRecoilUseFile", c.ballisticRecoilUseFile);
        c.simpleRecoilTotalPx = j.value("simpleRecoilTotalPx", c.simpleRecoilTotalPx);
        c.simpleRecoilStartDelayMs = j.value("simpleRecoilStartDelayMs", c.simpleRecoilStartDelayMs);
        c.simpleRecoilStepPx = j.value("simpleRecoilStepPx", c.simpleRecoilStepPx);
        c.simpleRecoilOnlyWhenLocked = j.value("simpleRecoilOnlyWhenLocked", c.simpleRecoilOnlyWhenLocked);
        c.blockYWhileFiring = j.value("blockYWhileFiring", c.blockYWhileFiring);
        c.blockYDelayMs = j.value("blockYDelayMs", c.blockYDelayMs);
        c.aimXOffsetPx = j.value("aimXOffsetPx", c.aimXOffsetPx);
        if (j.contains("trigger") && j["trigger"].is_object()) {
            const auto& t = j["trigger"];
            c.trigger.enabled = t.value("enabled", c.trigger.enabled);
            c.trigger.showRange = t.value("showRange", c.trigger.showRange);
            (void)t.value("triggerVk", 0); // 旧字段，已废弃：开火固定为设备左键
            c.trigger.fireDelayMs = t.value("fireDelayMs", c.trigger.fireDelayMs);
            (void)t.value("fireDurationMs", 0); // 旧字段，已废弃：当前逻辑不使用开火时长
            c.trigger.fireIntervalMs = t.value("fireIntervalMs", c.trigger.fireIntervalMs);
            c.trigger.triggerScalePercent = t.value("triggerScalePercent", c.trigger.triggerScalePercent);
            c.trigger.dynamicDelayEnabled = t.value("dynamicDelayEnabled", c.trigger.dynamicDelayEnabled);
            c.trigger.holdMode = t.value("holdMode", c.trigger.holdMode);
            c.trigger.autoStopOnLost = t.value("autoStopOnLost", c.trigger.autoStopOnLost);
        }
        c.useUnifiedTriggerParams = j.value("useUnifiedTriggerParams", c.useUnifiedTriggerParams);
        if (j.contains("triggerUnifiedSlotEnabled") && j["triggerUnifiedSlotEnabled"].is_array()) {
            size_t i = 0;
            for (const auto& el : j["triggerUnifiedSlotEnabled"]) {
                if (i >= 5) break;
                try {
                    c.triggerUnifiedSlotEnabled[i] = el.get<bool>();
                } catch (...) {}
                ++i;
            }
        }
        if (j.contains("triggerByButton") && j["triggerByButton"].is_object()) {
            c.triggerByButton.clear();
            for (auto it = j["triggerByButton"].begin(); it != j["triggerByButton"].end(); ++it) {
                int id = 0;
                try { id = std::stoi(it.key()); } catch (...) { continue; }
                WhizTriggerConfig t = c.trigger;
                if (it.value().is_object()) {
                    const auto& tj = it.value();
                    t.enabled = tj.value("enabled", t.enabled);
                    t.showRange = tj.value("showRange", t.showRange);
                    (void)tj.value("triggerVk", 0);
                    t.fireDelayMs = tj.value("fireDelayMs", t.fireDelayMs);
                    (void)tj.value("fireDurationMs", 0);
                    t.fireIntervalMs = tj.value("fireIntervalMs", t.fireIntervalMs);
                    t.triggerScalePercent = tj.value("triggerScalePercent", t.triggerScalePercent);
                    t.dynamicDelayEnabled = tj.value("dynamicDelayEnabled", t.dynamicDelayEnabled);
                    t.holdMode = tj.value("holdMode", t.holdMode);
                    t.autoStopOnLost = tj.value("autoStopOnLost", t.autoStopOnLost);
                }
                c.triggerByButton[id] = t;
            }
        }
        if (j.contains("macro") && j["macro"].is_object()) {
            const auto& m = j["macro"];
            c.macro.flashEnabled = m.value("flashEnabled", c.macro.flashEnabled);
            c.macro.flashHeightPx = m.value("flashHeightPx", c.macro.flashHeightPx);
            c.macro.flashVk = m.value("flashVk", c.macro.flashVk);
            c.macro.flashFilterByClass = m.value("flashFilterByClass", c.macro.flashFilterByClass);
            c.macro.stopEnabled = m.value("stopEnabled", c.macro.stopEnabled);
            c.macro.adsEnabled = m.value("adsEnabled", c.macro.adsEnabled);
            c.macro.flashDodgeEnabled = m.value("flashDodgeEnabled", c.macro.flashDodgeEnabled);
            c.macro.flashGrenadeClass = m.value("flashGrenadeClass", c.macro.flashGrenadeClass);
            c.macro.flashDodgeMovePixels = m.value("flashDodgeMovePixels", c.macro.flashDodgeMovePixels);
            c.macro.flashDodgeWaitTime = m.value("flashDodgeWaitTime", c.macro.flashDodgeWaitTime);
            c.macro.flashDodgeConf = m.value("flashDodgeConf", c.macro.flashDodgeConf);
            c.macro.flashDodgeDirectionMode = m.value("flashDodgeDirectionMode", c.macro.flashDodgeDirectionMode);
            c.macro.flashDodgeReturnDelayMs = m.value("flashDodgeReturnDelayMs", c.macro.flashDodgeReturnDelayMs);
            if (m.contains("flashClassIds") && m["flashClassIds"].is_array()) {
                c.macro.flashClassIds.clear();
                for (const auto& el : m["flashClassIds"]) {
                    if (c.macro.flashClassIds.size() >= 8) break;
                    try {
                        c.macro.flashClassIds.push_back(el.get<int>());
                    } catch (...) {}
                }
            }
        }
        c.useUnifiedRecoilParams = j.value("useUnifiedRecoilParams", c.useUnifiedRecoilParams);
        c.useUnifiedMacroParams = j.value("useUnifiedMacroParams", c.useUnifiedMacroParams);
        if (j.contains("recoilByButton") && j["recoilByButton"].is_object()) {
            c.recoilByButton.clear();
            for (auto it = j["recoilByButton"].begin(); it != j["recoilByButton"].end(); ++it) {
                int id = 0;
                try { id = std::stoi(it.key()); } catch (...) { continue; }
                WhizRecoilParams rp;
                rp.plbRecoil = c.plbRecoil;
                rp.ballisticRecoilUseFile = c.ballisticRecoilUseFile;
                rp.plbRecoilWeaponFile = c.plbRecoilWeaponFile;
                rp.simpleRecoilTotalPx = c.simpleRecoilTotalPx;
                rp.simpleRecoilStartDelayMs = c.simpleRecoilStartDelayMs;
                rp.simpleRecoilStepPx = c.simpleRecoilStepPx;
                rp.simpleRecoilOnlyWhenLocked = c.simpleRecoilOnlyWhenLocked;
                rp.blockYWhileFiring = c.blockYWhileFiring;
                rp.blockYDelayMs = c.blockYDelayMs;
                rp.aimXOffsetPx = c.aimXOffsetPx;
                if (it.value().is_object()) {
                    const auto& rj = it.value();
                    rp.ballisticRecoilUseFile = rj.value("ballisticRecoilUseFile", rp.ballisticRecoilUseFile);
                    rp.plbRecoilWeaponFile = rj.value("plbRecoilWeaponFile", rp.plbRecoilWeaponFile);
                    rp.simpleRecoilTotalPx = rj.value("simpleRecoilTotalPx", rp.simpleRecoilTotalPx);
                    rp.simpleRecoilStartDelayMs = rj.value("simpleRecoilStartDelayMs", rp.simpleRecoilStartDelayMs);
                    rp.simpleRecoilStepPx = rj.value("simpleRecoilStepPx", rp.simpleRecoilStepPx);
                    rp.simpleRecoilOnlyWhenLocked = rj.value("simpleRecoilOnlyWhenLocked", rp.simpleRecoilOnlyWhenLocked);
                    rp.blockYWhileFiring = rj.value("blockYWhileFiring", rp.blockYWhileFiring);
                    rp.blockYDelayMs = rj.value("blockYDelayMs", rp.blockYDelayMs);
                    rp.aimXOffsetPx = rj.value("aimXOffsetPx", rp.aimXOffsetPx);
                    if (rj.contains("plbRecoil") && rj["plbRecoil"].is_object()) {
                        applyPlbRecoilFromJson(rj["plbRecoil"], rp.plbRecoil);
                    }
                }
                c.recoilByButton[id] = rp;
            }
        }
        if (j.contains("macroByButton") && j["macroByButton"].is_object()) {
            c.macroByButton.clear();
            for (auto it = j["macroByButton"].begin(); it != j["macroByButton"].end(); ++it) {
                int id = 0;
                try { id = std::stoi(it.key()); } catch (...) { continue; }
                WhizMacroConfig m = c.macro;
                if (it.value().is_object()) {
                    const auto& mj = it.value();
                    m.flashEnabled = mj.value("flashEnabled", m.flashEnabled);
                    m.flashHeightPx = mj.value("flashHeightPx", m.flashHeightPx);
                    m.flashVk = mj.value("flashVk", m.flashVk);
                    m.flashFilterByClass = mj.value("flashFilterByClass", m.flashFilterByClass);
                    m.stopEnabled = mj.value("stopEnabled", m.stopEnabled);
                    m.adsEnabled = mj.value("adsEnabled", m.adsEnabled);
                    m.flashDodgeEnabled = mj.value("flashDodgeEnabled", m.flashDodgeEnabled);
                    m.flashGrenadeClass = mj.value("flashGrenadeClass", m.flashGrenadeClass);
                    m.flashDodgeMovePixels = mj.value("flashDodgeMovePixels", m.flashDodgeMovePixels);
                    m.flashDodgeWaitTime = mj.value("flashDodgeWaitTime", m.flashDodgeWaitTime);
                    m.flashDodgeConf = mj.value("flashDodgeConf", m.flashDodgeConf);
                    m.flashDodgeDirectionMode = mj.value("flashDodgeDirectionMode", m.flashDodgeDirectionMode);
                    m.flashDodgeReturnDelayMs = mj.value("flashDodgeReturnDelayMs", m.flashDodgeReturnDelayMs);
                    if (mj.contains("flashClassIds") && mj["flashClassIds"].is_array()) {
                        m.flashClassIds.clear();
                        for (const auto& el : mj["flashClassIds"]) {
                            if (m.flashClassIds.size() >= 8) break;
                            try { m.flashClassIds.push_back(el.get<int>()); } catch (...) {}
                        }
                    }
                }
                c.macroByButton[id] = m;
            }
        }
        if (j.contains("plbTrack") && j["plbTrack"].is_object()) {
            const auto& t = j["plbTrack"];
            c.plbTrack.enabled = t.value("enabled", c.plbTrack.enabled);
            c.plbTrack.targetSwitchCooldownMs = t.value("targetSwitchCooldownMs", c.plbTrack.targetSwitchCooldownMs);
            c.plbTrack.targetSwitchLeadPercent = t.value("targetSwitchLeadPercent", c.plbTrack.targetSwitchLeadPercent);
            c.plbTrack.preferNearestCrosshair = t.value("preferNearestCrosshair", c.plbTrack.preferNearestCrosshair);
            if (t.contains("switchCooldownFrames")) {
                const int oldFrames = t.value("switchCooldownFrames", 0);
                c.plbTrack.targetSwitchCooldownMs = std::max(0, oldFrames * 16);
            }
            c.plbTrack.maxMissFrames = t.value("maxMissFrames", c.plbTrack.maxMissFrames);
            c.plbTrack.keepLockedMiss = t.value("keepLockedMiss", c.plbTrack.keepLockedMiss);
            c.plbTrack.minIou = t.value("minIou", c.plbTrack.minIou);
            c.plbTrack.maxNormDist = t.value("maxNormDist", c.plbTrack.maxNormDist);
            c.plbTrack.scoreBlend = t.value("scoreBlend", c.plbTrack.scoreBlend);
            c.plbTrack.minScoreFactor = t.value("minScoreFactor", c.plbTrack.minScoreFactor);
            c.plbTrack.trackBackend = std::clamp(t.value("trackBackend", c.plbTrack.trackBackend), 0, 1);
            c.plbTrack.refGenerate = t.value("refGenerate", c.plbTrack.refGenerate);
            c.plbTrack.refTerminate = t.value("refTerminate", c.plbTrack.refTerminate);
            c.plbTrack.refVxNoise = t.value("refVxNoise", c.plbTrack.refVxNoise);
            c.plbTrack.refVyNoise = t.value("refVyNoise", c.plbTrack.refVyNoise);
            c.plbTrack.refWNoise = t.value("refWNoise", c.plbTrack.refWNoise);
            c.plbTrack.refHNoise = t.value("refHNoise", c.plbTrack.refHNoise);
            c.plbTrack.refRStd = t.value("refRStd", c.plbTrack.refRStd);
        }
        c.uiWindowPosSaved = j.value("uiWindowPosSaved", c.uiWindowPosSaved);
        c.uiWindowPosX = j.value("uiWindowPosX", c.uiWindowPosX);
        c.uiWindowPosY = j.value("uiWindowPosY", c.uiWindowPosY);

        // 会员信息不再随普通配置切换而重置，避免“加载配置后掉线回会员页”。
        // 仅在配置明确携带字段时做覆盖，否则保持当前运行态。
        if (j.contains("licenseRememberLocal") && j["licenseRememberLocal"].is_boolean()) {
            m_licenseRememberLocal = j["licenseRememberLocal"].get<bool>();
        }
        if (m_licenseRememberLocal && j.contains("licenseKeyInputEnc") && j["licenseKeyInputEnc"].is_string()) {
            const std::string dec = dpapiUnprotectFromBase64(j["licenseKeyInputEnc"].get<std::string>());
            if (!dec.empty()) m_licenseKeyInput = dec;
        }
        if (m_licenseRememberLocal && j.contains("licenseKeyInput") && j["licenseKeyInput"].is_string()) {
            if (m_licenseKeyInput.empty()) m_licenseKeyInput = j["licenseKeyInput"].get<std::string>();
        }
        if (m_licenseRememberLocal && j.contains("licenseTokenEnc") && j["licenseTokenEnc"].is_string()) {
            const std::string dec = dpapiUnprotectFromBase64(j["licenseTokenEnc"].get<std::string>());
            if (!dec.empty()) m_licenseToken = dec;
        }
        if (m_licenseRememberLocal && j.contains("licenseToken") && j["licenseToken"].is_string()) {
            const std::string t = j["licenseToken"].get<std::string>();
            if (!t.empty() && m_licenseToken.empty()) m_licenseToken = t;
        }
        if (j.contains("licenseExpireText") && j["licenseExpireText"].is_string()) {
            m_licenseExpireText = j["licenseExpireText"].get<std::string>();
        }
        if (j.contains("licensePlanTypeLabel") && j["licensePlanTypeLabel"].is_string()) {
            m_licensePlanTypeLabel = j["licensePlanTypeLabel"].get<std::string>();
        }
        if (j.contains("licenseApiBaseUrl") && j["licenseApiBaseUrl"].is_string()) {
            m_licenseApiBaseUrl = j["licenseApiBaseUrl"].get<std::string>();
        } else if (m_licenseApiBaseUrl.empty()) {
            m_licenseApiBaseUrl = defaultLicenseApiBaseUrl();
        }
        if (j.contains("licenseApiOnlineMode") && j["licenseApiOnlineMode"].is_boolean()) {
            m_licenseApiOnlineMode = j["licenseApiOnlineMode"].get<bool>();
        }

        c.crosshairFinder.segments.clear();
        if (j.contains("crosshairSegments") && j["crosshairSegments"].is_array()) {
            for (const auto& seg : j["crosshairSegments"]) {
                WhizCrosshairFinderConfig::Segment s;
                s.name = seg.value("name", std::string("色段"));
                s.enabled = seg.value("enabled", true);
                s.hMin = seg.value("hMin", 0.0f);
                s.hMax = seg.value("hMax", 360.0f);
                s.sMin = seg.value("sMin", 0.0f);
                s.sMax = seg.value("sMax", 255.0f);
                s.vMin = seg.value("vMin", 0.0f);
                s.vMax = seg.value("vMax", 255.0f);
                c.crosshairFinder.segments.push_back(std::move(s));
            }
        }
        if (c.crosshairFinder.segments.empty()) c.crosshairFinder.segments = def.crosshairFinder.segments;

        c.currentModelName = j.value("currentModelName", c.currentModelName);
        if (j.contains("modelClassConfigs") && j["modelClassConfigs"].is_object()) {
            c.modelClassConfigs.clear();
            for (auto modelIt = j["modelClassConfigs"].begin(); modelIt != j["modelClassConfigs"].end(); ++modelIt) {
                std::unordered_map<int, WhizClassConfig> cls;
                if (modelIt.value().is_object()) {
                    for (auto classIt = modelIt.value().begin(); classIt != modelIt.value().end(); ++classIt) {
                        const auto& v = classIt.value();
                        WhizClassConfig cc;
                        cc.classId = v.value("classId", 0);
                        cc.className = v.value("className", std::string("class"));
                        cc.enabled = v.value("enabled", true);
                        cc.priority = v.value("priority", 0);
                        cc.enableForButton1 = v.value("enableForButton1", true);
                        cc.enableForButton2 = v.value("enableForButton2", true);
                        cc.enableForButton3 = v.value("enableForButton3", true);
                        cc.enableForButton4 = v.value("enableForButton4", true);
                        cc.enableForButton5 = v.value("enableForButton5", true);
                        cls[cc.classId] = cc;
                    }
                }
                c.modelClassConfigs[modelIt.key()] = std::move(cls);
            }
        } else {
            c.modelClassConfigs[c.currentModelName] = loadExternalClassTemplate(m_pluginDir);
        }
        if (j.contains("buttonParams") && j["buttonParams"].is_object()) {
            c.buttonParams.clear();
            for (auto it : j["buttonParams"].items()) {
                int id = std::stoi(it.key());
                WhizButtonAimParams p;
                p.pidEnabled = it.value().value("pidEnabled", p.pidEnabled);
                p.pidAlgorithm = it.value().value("pidAlgorithm", p.pidAlgorithm);
                p.pidAlgorithm = std::clamp(p.pidAlgorithm, 0, 6);
                p.pX = it.value().value("pX", p.pX); p.iX = it.value().value("iX", p.iX); p.dX = it.value().value("dX", p.dX);
                p.pY = it.value().value("pY", p.pY); p.iY = it.value().value("iY", p.iY); p.dY = it.value().value("dY", p.dY);
                p.adaptiveStrength = it.value().value("adaptiveStrength", p.adaptiveStrength);
                p.velocityGain = it.value().value("velocityGain", p.velocityGain);

                p.dynamicThresholdPid.autoParams = it.value().value("dynamicThresholdAutoParams", p.dynamicThresholdPid.autoParams);
                p.dynamicThresholdPid.xyIndependent = it.value().value("dynamicThresholdXyIndependent", p.dynamicThresholdPid.xyIndependent);
                p.dynamicThresholdPid.kp = it.value().value("dynamicThresholdKp", p.dynamicThresholdPid.kp);
                p.dynamicThresholdPid.ki = it.value().value("dynamicThresholdKi", p.dynamicThresholdPid.ki);
                p.dynamicThresholdPid.kd = it.value().value("dynamicThresholdKd", p.dynamicThresholdPid.kd);
                p.dynamicThresholdPid.smooth = it.value().value("dynamicThresholdSmooth", p.dynamicThresholdPid.smooth);
                p.dynamicThresholdPid.speedScale = it.value().value("dynamicThresholdSpeedScale", p.dynamicThresholdPid.speedScale);
                p.dynamicThresholdPid.hitThreshold = it.value().value("dynamicThresholdHitThreshold", p.dynamicThresholdPid.hitThreshold);
                p.dynamicThresholdPid.minFactor = it.value().value("dynamicThresholdMinFactor", p.dynamicThresholdPid.minFactor);
                p.dynamicThresholdPid.maxFactor = it.value().value("dynamicThresholdMaxFactor", p.dynamicThresholdPid.maxFactor);
                p.dynamicThresholdPid.transitionSharpness = it.value().value("dynamicThresholdTransitionSharpness", p.dynamicThresholdPid.transitionSharpness);
                p.dynamicThresholdPid.transitionMidpoint = it.value().value("dynamicThresholdTransitionMidpoint", p.dynamicThresholdPid.transitionMidpoint);
                p.dynamicThresholdPid.minStableFrames = it.value().value("dynamicThresholdMinStableFrames", p.dynamicThresholdPid.minStableFrames);
                p.dynamicThresholdPid.errorTolerance = it.value().value("dynamicThresholdErrorTolerance", p.dynamicThresholdPid.errorTolerance);
                p.dynamicThresholdPid.xKp = it.value().value("dynamicThresholdXKp", p.dynamicThresholdPid.xKp);
                p.dynamicThresholdPid.xKi = it.value().value("dynamicThresholdXKi", p.dynamicThresholdPid.xKi);
                p.dynamicThresholdPid.xKd = it.value().value("dynamicThresholdXKd", p.dynamicThresholdPid.xKd);
                p.dynamicThresholdPid.xSpeedScale = it.value().value("dynamicThresholdXSpeedScale", p.dynamicThresholdPid.xSpeedScale);
                p.dynamicThresholdPid.xHitThreshold = it.value().value("dynamicThresholdXHitThreshold", p.dynamicThresholdPid.xHitThreshold);
                p.dynamicThresholdPid.xMinFactor = it.value().value("dynamicThresholdXMinFactor", p.dynamicThresholdPid.xMinFactor);
                p.dynamicThresholdPid.xMaxFactor = it.value().value("dynamicThresholdXMaxFactor", p.dynamicThresholdPid.xMaxFactor);
                p.dynamicThresholdPid.xTransitionSharpness = it.value().value("dynamicThresholdXTransitionSharpness", p.dynamicThresholdPid.xTransitionSharpness);
                p.dynamicThresholdPid.xTransitionMidpoint = it.value().value("dynamicThresholdXTransitionMidpoint", p.dynamicThresholdPid.xTransitionMidpoint);
                p.dynamicThresholdPid.xMinStableFrames = it.value().value("dynamicThresholdXMinStableFrames", p.dynamicThresholdPid.xMinStableFrames);
                p.dynamicThresholdPid.xErrorTolerance = it.value().value("dynamicThresholdXErrorTolerance", p.dynamicThresholdPid.xErrorTolerance);
                p.dynamicThresholdPid.yKp = it.value().value("dynamicThresholdYKp", p.dynamicThresholdPid.yKp);
                p.dynamicThresholdPid.yKi = it.value().value("dynamicThresholdYKi", p.dynamicThresholdPid.yKi);
                p.dynamicThresholdPid.yKd = it.value().value("dynamicThresholdYKd", p.dynamicThresholdPid.yKd);
                p.dynamicThresholdPid.ySpeedScale = it.value().value("dynamicThresholdYSpeedScale", p.dynamicThresholdPid.ySpeedScale);
                p.dynamicThresholdPid.yHitThreshold = it.value().value("dynamicThresholdYHitThreshold", p.dynamicThresholdPid.yHitThreshold);
                p.dynamicThresholdPid.yMinFactor = it.value().value("dynamicThresholdYMinFactor", p.dynamicThresholdPid.yMinFactor);
                p.dynamicThresholdPid.yMaxFactor = it.value().value("dynamicThresholdYMaxFactor", p.dynamicThresholdPid.yMaxFactor);
                p.dynamicThresholdPid.yTransitionSharpness = it.value().value("dynamicThresholdYTransitionSharpness", p.dynamicThresholdPid.yTransitionSharpness);
                p.dynamicThresholdPid.yTransitionMidpoint = it.value().value("dynamicThresholdYTransitionMidpoint", p.dynamicThresholdPid.yTransitionMidpoint);
                p.dynamicThresholdPid.yMinStableFrames = it.value().value("dynamicThresholdYMinStableFrames", p.dynamicThresholdPid.yMinStableFrames);
                p.dynamicThresholdPid.yErrorTolerance = it.value().value("dynamicThresholdYErrorTolerance", p.dynamicThresholdPid.yErrorTolerance);

                p.diffPredictPid.autoParams = it.value().value("diffPredictAutoParams", p.diffPredictPid.autoParams);
                p.diffPredictPid.kp = it.value().value("diffPredictKp", p.diffPredictPid.kp);
                p.diffPredictPid.ki = it.value().value("diffPredictKi", p.diffPredictPid.ki);
                p.diffPredictPid.kd = it.value().value("diffPredictKd", p.diffPredictPid.kd);
                p.diffPredictPid.predWeightX = it.value().value("diffPredictWeightX", p.diffPredictPid.predWeightX);
                p.diffPredictPid.predWeightY = it.value().value("diffPredictWeightY", p.diffPredictPid.predWeightY);
                p.diffPredictPid.initScale = it.value().value("diffPredictInitScale", p.diffPredictPid.initScale);
                p.diffPredictPid.rampTime = it.value().value("diffPredictRampTime", p.diffPredictPid.rampTime);
                p.diffPredictPid.outputMax = it.value().value("diffPredictOutputMax", p.diffPredictPid.outputMax);
                p.diffPredictPid.iMax = it.value().value("diffPredictIMax", p.diffPredictPid.iMax);
                p.diffPredictPid.dMax = it.value().value("diffPredictDMax", p.diffPredictPid.dMax);
                p.diffPredictPid.alphaVel = it.value().value("diffPredictAlphaVel", p.diffPredictPid.alphaVel);
                p.diffPredictPid.alphaAcc = it.value().value("diffPredictAlphaAcc", p.diffPredictPid.alphaAcc);
                p.diffPredictPid.maxVel = it.value().value("diffPredictMaxVel", p.diffPredictPid.maxVel);
                p.diffPredictPid.maxAcc = it.value().value("diffPredictMaxAcc", p.diffPredictPid.maxAcc);

                // 锁死PID（V2PID锁死模式复刻）
                p.lockPid.syncXY = it.value().value("lockPidSyncXY", p.lockPid.syncXY);
                p.lockPid.axisX.kp = it.value().value("lockPidXKp", p.lockPid.axisX.kp);
                p.lockPid.axisX.ki = it.value().value("lockPidXKi", p.lockPid.axisX.ki);
                p.lockPid.axisX.kd = it.value().value("lockPidXKd", p.lockPid.axisX.kd);
                p.lockPid.axisX.predict = it.value().value("lockPidXPredict", p.lockPid.axisX.predict);
                p.lockPid.axisX.rate = it.value().value("lockPidXRate", p.lockPid.axisX.rate);
                p.lockPid.axisY.kp = it.value().value("lockPidYKp", p.lockPid.axisY.kp);
                p.lockPid.axisY.ki = it.value().value("lockPidYKi", p.lockPid.axisY.ki);
                p.lockPid.axisY.kd = it.value().value("lockPidYKd", p.lockPid.axisY.kd);
                p.lockPid.axisY.predict = it.value().value("lockPidYPredict", p.lockPid.axisY.predict);
                p.lockPid.axisY.rate = it.value().value("lockPidYRate", p.lockPid.axisY.rate);

                p.lockPid.baseX.kpLimit = it.value().value("lockPidXKpLimit", p.lockPid.baseX.kpLimit);
                p.lockPid.baseX.kiLimit = it.value().value("lockPidXKiLimit", p.lockPid.baseX.kiLimit);
                p.lockPid.baseX.kdLimit = it.value().value("lockPidXKdLimit", p.lockPid.baseX.kdLimit);
                p.lockPid.baseX.limit = it.value().value("lockPidXLimit", p.lockPid.baseX.limit);
                p.lockPid.baseX.kiRate = it.value().value("lockPidXKiRate", p.lockPid.baseX.kiRate);
                p.lockPid.baseX.kiDeadband = it.value().value("lockPidXKiDeadband", p.lockPid.baseX.kiDeadband);

                p.lockPid.baseY.kpLimit = it.value().value("lockPidYKpLimit", p.lockPid.baseY.kpLimit);
                p.lockPid.baseY.kiLimit = it.value().value("lockPidYKiLimit", p.lockPid.baseY.kiLimit);
                p.lockPid.baseY.kdLimit = it.value().value("lockPidYKdLimit", p.lockPid.baseY.kdLimit);
                p.lockPid.baseY.limit = it.value().value("lockPidYLimit", p.lockPid.baseY.limit);
                p.lockPid.baseY.kiRate = it.value().value("lockPidYKiRate", p.lockPid.baseY.kiRate);
                p.lockPid.baseY.kiDeadband = it.value().value("lockPidYKiDeadband", p.lockPid.baseY.kiDeadband);

                // Axiom 控制器（默认关闭）
                p.axiomPid.enabled = it.value().value("axiomPidEnabled", p.axiomPid.enabled);
                p.axiomPid.kpX = it.value().value("axiomPidKpX", p.axiomPid.kpX);
                p.axiomPid.kiX = it.value().value("axiomPidKiX", p.axiomPid.kiX);
                p.axiomPid.kdX = it.value().value("axiomPidKdX", p.axiomPid.kdX);
                p.axiomPid.kpY = it.value().value("axiomPidKpY", p.axiomPid.kpY);
                p.axiomPid.kiY = it.value().value("axiomPidKiY", p.axiomPid.kiY);
                p.axiomPid.kdY = it.value().value("axiomPidKdY", p.axiomPid.kdY);
                p.axiomPid.integralClampX = it.value().value("axiomPidIntegralClampX", p.axiomPid.integralClampX);
                p.axiomPid.integralClampY = it.value().value("axiomPidIntegralClampY", p.axiomPid.integralClampY);
                p.axiomPid.dynamicKpEnabled = it.value().value("axiomPidDynamicKpEnabled", p.axiomPid.dynamicKpEnabled);
                p.axiomPid.dynamicKpStrength = it.value().value("axiomPidDynamicKpStrength", p.axiomPid.dynamicKpStrength);
                p.axiomPid.yAxisZeroEnabled = it.value().value("axiomPidYAxisZeroEnabled", p.axiomPid.yAxisZeroEnabled);
                p.axiomPid.yAxisZeroDelaySec = it.value().value("axiomPidYAxisZeroDelaySec", p.axiomPid.yAxisZeroDelaySec);

                p.openSourcePid.kpX = it.value().value("openPidKpX", p.openSourcePid.kpX);
                p.openSourcePid.kiX = it.value().value("openPidKiX", p.openSourcePid.kiX);
                p.openSourcePid.kdX = it.value().value("openPidKdX", p.openSourcePid.kdX);
                p.openSourcePid.kpY = it.value().value("openPidKpY", p.openSourcePid.kpY);
                p.openSourcePid.kiY = it.value().value("openPidKiY", p.openSourcePid.kiY);
                p.openSourcePid.kdY = it.value().value("openPidKdY", p.openSourcePid.kdY);
                p.openSourcePid.outputLimit = it.value().value("openPidOutputLimit", p.openSourcePid.outputLimit);
                p.openSourcePid.integralLimit = it.value().value("openPidIntegralLimit", p.openSourcePid.integralLimit);
                p.openSourcePid.deadZone = it.value().value("openPidDeadZone", p.openSourcePid.deadZone);
                p.openSourcePid.integralDeadzone = it.value().value("openPidIntegralDeadzone", p.openSourcePid.integralDeadzone);
                p.openSourcePid.integralGainThreshold = it.value().value("openPidIntegralGainThreshold", p.openSourcePid.integralGainThreshold);
                p.openSourcePid.integralGainRate = it.value().value("openPidIntegralGainRate", p.openSourcePid.integralGainRate);

                // 兼容旧字段：预测控制 -> 微分预测
                p.diffPredictPid.kp = it.value().value("predictiveKp", p.diffPredictPid.kp);
                p.diffPredictPid.predWeightX = it.value().value("predictivePredict", p.diffPredictPid.predWeightX);
                p.diffPredictPid.predWeightY = it.value().value("predictiveSmooth", p.diffPredictPid.predWeightY);

                p.maxPixels = it.value().value("maxPixels", p.maxPixels);
                p.aimRangePercent = it.value().value("aimRangePercent", it.value().value("effectiveRangePercent", p.aimRangePercent));
                p.dynamicRangeEnabled = it.value().value("dynamicRangeEnabled", p.dynamicRangeEnabled);
                p.dynamicRangeMaxXPercent = it.value().value("dynamicRangeMaxXPercent", p.dynamicRangeMaxXPercent);
                p.dynamicRangeMaxYPercent = it.value().value("dynamicRangeMaxYPercent", p.dynamicRangeMaxYPercent);
                p.dynamicRangeMinXPercent = it.value().value("dynamicRangeMinXPercent", p.dynamicRangeMinXPercent);
                p.dynamicRangeMinYPercent = it.value().value("dynamicRangeMinYPercent", p.dynamicRangeMinYPercent);
                p.dynamicRangeRecoverDelayMs = it.value().value("dynamicRangeRecoverDelayMs", p.dynamicRangeRecoverDelayMs);
                p.targetStickiness = it.value().value("targetStickiness", p.targetStickiness);
                p.targetSwitchCooldownMs = it.value().value("targetSwitchCooldownMs", p.targetSwitchCooldownMs);
                p.targetSwitchLeadPercent = it.value().value("targetSwitchLeadPercent", p.targetSwitchLeadPercent);
                p.preferNearestCrosshair = it.value().value("preferNearestCrosshair", p.preferNearestCrosshair);
                p.maxMissFrames = it.value().value("maxMissFrames", p.maxMissFrames);
                p.keepLockedMiss = it.value().value("keepLockedMiss", p.keepLockedMiss);
                p.minIou = it.value().value("minIou", p.minIou);
                p.maxNormDist = it.value().value("maxNormDist", p.maxNormDist);
                p.trackBackend = std::clamp(it.value().value("trackBackend", p.trackBackend), 0, 1);
                p.refGenerate = it.value().value("refGenerate", p.refGenerate);
                p.refTerminate = it.value().value("refTerminate", p.refTerminate);
                p.refVxNoise = it.value().value("refVxNoise", p.refVxNoise);
                p.refVyNoise = it.value().value("refVyNoise", p.refVyNoise);
                p.refWNoise = it.value().value("refWNoise", p.refWNoise);
                p.refHNoise = it.value().value("refHNoise", p.refHNoise);
                p.refRStd = it.value().value("refRStd", p.refRStd);
                p.lockOnEnabled = it.value().value("lockOnEnabled", p.lockOnEnabled);
                p.lockOnDistance = it.value().value("lockOnDistance", p.lockOnDistance);
                p.lockOnMultiplier = it.value().value("lockOnMultiplier", p.lockOnMultiplier);
                p.debounceEnabled = it.value().value("debounceEnabled", p.debounceEnabled);
                p.debounceSize = it.value().value("debounceSize", p.debounceSize);
                p.subPixelEnabled = it.value().value("subPixelEnabled", p.subPixelEnabled);
                p.trackEnabled = it.value().value("trackEnabled", p.trackEnabled);
                if (it.value().contains("complexPid") && it.value()["complexPid"].is_object()) {
                    const auto& cp = it.value()["complexPid"];
                    loadComplexAxisConfigJson(cp.contains("axisX") ? &cp["axisX"] : nullptr, p.complexPid.axisX, p.complexPid.axisX);
                    loadComplexAxisConfigJson(cp.contains("axisY") ? &cp["axisY"] : nullptr, p.complexPid.axisY, p.complexPid.axisY);
                }
                if (it.value().contains("kalman") && it.value()["kalman"].is_object()) {
                    const auto& kj = it.value()["kalman"];
                    p.kalman.enabled = kj.value("enabled", p.kalman.enabled);
                    p.kalman.processNoise = kj.value("processNoise", p.kalman.processNoise);
                    p.kalman.measureNoise = kj.value("measureNoise", p.kalman.measureNoise);
                    p.kalman.initialCovariance = kj.value("initialCovariance", p.kalman.initialCovariance);
                    p.kalman.maxDtMs = kj.value("maxDtMs", p.kalman.maxDtMs);
                }
                if (it.value().contains("delayComp") && it.value()["delayComp"].is_object()) {
                    const auto& dj = it.value()["delayComp"];
                    p.delayComp.enabled = dj.value("enabled", p.delayComp.enabled);
                    p.delayComp.extraLatencyMs = dj.value("extraLatencyMs", p.delayComp.extraLatencyMs);
                    p.delayComp.queueLatencyWeight = dj.value("queueLatencyWeight", p.delayComp.queueLatencyWeight);
                    p.delayComp.deviceLatencyWeight = dj.value("deviceLatencyWeight", p.delayComp.deviceLatencyWeight);
                    p.delayComp.maxCompensateMs = dj.value("maxCompensateMs", p.delayComp.maxCompensateMs);
                }
                if (it.value().contains("pipeline") && it.value()["pipeline"].is_object()) {
                    const auto& pj = it.value()["pipeline"];
                    p.pipeline.enabled = pj.value("enabled", p.pipeline.enabled);
                    p.pipeline.stage2SleepMs = pj.value("stage2SleepMs", p.pipeline.stage2SleepMs);
                    p.pipeline.stage3SleepMs = pj.value("stage3SleepMs", p.pipeline.stage3SleepMs);
                }
                if (it.value().contains("deadzone") && it.value()["deadzone"].is_object()) {
                    const auto& dz = it.value()["deadzone"];
                    p.deadzone.enabled = dz.value("enabled", p.deadzone.enabled);
                    p.deadzone.mode = dz.value("mode", p.deadzone.mode);
                    p.deadzone.rangePercent = dz.value("rangePercent", p.deadzone.rangePercent);
                    p.deadzone.timeDelayMs = dz.value("timeDelayMs", p.deadzone.timeDelayMs);
                }
                if (it.value().contains("humanize") && it.value()["humanize"].is_object()) {
                    const auto& hz = it.value()["humanize"];
                    p.humanize.enabled = hz.value("enabled", p.humanize.enabled);
                    p.humanize.xOffset = hz.value("xOffset", p.humanize.xOffset);
                    p.humanize.yOffset = hz.value("yOffset", p.humanize.yOffset);
                    p.humanize.durationMs = hz.value("durationMs", p.humanize.durationMs);
                    p.humanize.dualFreq = hz.value("dualFreq", p.humanize.dualFreq);
                    p.humanize.randomJitter = hz.value("randomJitter", p.humanize.randomJitter);
                    p.humanize.shortDistanceStraightPx = hz.value("shortDistanceStraightPx", p.humanize.shortDistanceStraightPx);
                    p.humanize.adaptiveScale = hz.value("adaptiveScale", p.humanize.adaptiveScale);
                }
                c.buttonParams[id] = p;
            }
        }
        ensureButtonParams(c);
        if (c.useUnifiedTriggerParams) {
            for (int tid : {1, 2, 3, 4, 5, 6})
                c.triggerByButton[tid] = c.trigger;
        }

        // 统一/分按键参数一致性收尾：
        // - 统一模式：将当前全局压枪参数同步到全部按键槽，避免切换后出现旧残留。
        // - 分按键模式：将当前主按键槽回灌到全局字段，兼容仍读取全局字段的旧逻辑。
        if (c.useUnifiedRecoilParams) {
            for (int id : {1, 2, 3, 4, 5, 6}) {
                auto& r = c.recoilByButton[id];
                r.plbRecoil = c.plbRecoil;
                r.ballisticRecoilUseFile = c.ballisticRecoilUseFile;
                r.plbRecoilWeaponFile = c.plbRecoilWeaponFile;
                r.simpleRecoilTotalPx = c.simpleRecoilTotalPx;
                r.simpleRecoilStartDelayMs = c.simpleRecoilStartDelayMs;
                r.simpleRecoilStepPx = c.simpleRecoilStepPx;
                r.simpleRecoilOnlyWhenLocked = c.simpleRecoilOnlyWhenLocked;
                r.blockYWhileFiring = c.blockYWhileFiring;
                r.blockYDelayMs = c.blockYDelayMs;
                r.aimXOffsetPx = c.aimXOffsetPx;
            }
        } else {
            syncGlobalRecoilFromButton(c, c.aimButton);
        }

        c.aimRangePercent = std::clamp(c.aimRangePercent, 10, 100);
        c.dynamicRangeMaxXPercent = std::clamp(c.dynamicRangeMaxXPercent, 10, 100);
        c.dynamicRangeMaxYPercent = std::clamp(c.dynamicRangeMaxYPercent, 10, 100);
        c.dynamicRangeMinXPercent = std::clamp(c.dynamicRangeMinXPercent, 1, c.dynamicRangeMaxXPercent);
        c.dynamicRangeMinYPercent = std::clamp(c.dynamicRangeMinYPercent, 1, c.dynamicRangeMaxYPercent);
        c.dynamicRangeRecoverDelayMs = std::clamp(c.dynamicRangeRecoverDelayMs, 0, 5000);
        c.aimDelayMs = std::clamp(c.aimDelayMs, 0, 500);
        c.aimMultiKeyPriorityMode = std::clamp(c.aimMultiKeyPriorityMode, 0, 2);
        c.pidAlgorithm = std::clamp(c.pidAlgorithm, 0, 6);
        c.maxPixels = std::clamp(c.maxPixels, 1, 500);
        c.deadzone.mode = std::clamp(c.deadzone.mode, 0, 1);
        c.deadzone.rangePercent = std::clamp(c.deadzone.rangePercent, 10, 200);
        c.deadzone.timeDelayMs = std::clamp(c.deadzone.timeDelayMs, 0, 1000);
        c.humanize.xOffset = std::clamp(c.humanize.xOffset, -30, 30);
        c.humanize.yOffset = std::clamp(c.humanize.yOffset, -30, 30);
        c.humanize.durationMs = std::clamp(c.humanize.durationMs, 60, 800);
        c.humanize.randomJitter = std::clamp(c.humanize.randomJitter, 0.0f, 1.0f);
        c.humanize.shortDistanceStraightPx = std::clamp(c.humanize.shortDistanceStraightPx, 0, 12);
        c.trigger.fireDelayMs = std::clamp(c.trigger.fireDelayMs, 0, 500);
        c.trigger.fireIntervalMs = std::clamp(c.trigger.fireIntervalMs, 0, 10000);
        c.trigger.triggerScalePercent = std::clamp(c.trigger.triggerScalePercent, 10, 200);
        c.crosshairFinder.scanRadius = std::clamp(c.crosshairFinder.scanRadius, 5, 200);
        c.crosshairFinder.scanRangeX = std::clamp(c.crosshairFinder.scanRangeX, 1, 400);
        c.crosshairFinder.scanRangeYUp = std::clamp(c.crosshairFinder.scanRangeYUp, 1, 400);
        c.crosshairFinder.scanRangeYDown = std::clamp(c.crosshairFinder.scanRangeYDown, 1, 400);
        c.crosshairFinder.pickToleranceH = std::clamp(c.crosshairFinder.pickToleranceH, 0, 180);
        c.crosshairFinder.pickToleranceS = std::clamp(c.crosshairFinder.pickToleranceS, 0, 255);
        c.crosshairFinder.pickToleranceV = std::clamp(c.crosshairFinder.pickToleranceV, 0, 255);
        c.crosshairFinder.smoothFactor = std::clamp(c.crosshairFinder.smoothFactor, 0.0f, 1.0f);
        c.crosshairFinder.minMatchPixels = std::clamp(c.crosshairFinder.minMatchPixels, 1, 100);
        c.useUnifiedTriggerParams = c.useUnifiedTriggerParams;
        c.simpleRecoilTotalPx = std::clamp(c.simpleRecoilTotalPx, 0, 5000);
        c.simpleRecoilStartDelayMs = std::clamp(c.simpleRecoilStartDelayMs, 0, 500);
        c.simpleRecoilStepPx = std::clamp(c.simpleRecoilStepPx, 1, 50);

        for (auto& kv : c.buttonParams) {
            auto& p = kv.second;
            p.pidAlgorithm = std::clamp(p.pidAlgorithm, 0, 6);
            p.deadzone.mode = std::clamp(p.deadzone.mode, 0, 1);
            p.deadzone.rangePercent = std::clamp(p.deadzone.rangePercent, 10, 200);
            p.deadzone.timeDelayMs = std::clamp(p.deadzone.timeDelayMs, 0, 1000);
            p.aimRangePercent = std::clamp(p.aimRangePercent, 10, 100);
            p.dynamicRangeMaxXPercent = std::clamp(p.dynamicRangeMaxXPercent, 10, 100);
            p.dynamicRangeMaxYPercent = std::clamp(p.dynamicRangeMaxYPercent, 10, 100);
            p.dynamicRangeMinXPercent = std::clamp(p.dynamicRangeMinXPercent, 1, p.dynamicRangeMaxXPercent);
            p.dynamicRangeMinYPercent = std::clamp(p.dynamicRangeMinYPercent, 1, p.dynamicRangeMaxYPercent);
            p.dynamicRangeRecoverDelayMs = std::clamp(p.dynamicRangeRecoverDelayMs, 0, 5000);
            p.maxPixels = std::clamp(p.maxPixels, 1, 500);
        }
        for (auto& kv : c.triggerByButton) {
            auto& t = kv.second;
            t.fireDelayMs = std::clamp(t.fireDelayMs, 0, 500);
            t.fireIntervalMs = std::clamp(t.fireIntervalMs, 0, 10000);
            t.triggerScalePercent = std::clamp(t.triggerScalePercent, 10, 200);
        }
        for (auto& kv : c.recoilByButton) {
            auto& r = kv.second;
            r.simpleRecoilTotalPx = std::clamp(r.simpleRecoilTotalPx, 0, 5000);
            r.simpleRecoilStartDelayMs = std::clamp(r.simpleRecoilStartDelayMs, 0, 500);
            r.simpleRecoilStepPx = std::clamp(r.simpleRecoilStepPx, 1, 50);
        }

        std::lock_guard<std::mutex> lk(m_cfgMutex);
        m_cfg = std::move(c);
    } catch (...) {
    }
    syncPlbRecoilFromWeaponFileIfExists();
    if (rewriteLegacyConfig || migratedFromDefaultProfile) saveConfig();
}

void WhizKidPlugin::syncPlbRecoilFromWeaponFileIfExists() {
    try {
        std::string weaponFile;
        {
            std::lock_guard<std::mutex> lk(m_cfgMutex);
            weaponFile = m_cfg.plbRecoilWeaponFile;
        }
        if (weaponFile.empty()) return;
        const fs::path dir = fs::path(m_pluginDir) / "Firearm";
        fs::create_directories(dir);
        const fs::path p = dir / weaponFile;
        if (!fs::exists(p)) return;
        std::ifstream in(p, std::ios::binary);
        if (!in.is_open()) return;
        json j;
        in >> j;
        std::lock_guard<std::mutex> lk(m_cfgMutex);
        applyPlbRecoilFromJson(j, m_cfg.plbRecoil);
    } catch (...) {
    }
}

bool WhizKidPlugin::saveActivePlbRecoilWeaponFile() {
    try {
        WhizConfig snap;
        {
            std::lock_guard<std::mutex> lk(m_cfgMutex);
            snap = m_cfg;
        }
        const fs::path dir = fs::path(m_pluginDir) / "Firearm";
        fs::create_directories(dir);
        if (snap.plbRecoilWeaponFile.empty()) return false;
        const fs::path p = dir / snap.plbRecoilWeaponFile;
        std::ofstream out(p, std::ios::binary);
        if (!out.is_open()) return false;
        out << plbRecoilToStandaloneJson(snap.plbRecoil).dump(2);
        return true;
    } catch (...) {
        return false;
    }
}

bool WhizKidPlugin::loadActivePlbRecoilWeaponFile() {
    try {
        std::string weaponFile;
        {
            std::lock_guard<std::mutex> lk(m_cfgMutex);
            weaponFile = m_cfg.plbRecoilWeaponFile;
        }
        if (weaponFile.empty()) return false;
        const fs::path p = fs::path(m_pluginDir) / "Firearm" / weaponFile;
        if (!fs::exists(p)) return false;
        std::ifstream in(p, std::ios::binary);
        if (!in.is_open()) return false;
        json j;
        in >> j;
        std::lock_guard<std::mutex> lk(m_cfgMutex);
        applyPlbRecoilFromJson(j, m_cfg.plbRecoil);
        return true;
    } catch (...) {
        return false;
    }
}

void WhizKidPlugin::importPlbRecoilFromJsonString(const std::string& s) {
    if (!requireAuthorizedAction("config.import_plb_recoil", false)) return;
    try {
        const json j = json::parse(s);
        std::lock_guard<std::mutex> lk(m_cfgMutex);
        applyPlbRecoilFromJson(j, m_cfg.plbRecoil);
    } catch (...) {
    }
}

std::string WhizKidPlugin::exportPlbRecoilToJsonString() const {
    try {
        std::lock_guard<std::mutex> lk(m_cfgMutex);
        return plbRecoilToStandaloneJson(m_cfg.plbRecoil).dump(2);
    } catch (...) {
        return {};
    }
}

void WhizKidPlugin::saveConfig() {
    if (!requireAuthorizedAction("config.save", false)) return;
    try {
        fs::create_directories(m_configDir);
        WhizConfig c;
        {
            std::lock_guard<std::mutex> lk(m_cfgMutex);
            c = m_cfg;
        }

        json j;
        j["configVersion"] = 2;
        j["aimEnabled"] = c.aimEnabled;
        j["manualModeEnabled"] = c.manualModeEnabled;
        j["manualContinuousAim"] = c.manualContinuousAim;
        j["manualContinuousTrigger"] = c.manualContinuousTrigger;
        j["manualRecoil"] = c.manualRecoil;
        j["manualRequireCrosshairHit"] = c.manualRequireCrosshairHit;
        j["aimButton"] = c.aimButton;
        j["aimButton2"] = c.aimButton2;
        j["aimButton3"] = c.aimButton3;
        j["aimButton4"] = c.aimButton4;
        j["aimButton5"] = c.aimButton5;
        j["aimMultiKeyPriorityMode"] = c.aimMultiKeyPriorityMode;
        j["useUnifiedParams"] = c.useUnifiedParams;
        j["showFov"] = c.showFov;
        j["showCrosshairScanRange"] = c.showCrosshairScanRange;
        j["showCrosshairHitMarker"] = c.showCrosshairHitMarker;
        j["aimRangePercent"] = c.aimRangePercent;
        j["dynamicRangeEnabled"] = c.dynamicRangeEnabled;
        j["dynamicRangeMaxXPercent"] = c.dynamicRangeMaxXPercent;
        j["dynamicRangeMaxYPercent"] = c.dynamicRangeMaxYPercent;
        j["dynamicRangeMinXPercent"] = c.dynamicRangeMinXPercent;
        j["dynamicRangeMinYPercent"] = c.dynamicRangeMinYPercent;
        j["dynamicRangeRecoverDelayMs"] = c.dynamicRangeRecoverDelayMs;
        j["aimDelayMs"] = c.aimDelayMs;
        j["dynamicDelayEnabled"] = c.dynamicDelayEnabled;
        j["pidEnabled"] = c.pidEnabled;
        j["pidAlgorithm"] = c.pidAlgorithm;
        saveComplexAxisConfigJson(j["complexPid"]["axisX"], c.complexPid.axisX);
        saveComplexAxisConfigJson(j["complexPid"]["axisY"], c.complexPid.axisY);
        j["pX"] = c.pX; j["iX"] = c.iX; j["dX"] = c.dX;
        j["pY"] = c.pY; j["iY"] = c.iY; j["dY"] = c.dY;
        j["adaptiveStrength"] = c.adaptiveStrength;
        j["velocityGain"] = c.velocityGain;

        j["dynamicThresholdAutoParams"] = c.dynamicThresholdPid.autoParams;
        j["dynamicThresholdXyIndependent"] = c.dynamicThresholdPid.xyIndependent;
        j["dynamicThresholdKp"] = c.dynamicThresholdPid.kp;
        j["dynamicThresholdKi"] = c.dynamicThresholdPid.ki;
        j["dynamicThresholdKd"] = c.dynamicThresholdPid.kd;
        j["dynamicThresholdSmooth"] = c.dynamicThresholdPid.smooth;
        j["dynamicThresholdSpeedScale"] = c.dynamicThresholdPid.speedScale;
        j["dynamicThresholdHitThreshold"] = c.dynamicThresholdPid.hitThreshold;
        j["dynamicThresholdMinFactor"] = c.dynamicThresholdPid.minFactor;
        j["dynamicThresholdMaxFactor"] = c.dynamicThresholdPid.maxFactor;
        j["dynamicThresholdTransitionSharpness"] = c.dynamicThresholdPid.transitionSharpness;
        j["dynamicThresholdTransitionMidpoint"] = c.dynamicThresholdPid.transitionMidpoint;
        j["dynamicThresholdMinStableFrames"] = c.dynamicThresholdPid.minStableFrames;
        j["dynamicThresholdErrorTolerance"] = c.dynamicThresholdPid.errorTolerance;
        j["dynamicThresholdXKp"] = c.dynamicThresholdPid.xKp;
        j["dynamicThresholdXKi"] = c.dynamicThresholdPid.xKi;
        j["dynamicThresholdXKd"] = c.dynamicThresholdPid.xKd;
        j["dynamicThresholdXSpeedScale"] = c.dynamicThresholdPid.xSpeedScale;
        j["dynamicThresholdXHitThreshold"] = c.dynamicThresholdPid.xHitThreshold;
        j["dynamicThresholdXMinFactor"] = c.dynamicThresholdPid.xMinFactor;
        j["dynamicThresholdXMaxFactor"] = c.dynamicThresholdPid.xMaxFactor;
        j["dynamicThresholdXTransitionSharpness"] = c.dynamicThresholdPid.xTransitionSharpness;
        j["dynamicThresholdXTransitionMidpoint"] = c.dynamicThresholdPid.xTransitionMidpoint;
        j["dynamicThresholdXMinStableFrames"] = c.dynamicThresholdPid.xMinStableFrames;
        j["dynamicThresholdXErrorTolerance"] = c.dynamicThresholdPid.xErrorTolerance;
        j["dynamicThresholdYKp"] = c.dynamicThresholdPid.yKp;
        j["dynamicThresholdYKi"] = c.dynamicThresholdPid.yKi;
        j["dynamicThresholdYKd"] = c.dynamicThresholdPid.yKd;
        j["dynamicThresholdYSpeedScale"] = c.dynamicThresholdPid.ySpeedScale;
        j["dynamicThresholdYHitThreshold"] = c.dynamicThresholdPid.yHitThreshold;
        j["dynamicThresholdYMinFactor"] = c.dynamicThresholdPid.yMinFactor;
        j["dynamicThresholdYMaxFactor"] = c.dynamicThresholdPid.yMaxFactor;
        j["dynamicThresholdYTransitionSharpness"] = c.dynamicThresholdPid.yTransitionSharpness;
        j["dynamicThresholdYTransitionMidpoint"] = c.dynamicThresholdPid.yTransitionMidpoint;
        j["dynamicThresholdYMinStableFrames"] = c.dynamicThresholdPid.yMinStableFrames;
        j["dynamicThresholdYErrorTolerance"] = c.dynamicThresholdPid.yErrorTolerance;

        j["diffPredictAutoParams"] = c.diffPredictPid.autoParams;
        j["diffPredictKp"] = c.diffPredictPid.kp;
        j["diffPredictKi"] = c.diffPredictPid.ki;
        j["diffPredictKd"] = c.diffPredictPid.kd;
        j["diffPredictWeightX"] = c.diffPredictPid.predWeightX;
        j["diffPredictWeightY"] = c.diffPredictPid.predWeightY;
        j["diffPredictInitScale"] = c.diffPredictPid.initScale;
        j["diffPredictRampTime"] = c.diffPredictPid.rampTime;
        j["diffPredictOutputMax"] = c.diffPredictPid.outputMax;
        j["diffPredictIMax"] = c.diffPredictPid.iMax;
        j["diffPredictDMax"] = c.diffPredictPid.dMax;
        j["diffPredictAlphaVel"] = c.diffPredictPid.alphaVel;
        j["diffPredictAlphaAcc"] = c.diffPredictPid.alphaAcc;
        j["diffPredictMaxVel"] = c.diffPredictPid.maxVel;
        j["diffPredictMaxAcc"] = c.diffPredictPid.maxAcc;

        // 锁死PID（V2PID锁死模式复刻）
        j["lockPidSyncXY"] = c.lockPid.syncXY;
        j["lockPidXKp"] = c.lockPid.axisX.kp;
        j["lockPidXKi"] = c.lockPid.axisX.ki;
        j["lockPidXKd"] = c.lockPid.axisX.kd;
        j["lockPidXPredict"] = c.lockPid.axisX.predict;
        j["lockPidXRate"] = c.lockPid.axisX.rate;
        j["lockPidYKp"] = c.lockPid.axisY.kp;
        j["lockPidYKi"] = c.lockPid.axisY.ki;
        j["lockPidYKd"] = c.lockPid.axisY.kd;
        j["lockPidYPredict"] = c.lockPid.axisY.predict;
        j["lockPidYRate"] = c.lockPid.axisY.rate;

        j["lockPidXKpLimit"] = c.lockPid.baseX.kpLimit;
        j["lockPidXKiLimit"] = c.lockPid.baseX.kiLimit;
        j["lockPidXKdLimit"] = c.lockPid.baseX.kdLimit;
        j["lockPidXLimit"] = c.lockPid.baseX.limit;
        j["lockPidXKiRate"] = c.lockPid.baseX.kiRate;
        j["lockPidXKiDeadband"] = c.lockPid.baseX.kiDeadband;

        j["lockPidYKpLimit"] = c.lockPid.baseY.kpLimit;
        j["lockPidYKiLimit"] = c.lockPid.baseY.kiLimit;
        j["lockPidYKdLimit"] = c.lockPid.baseY.kdLimit;
        j["lockPidYLimit"] = c.lockPid.baseY.limit;
        j["lockPidYKiRate"] = c.lockPid.baseY.kiRate;
        j["lockPidYKiDeadband"] = c.lockPid.baseY.kiDeadband;

        // Axiom 控制器（默认关闭）
        j["axiomPidEnabled"] = c.axiomPid.enabled;
        j["axiomPidKpX"] = c.axiomPid.kpX;
        j["axiomPidKiX"] = c.axiomPid.kiX;
        j["axiomPidKdX"] = c.axiomPid.kdX;
        j["axiomPidKpY"] = c.axiomPid.kpY;
        j["axiomPidKiY"] = c.axiomPid.kiY;
        j["axiomPidKdY"] = c.axiomPid.kdY;
        j["axiomPidIntegralClampX"] = c.axiomPid.integralClampX;
        j["axiomPidIntegralClampY"] = c.axiomPid.integralClampY;
        j["axiomPidDynamicKpEnabled"] = c.axiomPid.dynamicKpEnabled;
        j["axiomPidDynamicKpStrength"] = c.axiomPid.dynamicKpStrength;
        j["axiomPidYAxisZeroEnabled"] = c.axiomPid.yAxisZeroEnabled;
        j["axiomPidYAxisZeroDelaySec"] = c.axiomPid.yAxisZeroDelaySec;

        j["openPidKpX"] = c.openSourcePid.kpX;
        j["openPidKiX"] = c.openSourcePid.kiX;
        j["openPidKdX"] = c.openSourcePid.kdX;
        j["openPidKpY"] = c.openSourcePid.kpY;
        j["openPidKiY"] = c.openSourcePid.kiY;
        j["openPidKdY"] = c.openSourcePid.kdY;
        j["openPidOutputLimit"] = c.openSourcePid.outputLimit;
        j["openPidIntegralLimit"] = c.openSourcePid.integralLimit;
        j["openPidDeadZone"] = c.openSourcePid.deadZone;
        j["openPidIntegralDeadzone"] = c.openSourcePid.integralDeadzone;
        j["openPidIntegralGainThreshold"] = c.openSourcePid.integralGainThreshold;
        j["openPidIntegralGainRate"] = c.openSourcePid.integralGainRate;

        // 兼容旧字段：便于回滚版本读取
        j["predictiveKp"] = c.diffPredictPid.kp;
        j["predictivePredict"] = c.diffPredictPid.predWeightX;
        j["predictiveSmooth"] = c.diffPredictPid.predWeightY;

        j["maxPixels"] = c.maxPixels;
        j["targetStickiness"] = c.targetStickiness;
        j["lockOnEnabled"] = c.lockOnEnabled;
        j["lockOnDistance"] = c.lockOnDistance;
        j["lockOnMultiplier"] = c.lockOnMultiplier;
        j["debounceEnabled"] = c.debounceEnabled;
        j["debounceSize"] = c.debounceSize;
        j["subPixelEnabled"] = c.subPixelEnabled;
        j["kalman"] = {
            {"enabled", c.kalman.enabled},
            {"processNoise", c.kalman.processNoise},
            {"measureNoise", c.kalman.measureNoise},
            {"initialCovariance", c.kalman.initialCovariance},
            {"maxDtMs", c.kalman.maxDtMs}
        };
        j["delayComp"] = {
            {"enabled", c.delayComp.enabled},
            {"extraLatencyMs", c.delayComp.extraLatencyMs},
            {"queueLatencyWeight", c.delayComp.queueLatencyWeight},
            {"deviceLatencyWeight", c.delayComp.deviceLatencyWeight},
            {"maxCompensateMs", c.delayComp.maxCompensateMs}
        };
        j["pipeline"] = {
            {"enabled", c.pipeline.enabled},
            {"stage2SleepMs", c.pipeline.stage2SleepMs},
            {"stage3SleepMs", c.pipeline.stage3SleepMs}
        };

        j["deadzone"] = {
            {"enabled", c.deadzone.enabled},
            {"mode", c.deadzone.mode},
            {"rangePercent", c.deadzone.rangePercent},
            {"timeDelayMs", c.deadzone.timeDelayMs}
        };
        j["humanize"] = {
            {"enabled", c.humanize.enabled},
            {"xOffset", c.humanize.xOffset},
            {"yOffset", c.humanize.yOffset},
            {"durationMs", c.humanize.durationMs},
            {"dualFreq", c.humanize.dualFreq},
            {"randomJitter", c.humanize.randomJitter},
            {"shortDistanceStraightPx", c.humanize.shortDistanceStraightPx},
            {"adaptiveScale", c.humanize.adaptiveScale}
        };
        j["autoCaptureEnabled"] = c.autoCaptureEnabled;
        j["autoCaptureDelayMs"] = c.autoCaptureDelayMs;
        j["autoCaptureCropSize"] = c.autoCaptureCropSize;
        j["autoCaptureDir"] = c.autoCaptureDir;
        j["autoCaptureClassIds"] = json::array();
        for (int cid : c.autoCaptureClassIds) j["autoCaptureClassIds"].push_back(cid);
        j["autoCaptureClassIds"] = json::array();
        for (int cid : c.autoCaptureClassIds) j["autoCaptureClassIds"].push_back(cid);
        j["crosshairEnabled"] = c.crosshairFinder.enabled;
        j["crosshairScanRadius"] = c.crosshairFinder.scanRadius;
        j["crosshairScanRangeX"] = c.crosshairFinder.scanRangeX;
        j["crosshairScanRangeYUp"] = c.crosshairFinder.scanRangeYUp;
        j["crosshairScanRangeYDown"] = c.crosshairFinder.scanRangeYDown;
        j["crosshairPickToleranceH"] = c.crosshairFinder.pickToleranceH;
        j["crosshairPickToleranceS"] = c.crosshairFinder.pickToleranceS;
        j["crosshairPickToleranceV"] = c.crosshairFinder.pickToleranceV;
        j["crosshairUseAsAimCenter"] = c.crosshairFinder.useAsAimCenter;
        j["crosshairSmoothFactor"] = c.crosshairFinder.smoothFactor;
        j["crosshairMinMatchPixels"] = c.crosshairFinder.minMatchPixels;
        j["crosshairScopeCheckEnabled"] = c.crosshairFinder.scopeCheckEnabled;

        j["priorityClassId"] = c.priorityClassId;
        j["priorityYMin"] = c.priorityYMin;
        j["priorityYMax"] = c.priorityYMax;
        j["priorityMinConf"] = c.priorityMinConf;
        j["lagClassId"] = c.lagClassId;
        j["lagYMin"] = c.lagYMin;
        j["lagYMax"] = c.lagYMax;
        j["lagMinConf"] = c.lagMinConf;
        j["otherClassId"] = c.otherClassId;
        j["otherYMin"] = c.otherYMin;
        j["otherYMax"] = c.otherYMax;
        j["otherMinConf"] = c.otherMinConf;
        j["headFreezeMs"] = c.headFreezeMs;
        j["deviceType"] = WhizDeviceToString(c.deviceType);
        j["serialPort"] = c.serialPort;
        j["baudRate"] = c.baudRate;
        j["makcuUpgrade4MBaud"] = c.makcuUpgrade4MBaud;
        j["netHost"] = c.netHost;
        j["netPort"] = c.netPort;
        j["netUuid"] = c.netUuid;
        j["dhzHost"] = c.dhzHost;
        j["dhzPort"] = c.dhzPort;
        j["dhzRandom"] = c.dhzRandom;
        j["plbRecoil"] = nlohmann::json::object();
        j["plbRecoil"]["enabled"] = c.plbRecoil.enabled;
        saveIntVectorToJson(j["plbRecoil"], "recoilX", c.plbRecoil.recoilX);
        saveIntVectorToJson(j["plbRecoil"], "recoilY", c.plbRecoil.recoilY);
        saveIntVectorToJson(j["plbRecoil"], "recoilMs", c.plbRecoil.recoilMs);
        j["plbRecoilWeaponFile"] = c.plbRecoilWeaponFile;
        j["ballisticRecoilUseFile"] = c.ballisticRecoilUseFile;
        j["simpleRecoilTotalPx"] = c.simpleRecoilTotalPx;
        j["simpleRecoilStartDelayMs"] = c.simpleRecoilStartDelayMs;
        j["simpleRecoilStepPx"] = c.simpleRecoilStepPx;
        j["simpleRecoilOnlyWhenLocked"] = c.simpleRecoilOnlyWhenLocked;
        j["blockYWhileFiring"] = c.blockYWhileFiring;
        j["blockYDelayMs"] = c.blockYDelayMs;
        j["aimXOffsetPx"] = c.aimXOffsetPx;
        j["trigger"] = {
            {"enabled", c.trigger.enabled},
            {"showRange", c.trigger.showRange},
            {"fireDelayMs", c.trigger.fireDelayMs},
            {"fireIntervalMs", c.trigger.fireIntervalMs},
            {"triggerScalePercent", c.trigger.triggerScalePercent},
            {"dynamicDelayEnabled", c.trigger.dynamicDelayEnabled},
            {"holdMode", c.trigger.holdMode},
            {"autoStopOnLost", c.trigger.autoStopOnLost}
        };
        j["useUnifiedTriggerParams"] = c.useUnifiedTriggerParams;
        j["triggerUnifiedSlotEnabled"] = json::array();
        for (int i = 0; i < 5; ++i) j["triggerUnifiedSlotEnabled"].push_back(c.triggerUnifiedSlotEnabled[i]);
        j["useUnifiedRecoilParams"] = c.useUnifiedRecoilParams;
        j["useUnifiedMacroParams"] = c.useUnifiedMacroParams;
        j["triggerByButton"] = json::object();
        for (const auto& kv : c.triggerByButton) {
            const auto& t = kv.second;
            j["triggerByButton"][std::to_string(kv.first)] = {
                {"enabled", t.enabled},
                {"showRange", t.showRange},
                {"fireDelayMs", t.fireDelayMs},
                {"fireIntervalMs", t.fireIntervalMs},
                {"triggerScalePercent", t.triggerScalePercent},
                {"dynamicDelayEnabled", t.dynamicDelayEnabled},
                {"holdMode", t.holdMode},
                {"autoStopOnLost", t.autoStopOnLost}
            };
        }
        j["recoilByButton"] = json::object();
        for (const auto& kv : c.recoilByButton) {
            const auto& r = kv.second;
            json rj;
            rj["ballisticRecoilUseFile"] = r.ballisticRecoilUseFile;
            rj["plbRecoilWeaponFile"] = r.plbRecoilWeaponFile;
            rj["simpleRecoilTotalPx"] = r.simpleRecoilTotalPx;
            rj["simpleRecoilStartDelayMs"] = r.simpleRecoilStartDelayMs;
            rj["simpleRecoilStepPx"] = r.simpleRecoilStepPx;
            rj["simpleRecoilOnlyWhenLocked"] = r.simpleRecoilOnlyWhenLocked;
            rj["blockYWhileFiring"] = r.blockYWhileFiring;
            rj["blockYDelayMs"] = r.blockYDelayMs;
            rj["aimXOffsetPx"] = r.aimXOffsetPx;
            rj["plbRecoil"] = plbRecoilToStandaloneJson(r.plbRecoil);
            j["recoilByButton"][std::to_string(kv.first)] = std::move(rj);
        }
        j["macroByButton"] = json::object();
        for (const auto& kv : c.macroByButton) {
            const auto& m = kv.second;
            json mj = {
                {"flashEnabled", m.flashEnabled},
                {"flashHeightPx", m.flashHeightPx},
                {"flashVk", m.flashVk},
                {"flashFilterByClass", m.flashFilterByClass},
                {"stopEnabled", m.stopEnabled},
                {"adsEnabled", m.adsEnabled},
                {"flashDodgeEnabled", m.flashDodgeEnabled},
                {"flashGrenadeClass", m.flashGrenadeClass},
                {"flashDodgeMovePixels", m.flashDodgeMovePixels},
                {"flashDodgeWaitTime", m.flashDodgeWaitTime},
                {"flashDodgeConf", m.flashDodgeConf},
                {"flashDodgeDirectionMode", m.flashDodgeDirectionMode},
                {"flashDodgeReturnDelayMs", m.flashDodgeReturnDelayMs},
                {"flashClassIds", json::array()}
            };
            for (int id : m.flashClassIds) mj["flashClassIds"].push_back(id);
            j["macroByButton"][std::to_string(kv.first)] = std::move(mj);
        }
        j["macro"] = {
            {"flashEnabled", c.macro.flashEnabled},
            {"flashHeightPx", c.macro.flashHeightPx},
            {"flashVk", c.macro.flashVk},
            {"flashFilterByClass", c.macro.flashFilterByClass},
            {"stopEnabled", c.macro.stopEnabled},
            {"adsEnabled", c.macro.adsEnabled},
            {"flashDodgeEnabled", c.macro.flashDodgeEnabled},
            {"flashGrenadeClass", c.macro.flashGrenadeClass},
            {"flashDodgeMovePixels", c.macro.flashDodgeMovePixels},
            {"flashDodgeWaitTime", c.macro.flashDodgeWaitTime},
            {"flashDodgeConf", c.macro.flashDodgeConf},
            {"flashDodgeDirectionMode", c.macro.flashDodgeDirectionMode},
            {"flashDodgeReturnDelayMs", c.macro.flashDodgeReturnDelayMs},
            {"flashClassIds", json::array()}
        };
        for (int id : c.macro.flashClassIds)
            j["macro"]["flashClassIds"].push_back(id);

        j["plbTrack"] = {
            {"enabled", c.plbTrack.enabled},
            {"trackBackend", c.plbTrack.trackBackend},
            {"targetSwitchCooldownMs", c.plbTrack.targetSwitchCooldownMs},
            {"targetSwitchLeadPercent", c.plbTrack.targetSwitchLeadPercent},
            {"preferNearestCrosshair", c.plbTrack.preferNearestCrosshair},
            {"maxMissFrames", c.plbTrack.maxMissFrames},
            {"keepLockedMiss", c.plbTrack.keepLockedMiss},
            {"minIou", c.plbTrack.minIou},
            {"maxNormDist", c.plbTrack.maxNormDist},
            {"scoreBlend", c.plbTrack.scoreBlend},
            {"minScoreFactor", c.plbTrack.minScoreFactor},
            {"refGenerate", c.plbTrack.refGenerate},
            {"refTerminate", c.plbTrack.refTerminate},
            {"refVxNoise", c.plbTrack.refVxNoise},
            {"refVyNoise", c.plbTrack.refVyNoise},
            {"refWNoise", c.plbTrack.refWNoise},
            {"refHNoise", c.plbTrack.refHNoise},
            {"refRStd", c.plbTrack.refRStd}
        };
        j["uiWindowPosSaved"] = c.uiWindowPosSaved;
        j["uiWindowPosX"] = c.uiWindowPosX;
        j["uiWindowPosY"] = c.uiWindowPosY;

        // 会员本地缓存：可选“记住登录（本机）”；开启时用 DPAPI 存储。
        j["licenseRememberLocal"] = m_licenseRememberLocal;
        j["licenseKeyInputEnc"] = m_licenseRememberLocal ? dpapiProtectToBase64(m_licenseKeyInput) : std::string();
        j["licenseTokenEnc"] = m_licenseRememberLocal ? dpapiProtectToBase64(m_licenseToken) : std::string();
        // 兼容旧字段：不再明文落盘
        j["licenseKeyInput"] = "";
        j["licenseToken"] = "";
        j["licenseExpireText"] = m_licenseExpireText;
        j["licensePlanTypeLabel"] = m_licensePlanTypeLabel;
        j["licenseApiBaseUrl"] = m_licenseApiBaseUrl;
        j["licenseApiOnlineMode"] = m_licenseApiOnlineMode;

        j["currentModelName"] = c.currentModelName;
        j["modelClassConfigs"] = json::object();
        for (const auto& modelPair : c.modelClassConfigs) {
            json cls = json::object();
            for (const auto& classPair : modelPair.second) {
                const auto& cc = classPair.second;
                cls[std::to_string(classPair.first)] = {
                    {"classId", cc.classId},
                    {"className", cc.className},
                    {"enabled", cc.enabled},
                    {"priority", cc.priority},
                    {"enableForButton1", cc.enableForButton1},
                    {"enableForButton2", cc.enableForButton2},
                    {"enableForButton3", cc.enableForButton3},
                    {"enableForButton4", cc.enableForButton4},
                    {"enableForButton5", cc.enableForButton5}
                };
            }
            j["modelClassConfigs"][modelPair.first] = std::move(cls);
        }
        j["buttonParams"] = json::object();
        for (const auto& bp : c.buttonParams) {
            const auto& p = bp.second;
            json bpj;
            bpj["pidEnabled"] = p.pidEnabled;
            bpj["pX"] = p.pX;
            bpj["iX"] = p.iX;
            bpj["dX"] = p.dX;
            bpj["pY"] = p.pY;
            bpj["iY"] = p.iY;
            bpj["dY"] = p.dY;
            bpj["adaptiveStrength"] = p.adaptiveStrength;
            bpj["velocityGain"] = p.velocityGain;

            bpj["dynamicThresholdAutoParams"] = p.dynamicThresholdPid.autoParams;
            bpj["dynamicThresholdXyIndependent"] = p.dynamicThresholdPid.xyIndependent;
            bpj["dynamicThresholdKp"] = p.dynamicThresholdPid.kp;
            bpj["dynamicThresholdKi"] = p.dynamicThresholdPid.ki;
            bpj["dynamicThresholdKd"] = p.dynamicThresholdPid.kd;
            bpj["dynamicThresholdSmooth"] = p.dynamicThresholdPid.smooth;
            bpj["dynamicThresholdSpeedScale"] = p.dynamicThresholdPid.speedScale;
            bpj["dynamicThresholdHitThreshold"] = p.dynamicThresholdPid.hitThreshold;
            bpj["dynamicThresholdMinFactor"] = p.dynamicThresholdPid.minFactor;
            bpj["dynamicThresholdMaxFactor"] = p.dynamicThresholdPid.maxFactor;
            bpj["dynamicThresholdTransitionSharpness"] = p.dynamicThresholdPid.transitionSharpness;
            bpj["dynamicThresholdTransitionMidpoint"] = p.dynamicThresholdPid.transitionMidpoint;
            bpj["dynamicThresholdMinStableFrames"] = p.dynamicThresholdPid.minStableFrames;
            bpj["dynamicThresholdErrorTolerance"] = p.dynamicThresholdPid.errorTolerance;
            bpj["dynamicThresholdXKp"] = p.dynamicThresholdPid.xKp;
            bpj["dynamicThresholdXKi"] = p.dynamicThresholdPid.xKi;
            bpj["dynamicThresholdXKd"] = p.dynamicThresholdPid.xKd;
            bpj["dynamicThresholdXSpeedScale"] = p.dynamicThresholdPid.xSpeedScale;
            bpj["dynamicThresholdXHitThreshold"] = p.dynamicThresholdPid.xHitThreshold;
            bpj["dynamicThresholdXMinFactor"] = p.dynamicThresholdPid.xMinFactor;
            bpj["dynamicThresholdXMaxFactor"] = p.dynamicThresholdPid.xMaxFactor;
            bpj["dynamicThresholdXTransitionSharpness"] = p.dynamicThresholdPid.xTransitionSharpness;
            bpj["dynamicThresholdXTransitionMidpoint"] = p.dynamicThresholdPid.xTransitionMidpoint;
            bpj["dynamicThresholdXMinStableFrames"] = p.dynamicThresholdPid.xMinStableFrames;
            bpj["dynamicThresholdXErrorTolerance"] = p.dynamicThresholdPid.xErrorTolerance;
            bpj["dynamicThresholdYKp"] = p.dynamicThresholdPid.yKp;
            bpj["dynamicThresholdYKi"] = p.dynamicThresholdPid.yKi;
            bpj["dynamicThresholdYKd"] = p.dynamicThresholdPid.yKd;
            bpj["dynamicThresholdYSpeedScale"] = p.dynamicThresholdPid.ySpeedScale;
            bpj["dynamicThresholdYHitThreshold"] = p.dynamicThresholdPid.yHitThreshold;
            bpj["dynamicThresholdYMinFactor"] = p.dynamicThresholdPid.yMinFactor;
            bpj["dynamicThresholdYMaxFactor"] = p.dynamicThresholdPid.yMaxFactor;
            bpj["dynamicThresholdYTransitionSharpness"] = p.dynamicThresholdPid.yTransitionSharpness;
            bpj["dynamicThresholdYTransitionMidpoint"] = p.dynamicThresholdPid.yTransitionMidpoint;
            bpj["dynamicThresholdYMinStableFrames"] = p.dynamicThresholdPid.yMinStableFrames;
            bpj["dynamicThresholdYErrorTolerance"] = p.dynamicThresholdPid.yErrorTolerance;

            bpj["diffPredictAutoParams"] = p.diffPredictPid.autoParams;
            bpj["diffPredictKp"] = p.diffPredictPid.kp;
            bpj["diffPredictKi"] = p.diffPredictPid.ki;
            bpj["diffPredictKd"] = p.diffPredictPid.kd;
            bpj["diffPredictWeightX"] = p.diffPredictPid.predWeightX;
            bpj["diffPredictWeightY"] = p.diffPredictPid.predWeightY;
            bpj["diffPredictInitScale"] = p.diffPredictPid.initScale;
            bpj["diffPredictRampTime"] = p.diffPredictPid.rampTime;
            bpj["diffPredictOutputMax"] = p.diffPredictPid.outputMax;
            bpj["diffPredictIMax"] = p.diffPredictPid.iMax;
            bpj["diffPredictDMax"] = p.diffPredictPid.dMax;
            bpj["diffPredictAlphaVel"] = p.diffPredictPid.alphaVel;
            bpj["diffPredictAlphaAcc"] = p.diffPredictPid.alphaAcc;
            bpj["diffPredictMaxVel"] = p.diffPredictPid.maxVel;
            bpj["diffPredictMaxAcc"] = p.diffPredictPid.maxAcc;

            // 锁死PID（V2PID锁死模式复刻）
            bpj["lockPidSyncXY"] = p.lockPid.syncXY;
            bpj["lockPidXKp"] = p.lockPid.axisX.kp;
            bpj["lockPidXKi"] = p.lockPid.axisX.ki;
            bpj["lockPidXKd"] = p.lockPid.axisX.kd;
            bpj["lockPidXPredict"] = p.lockPid.axisX.predict;
            bpj["lockPidXRate"] = p.lockPid.axisX.rate;
            bpj["lockPidYKp"] = p.lockPid.axisY.kp;
            bpj["lockPidYKi"] = p.lockPid.axisY.ki;
            bpj["lockPidYKd"] = p.lockPid.axisY.kd;
            bpj["lockPidYPredict"] = p.lockPid.axisY.predict;
            bpj["lockPidYRate"] = p.lockPid.axisY.rate;

            bpj["lockPidXKpLimit"] = p.lockPid.baseX.kpLimit;
            bpj["lockPidXKiLimit"] = p.lockPid.baseX.kiLimit;
            bpj["lockPidXKdLimit"] = p.lockPid.baseX.kdLimit;
            bpj["lockPidXLimit"] = p.lockPid.baseX.limit;
            bpj["lockPidXKiRate"] = p.lockPid.baseX.kiRate;
            bpj["lockPidXKiDeadband"] = p.lockPid.baseX.kiDeadband;

            bpj["lockPidYKpLimit"] = p.lockPid.baseY.kpLimit;
            bpj["lockPidYKiLimit"] = p.lockPid.baseY.kiLimit;
            bpj["lockPidYKdLimit"] = p.lockPid.baseY.kdLimit;
            bpj["lockPidYLimit"] = p.lockPid.baseY.limit;
            bpj["lockPidYKiRate"] = p.lockPid.baseY.kiRate;
            bpj["lockPidYKiDeadband"] = p.lockPid.baseY.kiDeadband;

            // Axiom 控制器（默认关闭）
            bpj["axiomPidEnabled"] = p.axiomPid.enabled;
            bpj["axiomPidKpX"] = p.axiomPid.kpX;
            bpj["axiomPidKiX"] = p.axiomPid.kiX;
            bpj["axiomPidKdX"] = p.axiomPid.kdX;
            bpj["axiomPidKpY"] = p.axiomPid.kpY;
            bpj["axiomPidKiY"] = p.axiomPid.kiY;
            bpj["axiomPidKdY"] = p.axiomPid.kdY;
            bpj["axiomPidIntegralClampX"] = p.axiomPid.integralClampX;
            bpj["axiomPidIntegralClampY"] = p.axiomPid.integralClampY;
            bpj["axiomPidDynamicKpEnabled"] = p.axiomPid.dynamicKpEnabled;
            bpj["axiomPidDynamicKpStrength"] = p.axiomPid.dynamicKpStrength;
            bpj["axiomPidYAxisZeroEnabled"] = p.axiomPid.yAxisZeroEnabled;
            bpj["axiomPidYAxisZeroDelaySec"] = p.axiomPid.yAxisZeroDelaySec;

            bpj["openPidKpX"] = p.openSourcePid.kpX;
            bpj["openPidKiX"] = p.openSourcePid.kiX;
            bpj["openPidKdX"] = p.openSourcePid.kdX;
            bpj["openPidKpY"] = p.openSourcePid.kpY;
            bpj["openPidKiY"] = p.openSourcePid.kiY;
            bpj["openPidKdY"] = p.openSourcePid.kdY;
            bpj["openPidOutputLimit"] = p.openSourcePid.outputLimit;
            bpj["openPidIntegralLimit"] = p.openSourcePid.integralLimit;
            bpj["openPidDeadZone"] = p.openSourcePid.deadZone;
            bpj["openPidIntegralDeadzone"] = p.openSourcePid.integralDeadzone;
            bpj["openPidIntegralGainThreshold"] = p.openSourcePid.integralGainThreshold;
            bpj["openPidIntegralGainRate"] = p.openSourcePid.integralGainRate;

            // 兼容旧字段：便于回滚版本读取
            bpj["predictiveKp"] = p.diffPredictPid.kp;
            bpj["predictivePredict"] = p.diffPredictPid.predWeightX;
            bpj["predictiveSmooth"] = p.diffPredictPid.predWeightY;

            bpj["maxPixels"] = p.maxPixels;
            bpj["aimRangePercent"] = p.aimRangePercent;
            bpj["dynamicRangeEnabled"] = p.dynamicRangeEnabled;
            bpj["dynamicRangeMaxXPercent"] = p.dynamicRangeMaxXPercent;
            bpj["dynamicRangeMaxYPercent"] = p.dynamicRangeMaxYPercent;
            bpj["dynamicRangeMinXPercent"] = p.dynamicRangeMinXPercent;
            bpj["dynamicRangeMinYPercent"] = p.dynamicRangeMinYPercent;
            bpj["dynamicRangeRecoverDelayMs"] = p.dynamicRangeRecoverDelayMs;
            bpj["targetStickiness"] = p.targetStickiness;
            bpj["targetSwitchCooldownMs"] = p.targetSwitchCooldownMs;
            bpj["targetSwitchLeadPercent"] = p.targetSwitchLeadPercent;
            bpj["preferNearestCrosshair"] = p.preferNearestCrosshair;
            bpj["maxMissFrames"] = p.maxMissFrames;
            bpj["keepLockedMiss"] = p.keepLockedMiss;
            bpj["minIou"] = p.minIou;
            bpj["maxNormDist"] = p.maxNormDist;
            bpj["trackBackend"] = p.trackBackend;
            bpj["refGenerate"] = p.refGenerate;
            bpj["refTerminate"] = p.refTerminate;
            bpj["refVxNoise"] = p.refVxNoise;
            bpj["refVyNoise"] = p.refVyNoise;
            bpj["refWNoise"] = p.refWNoise;
            bpj["refHNoise"] = p.refHNoise;
            bpj["refRStd"] = p.refRStd;
            bpj["lockOnEnabled"] = p.lockOnEnabled;
            bpj["lockOnDistance"] = p.lockOnDistance;
            bpj["lockOnMultiplier"] = p.lockOnMultiplier;
            bpj["debounceEnabled"] = p.debounceEnabled;
            bpj["debounceSize"] = p.debounceSize;
            bpj["subPixelEnabled"] = p.subPixelEnabled;
            bpj["trackEnabled"] = p.trackEnabled;
            saveComplexAxisConfigJson(bpj["complexPid"]["axisX"], p.complexPid.axisX);
            saveComplexAxisConfigJson(bpj["complexPid"]["axisY"], p.complexPid.axisY);
            bpj["kalman"] = {
                {"enabled", p.kalman.enabled},
                {"processNoise", p.kalman.processNoise},
                {"measureNoise", p.kalman.measureNoise},
                {"initialCovariance", p.kalman.initialCovariance},
                {"maxDtMs", p.kalman.maxDtMs}
            };
            bpj["delayComp"] = {
                {"enabled", p.delayComp.enabled},
                {"extraLatencyMs", p.delayComp.extraLatencyMs},
                {"queueLatencyWeight", p.delayComp.queueLatencyWeight},
                {"deviceLatencyWeight", p.delayComp.deviceLatencyWeight},
                {"maxCompensateMs", p.delayComp.maxCompensateMs}
            };
            bpj["pipeline"] = {
                {"enabled", p.pipeline.enabled},
                {"stage2SleepMs", p.pipeline.stage2SleepMs},
                {"stage3SleepMs", p.pipeline.stage3SleepMs}
            };
            bpj["deadzone"] = {
                {"enabled", p.deadzone.enabled},
                {"mode", p.deadzone.mode},
                {"rangePercent", p.deadzone.rangePercent},
                {"timeDelayMs", p.deadzone.timeDelayMs}
            };
            bpj["humanize"] = {
                {"enabled", p.humanize.enabled},
                {"xOffset", p.humanize.xOffset},
                {"yOffset", p.humanize.yOffset},
                {"durationMs", p.humanize.durationMs},
                {"dualFreq", p.humanize.dualFreq},
                {"randomJitter", p.humanize.randomJitter},
                {"shortDistanceStraightPx", p.humanize.shortDistanceStraightPx},
                {"adaptiveScale", p.humanize.adaptiveScale}
            };
            bpj["pidAlgorithm"] = p.pidAlgorithm;
            j["buttonParams"][std::to_string(bp.first)] = std::move(bpj);
        }

        j["crosshairSegments"] = json::array();
        for (const auto& s : c.crosshairFinder.segments) {
            j["crosshairSegments"].push_back({
                {"name", s.name},
                {"enabled", s.enabled},
                {"hMin", s.hMin}, {"hMax", s.hMax},
                {"sMin", s.sMin}, {"sMax", s.sMax},
                {"vMin", s.vMin}, {"vMax", s.vMax}
            });
        }

        // 保存前做一次一致性收敛，确保写盘后的 unified/non-unified 切换可预测。
        if (c.useUnifiedRecoilParams) {
            for (int id : {1, 2, 3, 4, 5, 6}) {
                auto& r = c.recoilByButton[id];
                r.plbRecoil = c.plbRecoil;
                r.ballisticRecoilUseFile = c.ballisticRecoilUseFile;
                r.plbRecoilWeaponFile = c.plbRecoilWeaponFile;
                r.simpleRecoilTotalPx = c.simpleRecoilTotalPx;
                r.simpleRecoilStartDelayMs = c.simpleRecoilStartDelayMs;
                r.simpleRecoilStepPx = c.simpleRecoilStepPx;
                r.simpleRecoilOnlyWhenLocked = c.simpleRecoilOnlyWhenLocked;
                r.blockYWhileFiring = c.blockYWhileFiring;
                r.blockYDelayMs = c.blockYDelayMs;
                r.aimXOffsetPx = c.aimXOffsetPx;
            }
        } else {
            syncGlobalRecoilFromButton(c, c.aimButton);
        }

        std::ofstream out(m_configPath, std::ios::binary);
        out << j.dump(4);
    } catch (...) {
    }
}

void WhizKidPlugin::saveConfigAs(const std::string& name) {
    if (!requireAuthorizedAction("config.save_as", false)) return;
    if (name.empty()) return;
    m_currentConfigName = name;
    m_configPath = m_configDir + "\\" + name + ".ini";
    saveConfig();
    refreshConfigList();
}

void WhizKidPlugin::loadConfigByName(const std::string& name) {
    if (!requireAuthorizedAction("config.load_by_name", false)) return;
    if (name.empty()) return;

    // 单点补丁：切换配置时保持当前授权态，避免“加载配置后跳会员页”。
    const bool prevVerified = m_licenseVerified;
    const bool prevBlocked = m_licenseBlocked;
    const bool prevUiLocked = m_licenseUiLocked;
    const std::string prevToken = m_licenseToken;
    const std::string prevExpire = m_licenseExpireText;
    const std::string prevPlanLabel = m_licensePlanTypeLabel;
    const std::string prevStatus = m_licenseStatusText;

    m_currentConfigName = name;
    m_configPath = m_configDir + "\\" + name + ".ini";
    loadConfig();

    m_licenseVerified = prevVerified;
    m_licenseBlocked = prevBlocked;
    m_licenseUiLocked = prevUiLocked;
    m_licenseToken = prevToken;
    m_licenseExpireText = prevExpire;
    m_licensePlanTypeLabel = prevPlanLabel;
    m_licenseStatusText = prevStatus;

    if (m_pipeline) m_pipeline->reset();
}

void WhizKidPlugin::deleteConfigByName(const std::string& name) {
    if (!requireAuthorizedAction("config.delete_by_name", false)) return;
    if (name.empty() || name == "main") return;
    try {
        const std::string pathIni = m_configDir + "\\" + name + ".ini";
        const std::string pathJson = m_configDir + "\\" + name + ".json";
        if (fs::exists(pathIni)) fs::remove(pathIni);
        if (fs::exists(pathJson)) fs::remove(pathJson);
        refreshConfigList();
        if (m_currentConfigName == name) loadConfigByName("main");
    } catch (...) {
    }
}
