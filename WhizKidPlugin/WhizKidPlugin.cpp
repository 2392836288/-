#define NOMINMAX
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <cstdio>
#include <cstring>
#include <utility>
#include <sstream>
#include <iomanip>
#include <ctime>
#include <mutex>
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "crypt32.lib")

#include "WhizKid.h"

ImGuiContext* g_whizImguiContext = nullptr;

namespace {
static constexpr unsigned char kObfXorKey = 0x5A;

static std::string decodeObfAscii(const unsigned char* data, size_t len) {
    std::string out;
    out.resize(len);
    for (size_t i = 0; i < len; ++i) out[i] = static_cast<char>(data[i] ^ kObfXorKey);
    return out;
}

static std::string decodeObfAsciiInterleaved(const unsigned char* evenData, size_t evenLen,
    const unsigned char* oddData, size_t oddLen) {
    std::string out;
    out.resize(evenLen + oddLen);
    size_t ei = 0, oi = 0;
    for (size_t i = 0; i < out.size(); ++i) {
        const unsigned char b = (i % 2 == 0) ? evenData[ei++] : oddData[oi++];
        out[i] = static_cast<char>(b ^ kObfXorKey);
    }
    return out;
}

static std::wstring decodeObfWideAscii(const unsigned char* data, size_t len) {
    std::wstring out;
    out.resize(len);
    for (size_t i = 0; i < len; ++i) out[i] = static_cast<wchar_t>(data[i] ^ kObfXorKey);
    return out;
}

static const wchar_t* kActivatePath() {
    static const unsigned char enc[] = {0x75,0x36,0x33,0x39,0x3f,0x34,0x29,0x3f,0x75,0x3b,0x39,0x2e,0x33,0x2c,0x3b,0x2e,0x3f};
    static const std::wstring s = decodeObfWideAscii(enc, sizeof(enc));
    return s.c_str();
}

static const wchar_t* kValidatePath() {
    static const unsigned char enc[] = {0x75,0x36,0x33,0x39,0x3f,0x34,0x29,0x3f,0x75,0x2c,0x3b,0x36,0x33,0x3e,0x3b,0x2e,0x3f};
    static const std::wstring s = decodeObfWideAscii(enc, sizeof(enc));
    return s.c_str();
}

static const wchar_t* kHeartbeatPath() {
    static const unsigned char enc[] = {0x75,0x36,0x33,0x39,0x3f,0x34,0x29,0x3f,0x75,0x32,0x3f,0x3b,0x28,0x2e,0x38,0x3f,0x3b,0x2e};
    static const std::wstring s = decodeObfWideAscii(enc, sizeof(enc));
    return s.c_str();
}

static const wchar_t* kClientVersion() {
    static const unsigned char enc[] = {0x6b,0x74,0x6a,0x74,0x6a};
    static const std::wstring s = decodeObfWideAscii(enc, sizeof(enc));
    return s.c_str();
}

static const wchar_t* kClientId() {
    static const unsigned char enc[] = {0x2d,0x32,0x33,0x20,0x31,0x33,0x3e,0x77,0x2a,0x36,0x2f,0x3d,0x33,0x34};
    static const std::wstring s = decodeObfWideAscii(enc, sizeof(enc));
    return s.c_str();
}

static std::string buildTransientSignSecret() {
    static const unsigned char evenEnc[] = {0x2d,0x33,0x31,0x3e,0x36,0x39,0x36,0x3e,0x2c,0x29,0x39,0x3f,0x5,0x3f,0x36,0x39,0x5,0x34,0x2a,0x35};
    static const unsigned char oddEnc[] = {0x32,0x20,0x33,0x5,0x35,0x3b,0x5,0x3f,0x5,0x3f,0x28,0x2e,0x28,0x2a,0x3b,0x3f,0x35,0x5,0x28,0x3e};
    return decodeObfAsciiInterleaved(evenEnc, sizeof(evenEnc), oddEnc, sizeof(oddEnc));
}

static const std::string& defaultLicenseApiBaseUrl() {
    static const unsigned char enc[] = {0x32,0x2e,0x2e,0x2a,0x60,0x75,0x75,0x3b,0x2a,0x33,0x74,0x2d,0x32,0x33,0x20,0x31,0x33,0x3e,0x74,0x35,0x34,0x36,0x33,0x34,0x3f};
    static const std::string s = decodeObfAscii(enc, sizeof(enc));
    return s;
}

static const std::string& deviceIdPrefix() {
    static const unsigned char enc[] = {0x2d,0x32,0x33,0x20,0x31,0x33,0x3e,0x60};
    static const std::string s = decodeObfAscii(enc, sizeof(enc));
    return s;
}

static const std::string& deviceIdHmacKey() {
    static const unsigned char enc[] = {0x2d,0x32,0x33,0x20,0x31,0x33,0x3e,0x77,0x3e,0x3f,0x2c,0x33,0x39,0x3f,0x77,0x3c,0x2a};
    static const std::string s = decodeObfAscii(enc, sizeof(enc));
    return s;
}

static std::string hmacSha256Hex(const std::string& key, const std::string& data);

static long long unixTimeSeconds() {
    return static_cast<long long>(std::time(nullptr));
}

static std::string genNonce() {
    static thread_local std::mt19937_64 rng{ std::random_device{}() };
    std::uniform_int_distribution<unsigned long long> dist;
    std::ostringstream oss;
    oss << std::hex << dist(rng) << dist(rng);
    return oss.str();
}

static std::string localDeviceId() {
    char nameBuf[256] = {};
    DWORD n = static_cast<DWORD>(sizeof(nameBuf));
    std::string machine = "unknown";
    if (GetComputerNameA(nameBuf, &n) && n > 0) {
        machine.assign(nameBuf, nameBuf + n);
    }
    const std::string raw = deviceIdPrefix() + machine;
    const std::string fp = hmacSha256Hex(deviceIdHmacKey(), raw);
    return fp.empty() ? machine : fp;
}

static std::wstring utf8ToWide(const std::string& s) {
    if (s.empty()) return std::wstring();
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return std::wstring();
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), n);
    return out;
}

static std::string wideToUtf8(const std::wstring& s) {
    if (s.empty()) return std::string();
    const int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return std::string();
    std::string out(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), n, nullptr, nullptr);
    return out;
}

static void secureClearString(std::string& s) {
    volatile char* p = s.empty() ? nullptr : &s[0];
    for (size_t i = 0; p && i < s.size(); ++i) p[i] = 0;
    s.clear();
}

static std::string toHex(const unsigned char* data, size_t len) {
    std::ostringstream oss;
    oss << std::hex << std::setfill('0');
    for (size_t i = 0; i < len; ++i) oss << std::setw(2) << static_cast<int>(data[i]);
    return oss.str();
}

static std::string sha256Hex(const std::string& data) {
    BCRYPT_ALG_HANDLE hAlg = nullptr;
    BCRYPT_HASH_HANDLE hHash = nullptr;
    DWORD cbData = 0;
    DWORD cbHashObject = 0;
    DWORD cbHash = 0;

    if (BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0) {
        return std::string();
    }
    if (BCryptGetProperty(hAlg, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&cbHashObject), sizeof(cbHashObject), &cbData, 0) != 0) {
        BCryptCloseAlgorithmProvider(hAlg, 0);
        return std::string();
    }
    if (BCryptGetProperty(hAlg, BCRYPT_HASH_LENGTH, reinterpret_cast<PUCHAR>(&cbHash), sizeof(cbHash), &cbData, 0) != 0) {
        BCryptCloseAlgorithmProvider(hAlg, 0);
        return std::string();
    }

    std::vector<unsigned char> hashObject(cbHashObject);
    std::vector<unsigned char> hash(cbHash);

    if (BCryptCreateHash(hAlg, &hHash, hashObject.data(), cbHashObject, nullptr, 0, 0) != 0) {
        BCryptCloseAlgorithmProvider(hAlg, 0);
        return std::string();
    }

    if (BCryptHashData(hHash, reinterpret_cast<PUCHAR>(const_cast<char*>(data.data())), static_cast<ULONG>(data.size()), 0) != 0 ||
        BCryptFinishHash(hHash, hash.data(), cbHash, 0) != 0) {
        BCryptDestroyHash(hHash);
        BCryptCloseAlgorithmProvider(hAlg, 0);
        return std::string();
    }

    BCryptDestroyHash(hHash);
    BCryptCloseAlgorithmProvider(hAlg, 0);
    return toHex(hash.data(), hash.size());
}

static std::string hmacSha256Hex(const std::string& key, const std::string& data) {
    BCRYPT_ALG_HANDLE hAlg = nullptr;
    BCRYPT_HASH_HANDLE hHash = nullptr;
    DWORD cbData = 0;
    DWORD cbHashObject = 0;
    DWORD cbHash = 0;

    if (BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG) != 0) {
        return std::string();
    }
    if (BCryptGetProperty(hAlg, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&cbHashObject), sizeof(cbHashObject), &cbData, 0) != 0) {
        BCryptCloseAlgorithmProvider(hAlg, 0);
        return std::string();
    }
    if (BCryptGetProperty(hAlg, BCRYPT_HASH_LENGTH, reinterpret_cast<PUCHAR>(&cbHash), sizeof(cbHash), &cbData, 0) != 0) {
        BCryptCloseAlgorithmProvider(hAlg, 0);
        return std::string();
    }

    std::vector<unsigned char> hashObject(cbHashObject);
    std::vector<unsigned char> hash(cbHash);

    if (BCryptCreateHash(hAlg, &hHash, hashObject.data(), cbHashObject,
        reinterpret_cast<PUCHAR>(const_cast<char*>(key.data())), static_cast<ULONG>(key.size()), 0) != 0) {
        BCryptCloseAlgorithmProvider(hAlg, 0);
        return std::string();
    }

    if (BCryptHashData(hHash, reinterpret_cast<PUCHAR>(const_cast<char*>(data.data())), static_cast<ULONG>(data.size()), 0) != 0 ||
        BCryptFinishHash(hHash, hash.data(), cbHash, 0) != 0) {
        BCryptDestroyHash(hHash);
        BCryptCloseAlgorithmProvider(hAlg, 0);
        return std::string();
    }

    BCryptDestroyHash(hHash);
    BCryptCloseAlgorithmProvider(hAlg, 0);
    return toHex(hash.data(), hash.size());
}

static std::string toLowerCopy(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

static std::string translateApiText(const std::string& code, const std::string& text) {
    const std::string c = toLowerCopy(code);
    const std::string t = toLowerCopy(text);

    if (c == "ok") return "成功";
    if (c == "sign_missing" || t.find("missing sign") != std::string::npos) return "签名缺失，请检查客户端版本";
    if (c == "sign_invalid" || t.find("invalid signature") != std::string::npos) return "签名无效，请联系客服更新客户端";
    if (c == "sign_expired" || t.find("timestamp out of window") != std::string::npos) return "请求已过期，请重试";
    if (c == "replay_attack" || t.find("nonce already used") != std::string::npos) return "请求重复，请稍后再试";
    if (c == "not_found" || t.find("card not found") != std::string::npos) return "卡密不存在";
    if (t.find("device mismatch") != std::string::npos) return "该卡密已绑定其他设备";
    if (c == "card_banned" || t.find("banned") != std::string::npos) return "该卡密已被封禁";
    if (c == "card_expired" || t.find("expired") != std::string::npos) return "该卡密已过期";
    if (c == "too_many_login_failures") return "失败次数过多，请稍后重试";
    if (c == "admin_unauthorized") return "管理员登录已失效，请重新登录";
    if (c == "forbidden" || t.find("permission denied") != std::string::npos) return "无权限执行该操作";

    if (!text.empty()) return text;
    if (!code.empty()) return code;
    return "服务端拒绝";
}

static std::string trimAsciiWs(std::string s) {
    while (!s.empty() && static_cast<unsigned char>(s.front()) <= ' ') s.erase(s.begin());
    while (!s.empty() && static_cast<unsigned char>(s.back()) <= ' ') s.pop_back();
    return s;
}

static std::string asciiLower(std::string s) {
    for (char& c : s) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return s;
}

static std::string formatLicensePlanTypeLabel(std::string code) {
    code = asciiLower(trimAsciiWs(std::move(code)));
    if (code == "day") return "日卡";
    if (code == "month") return "月卡";
    if (code == "quarter") return "季卡";
    if (code == "year") return "年卡";
    if (code == "lifetime") return "永久卡";
    if (code.empty()) return "-";
    return code;
}

static bool parseApiResponse(const std::string& body, std::string* token, std::string* expireAt, std::string* reason, std::string* planTypeOut = nullptr) {
    try {
        const auto j = nlohmann::json::parse(body);

        const std::string code = j.value("code", std::string(""));
        const std::string message = j.value("message", std::string(""));
        const bool okByCode = (code == "OK");
        const bool okByFlag = j.value("ok", false);
        const bool ok = okByCode || okByFlag;

        if (!ok) {
            std::string rs = j.value("reason", std::string(""));
            if (rs.empty()) rs = message;
            if (reason) *reason = translateApiText(code, rs);
            return false;
        }

        if (token) {
            if (j.contains("token") && j["token"].is_string()) *token = j["token"].get<std::string>();
            else if (j.contains("data") && j["data"].is_object() && j["data"].contains("token") && j["data"]["token"].is_string()) {
                *token = j["data"]["token"].get<std::string>();
            }
        }

        if (expireAt) {
            std::string exp = j.value("expireAt", std::string(""));
            if (exp.empty() && j.contains("expiresAt") && j["expiresAt"].is_string()) exp = j["expiresAt"].get<std::string>();
            if (exp.empty() && j.contains("expires_at") && j["expires_at"].is_string()) exp = j["expires_at"].get<std::string>();
            if (exp.empty() && j.contains("expire_at") && j["expire_at"].is_string()) exp = j["expire_at"].get<std::string>();
            if (exp.empty() && j.contains("data") && j["data"].is_object()) {
                const auto& d = j["data"];
                if (d.contains("expireAt") && d["expireAt"].is_string()) exp = d["expireAt"].get<std::string>();
                else if (d.contains("expiresAt") && d["expiresAt"].is_string()) exp = d["expiresAt"].get<std::string>();
                else if (d.contains("expires_at") && d["expires_at"].is_string()) exp = d["expires_at"].get<std::string>();
                else if (d.contains("expire_at") && d["expire_at"].is_string()) exp = d["expire_at"].get<std::string>();
            }
            *expireAt = exp.empty() ? "-" : exp;
        }

        if (planTypeOut) {
            planTypeOut->clear();
            auto pickPlanString = [](const nlohmann::json& node) -> std::string {
                if (!node.is_object()) return {};
                if (node.contains("planType") && node["planType"].is_string()) return node["planType"].get<std::string>();
                if (node.contains("plan_type") && node["plan_type"].is_string()) return node["plan_type"].get<std::string>();
                return {};
            };
            std::string pt = pickPlanString(j);
            if (pt.empty() && j.contains("data") && j["data"].is_object()) pt = pickPlanString(j["data"]);
            *planTypeOut = std::move(pt);
        }

        if (reason) *reason = translateApiText(code, message);
        return true;
    }
    catch (...) {
        if (reason) *reason = "响应解析失败";
        return false;
    }
}

static std::string mapHttpError(DWORD statusCode, const std::string& body) {
    if (!body.empty()) {
        try {
            const auto j = nlohmann::json::parse(body);
            const std::string code = j.value("code", std::string(""));
            std::string msg = j.value("reason", std::string(""));
            if (msg.empty()) msg = j.value("message", std::string(""));
            return translateApiText(code, msg);
        } catch (...) {}
    }

    if (statusCode == 401) return "签名校验失败";
    if (statusCode == 403) return "卡密不可用或设备不匹配";
    if (statusCode == 404) return "接口不存在";
    if (statusCode == 408) return "请求超时";
    if (statusCode == 429) return "请求过于频繁";
    if (statusCode >= 500) return "服务端异常";
    return "HTTP状态异常";
}

static std::string sanitizeLicenseUiReason(std::string reason) {
    if (reason.empty()) return "授权校验失败";
    const auto has = [&](const char* s) { return reason.find(s) != std::string::npos; };
    if (has("封禁") || has("BANNED") || has("banned")) return "授权已封禁";
    if (has("过期") || has("EXPIRED") || has("expired")) return "授权已过期";
    if (has("device") || has("设备") || has("mismatch") || has("MISMATCH")) return "设备不匹配，请联系客服处理";
    if (has("timeout") || has("网络") || has("请求失败") || has("连接")) return "网络异常，请稍后重试";
    if (has("SIGN_") || has("TOKEN_") || has("AUTH_") || has("signature") || has("token")) return "授权校验失败，请更新客户端后重试";
    return "授权校验失败";
}

static bool whizLikelyDebugged() {
    if (IsDebuggerPresent()) return true;
    BOOL remoteDebugger = FALSE;
    CheckRemoteDebuggerPresent(GetCurrentProcess(), &remoteDebugger);
    return remoteDebugger == TRUE;
}

static bool whizLicenseGateDenied() {
    static std::mutex gateMutex;
    static std::chrono::steady_clock::time_point nextProbeAt{};
    static std::chrono::steady_clock::time_point denyUntil{};
    static int suspiciousStreak = 0;
    static thread_local std::mt19937 rng{
        static_cast<unsigned int>(GetTickCount64() ^ (static_cast<unsigned long long>(GetCurrentProcessId()) << 16) ^ GetCurrentThreadId())
    };

    const auto now = std::chrono::steady_clock::now();
    std::lock_guard<std::mutex> lk(gateMutex);

    if (denyUntil.time_since_epoch().count() != 0 && now < denyUntil) {
        return true;
    }

    bool shouldProbe = false;
    if (nextProbeAt.time_since_epoch().count() == 0 || now >= nextProbeAt) {
        shouldProbe = true;
    }
    if (!shouldProbe) return false;

    std::uniform_int_distribution<int> nextProbeMsDist(900, 2600);
    nextProbeAt = now + std::chrono::milliseconds(nextProbeMsDist(rng));

    if (!whizLikelyDebugged()) {
        if (suspiciousStreak > 0) --suspiciousStreak;
        if (suspiciousStreak == 0) denyUntil = std::chrono::steady_clock::time_point{};
        return false;
    }

    suspiciousStreak = std::min(suspiciousStreak + 1, 6);
    std::uniform_int_distribution<int> jitterMsDist(120, 420);
    const int backoffMs = suspiciousStreak * 600 + jitterMsDist(rng);
    denyUntil = now + std::chrono::milliseconds(backoffMs);
    return true;
}

enum class WhizLicenseOp {
    Activate = 0,
    Validate = 1,
    Heartbeat = 2
};

static bool whizRunLicensePrecheck(WhizLicenseOp op, bool onlineMode, bool hasCardKey, bool hasToken, bool isAuthorized, std::string* reason) {
    int state = 0;
    for (;;) {
        switch (state) {
        case 0:
            state = whizLicenseGateDenied() ? 100 : 1;
            break;
        case 1:
            state = onlineMode ? 2 : 101;
            break;
        case 2:
            if (op == WhizLicenseOp::Activate) state = hasCardKey ? 10 : 102;
            else if (op == WhizLicenseOp::Validate) state = hasToken ? 10 : 103;
            else state = isAuthorized ? 3 : 104;
            break;
        case 3:
            state = hasToken ? 10 : 105;
            break;
        case 10:
            return true;
        case 100:
            if (reason) *reason = "环境校验中，请稍后重试";
            return false;
        case 101:
            if (reason) *reason = "在线授权已关闭";
            return false;
        case 102:
            if (reason) *reason = "卡密为空";
            return false;
        case 103:
            if (reason) *reason = "未登录";
            return false;
        case 104:
            if (reason) *reason = "未授权";
            return false;
        case 105:
            if (reason) *reason = "Token缺失";
            return false;
        default:
            if (reason) *reason = "授权检查失败";
            return false;
        }
    }
}

static std::string buildSignedBody(const nlohmann::json& payload) {
    return payload.dump();
}

static nlohmann::json decorateLicensePayload(const nlohmann::json& payload) {
    nlohmann::json out = payload;

    // 兼容优先：保留服务端当前必需字段，同时增加别名与一次性噪声字段，抬高静态模板复用成本。
    const std::string salt = genNonce();
    out["wk_s"] = salt.substr(0, std::min<size_t>(salt.size(), 16));
    out["wk_n"] = std::to_string((GetTickCount64() ^ static_cast<unsigned long long>(GetCurrentProcessId())) & 0xFFFFFFFFULL);

    if (payload.contains("clientId")) out["cid"] = payload["clientId"];
    if (payload.contains("clientVersion")) out["cv"] = payload["clientVersion"];
    if (payload.contains("deviceId")) out["did"] = payload["deviceId"];
    if (payload.contains("cardKey")) out["ck"] = payload["cardKey"];
    if (payload.contains("token")) out["tk"] = payload["token"];
    return out;
}

static bool parseBaseUrl(const std::string& baseUrl, std::wstring* host, INTERNET_PORT* port, bool* secure) {
    if (!host || !port || !secure) return false;
    std::string url = baseUrl;
    if (url.empty()) return false;

    bool isHttps = true;
    std::string left;
    if (url.rfind("https://", 0) == 0) {
        isHttps = true;
        left = url.substr(8);
    } else if (url.rfind("http://", 0) == 0) {
        isHttps = false;
        left = url.substr(7);
    } else {
        left = url;
    }

    const auto slashPos = left.find('/');
    if (slashPos != std::string::npos) left = left.substr(0, slashPos);
    if (left.empty()) return false;

    std::string hostPart = left;
    INTERNET_PORT parsedPort = isHttps ? INTERNET_DEFAULT_HTTPS_PORT : INTERNET_DEFAULT_HTTP_PORT;
    const auto colonPos = left.rfind(':');
    if (colonPos != std::string::npos && colonPos + 1 < left.size()) {
        hostPart = left.substr(0, colonPos);
        try {
            parsedPort = static_cast<INTERNET_PORT>(std::stoi(left.substr(colonPos + 1)));
        } catch (...) {
            return false;
        }
    }
    if (hostPart.empty()) return false;

    *host = utf8ToWide(hostPart);
    *port = parsedPort;
    *secure = isHttps;
    return !host->empty();
}

struct WhizHttpSendArgs {
    HINTERNET request = nullptr;
    LPCWSTR headers = nullptr;
    DWORD headersLen = 0;
    LPVOID body = nullptr;
    DWORD bodyLen = 0;
};

static bool whizHttpDispatchSend(const WhizHttpSendArgs& a) {
    using SendFn = BOOL(WINAPI*)(HINTERNET, LPCWSTR, DWORD, LPVOID, DWORD, DWORD, DWORD_PTR);
    static SendFn fn = &WinHttpSendRequest;
    return fn && fn(a.request, a.headers, a.headersLen, a.body, a.bodyLen, a.bodyLen, 0) == TRUE;
}

static bool whizHttpDispatchReceive(HINTERNET request) {
    using RecvFn = BOOL(WINAPI*)(HINTERNET, LPVOID);
    static RecvFn fn = &WinHttpReceiveResponse;
    return fn && fn(request, nullptr) == TRUE;
}

static bool httpPostJsonSigned(const std::string& baseUrl, const wchar_t* path, const std::string& body, const std::string& signSecret, std::string* response, std::string* errMsg, int timeoutMs = 4000, const std::string* bearerToken = nullptr, bool sendLegacySignHeaders = true) {
    std::wstring host;
    INTERNET_PORT port = INTERNET_DEFAULT_HTTPS_PORT;
    bool secure = true;
    if (!parseBaseUrl(baseUrl, &host, &port, &secure)) {
        if (errMsg) *errMsg = "无效API地址";
        return false;
    }

    HINTERNET hSession = WinHttpOpen(L"WhizKidPlugin/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) {
        if (errMsg) *errMsg = "WinHTTP会话失败";
        return false;
    }

    WinHttpSetTimeouts(hSession, timeoutMs, timeoutMs, timeoutMs, timeoutMs);

    HINTERNET hConnect = WinHttpConnect(hSession, host.c_str(), port, 0);
    if (!hConnect) {
        if (errMsg) *errMsg = "连接服务失败";
        WinHttpCloseHandle(hSession);
        return false;
    }

    const DWORD reqFlags = secure ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"POST", path,
        nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, reqFlags);
    if (!hRequest) {
        if (errMsg) *errMsg = "创建请求失败";
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return false;
    }

    std::wstring headers = L"Content-Type: application/json\r\n";
    if (bearerToken && !bearerToken->empty()) {
        headers += L"Authorization: Bearer " + utf8ToWide(*bearerToken) + L"\r\n";
    }
    if (sendLegacySignHeaders) {
        std::string ts = std::to_string(unixTimeSeconds());
        std::string nonce = genNonce();
        std::string pathUtf8 = wideToUtf8(path ? std::wstring(path) : std::wstring());
        std::string bodyHash = sha256Hex(body);
        std::string signBase = std::string("POST\n") + pathUtf8 + "\n" + ts + "\n" + nonce + "\n" + bodyHash;
        std::string sign = hmacSha256Hex(signSecret, signBase);
        headers += L"x-ts: " + utf8ToWide(ts) + L"\r\n";
        headers += L"x-nonce: " + utf8ToWide(nonce) + L"\r\n";
        headers += L"x-sign: " + utf8ToWide(sign) + L"\r\n";
        secureClearString(sign);
        secureClearString(signBase);
        secureClearString(bodyHash);
        secureClearString(pathUtf8);
        secureClearString(nonce);
        secureClearString(ts);
    }

    WhizHttpSendArgs sendArgs;
    sendArgs.request = hRequest;
    sendArgs.headers = headers.c_str();
    sendArgs.headersLen = static_cast<DWORD>(-1L);
    sendArgs.body = (LPVOID)body.data();
    sendArgs.bodyLen = static_cast<DWORD>(body.size());
    BOOL ok = whizHttpDispatchSend(sendArgs) ? TRUE : FALSE;
    if (!ok) {
        const DWORD ec = GetLastError();
        if (errMsg) *errMsg = "请求发送失败(send), code=" + std::to_string(ec);
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return false;
    }
    if (!whizHttpDispatchReceive(hRequest)) {
        const DWORD ec = GetLastError();
        if (errMsg) *errMsg = "请求发送失败(receive), code=" + std::to_string(ec);
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return false;
    }

    DWORD statusCode = 0;
    DWORD statusSize = sizeof(statusCode);
    WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
        WINHTTP_HEADER_NAME_BY_INDEX, &statusCode, &statusSize, WINHTTP_NO_HEADER_INDEX);

    std::string resp;
    for (;;) {
        DWORD avail = 0;
        if (!WinHttpQueryDataAvailable(hRequest, &avail)) break;
        if (avail == 0) break;
        std::string chunk(avail, '\0');
        DWORD read = 0;
        if (!WinHttpReadData(hRequest, chunk.data(), avail, &read)) break;
        chunk.resize(read);
        resp += chunk;
    }

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);

    if (response) *response = resp;
    if (statusCode < 200 || statusCode >= 300) {
        if (errMsg) *errMsg = mapHttpError(statusCode, resp);
        return false;
    }
    return true;
}
}

bool WhizKidPlugin::isLicenseAuthorized() const {
    return m_licenseVerified && !m_licenseBlocked;
}

bool WhizKidPlugin::canAccessCoreUi() const {
    // 容错：只要免责声明已同意、未封禁且本地仍有 token，就允许留在功能页，避免短暂校验抖动导致跳会员页。
    const bool softAuthorized = m_disclaimerAccepted && !m_licenseBlocked && (!m_licenseToken.empty() || m_licenseVerified);
    return softAuthorized;
}

bool WhizKidPlugin::canRunCoreFeatures() const {
    // 不让授权状态直接影响插件启停，避免宿主在短暂鉴权抖动时触发 onDisable。
    // 具体功能仍由各处 requireAuthorizedAction/canAccessCoreUi 进行细粒度拦截。
    return m_enabled.load();
}

bool WhizKidPlugin::requireAuthorizedAction(const char* source, bool forceLockOnFail) {
    // 配置加载/删除场景允许先执行，避免“点加载就被门禁拦回会员页”造成死循环体验。
    if (source && (std::strcmp(source, "ui.config") == 0 || std::strcmp(source, "config.load_by_name") == 0 || std::strcmp(source, "config.delete_by_name") == 0)) {
        return true;
    }

    if (canAccessCoreUi()) {
        return true;
    }

    // 懒校验：已录入卡密/Token但本地状态未恢复时，先尝试一次在线校验，避免用户一点击就被强制跳回会员页。
    if (m_disclaimerAccepted && !m_licenseBlocked && !m_licenseVerified && m_licenseApiOnlineMode && !m_licenseToken.empty()) {
        std::string rs;
        if (validateLicenseCached(&rs)) {
            markLicenseVerified(m_licenseToken, m_licenseExpireText);
            updateLicenseHeartbeatStamp();
            return true;
        }
    }

    std::string reason = "未授权";
    if (!m_disclaimerAccepted) reason = "请先同意免责声明";
    else if (m_licenseBlocked) reason = "授权已封禁";
    else if (!m_licenseVerified) reason = "会员未激活或已失效";

    m_licenseStatusText = reason;
    m_showStandaloneWindow = true;
    m_uiMinimized = false;

    if (forceLockOnFail) {
        forceLicenseLock(reason.c_str());
    }

    return false;
}

bool WhizKidPlugin::activateLicense(const std::string& cardKey, std::string* reason) {
    if (!whizRunLicensePrecheck(WhizLicenseOp::Activate, m_licenseApiOnlineMode, !cardKey.empty(), !m_licenseToken.empty(), isLicenseAuthorized(), reason)) {
        return false;
    }
    {
        std::lock_guard<std::mutex> lk(m_licenseMutex);
        const auto now = std::chrono::steady_clock::now();
        if (m_licenseLastActivateAttemptAt.time_since_epoch().count() != 0 &&
            std::chrono::duration_cast<std::chrono::milliseconds>(now - m_licenseLastActivateAttemptAt).count() < 800) {
            if (reason) *reason = "操作过快，请稍后再试";
            return false;
        }
        m_licenseLastActivateAttemptAt = now;
    }

    nlohmann::json payload = {
        {"clientId", wideToUtf8(kClientId())},
        {"clientVersion", wideToUtf8(kClientVersion())},
        {"deviceId", localDeviceId()},
        {"cardKey", cardKey}
    };
    const std::string req = buildSignedBody(decorateLicensePayload(payload));
    if (req.empty()) {
        if (reason) *reason = "签名失败";
        return false;
    }

    std::string resp;
    std::string err;
    bool ok = false;
    // 冷启动/间歇性 DNS 或 TLS 握手失败时，WinHttpConnect 可能偶发失败；退避重试可明显降低「连接服务失败」误报。
    constexpr int kActivateAttempts = 5;
    for (int i = 0; i < kActivateAttempts && !ok; ++i) {
        if (i > 0) {
            Sleep(static_cast<DWORD>(250 + i * 200));
        }
        std::string transientSecret = buildTransientSignSecret();
        ok = httpPostJsonSigned(m_licenseApiBaseUrl, kActivatePath(), req, transientSecret, &resp, &err, 4500 + i * 1000);
        secureClearString(transientSecret);
    }
    if (!ok) {
        if (reason) *reason = err.empty() ? "激活请求失败" : err;
        return false;
    }

    std::string token;
    std::string expire;
    std::string planRaw;
    std::string rs;
    if (!parseApiResponse(resp, &token, &expire, &rs, &planRaw)) {
        if (reason) *reason = rs.empty() ? "激活失败" : rs;
        return false;
    }
    if (token.empty()) {
        if (reason) *reason = "激活失败: 未返回token";
        return false;
    }
    m_licenseToken = token;
    m_licenseExpireText = expire.empty() ? "-" : expire;
    m_licensePlanTypeLabel = planRaw.empty() ? "-" : formatLicensePlanTypeLabel(planRaw);
    m_licenseLastValidateAt = std::chrono::steady_clock::now();
    return true;
}

bool WhizKidPlugin::validateLicenseCached(std::string* reason) {
    if (!whizRunLicensePrecheck(WhizLicenseOp::Validate, m_licenseApiOnlineMode, false, !m_licenseToken.empty(), isLicenseAuthorized(), reason)) {
        return false;
    }
    {
        std::lock_guard<std::mutex> lk(m_licenseMutex);
        const auto now = std::chrono::steady_clock::now();
        if (m_licenseLastValidateAttemptAt.time_since_epoch().count() != 0 &&
            std::chrono::duration_cast<std::chrono::milliseconds>(now - m_licenseLastValidateAttemptAt).count() < 500) {
            if (reason) *reason = "校验过于频繁，请稍后重试";
            return false;
        }
        m_licenseLastValidateAttemptAt = now;
    }

    nlohmann::json payload = {
        {"clientId", wideToUtf8(kClientId())},
        {"clientVersion", wideToUtf8(kClientVersion())},
        {"deviceId", localDeviceId()},
        {"token", m_licenseToken}
    };
    const std::string req = buildSignedBody(decorateLicensePayload(payload));
    if (req.empty()) {
        if (reason) *reason = "签名失败";
        return false;
    }

    std::string resp;
    std::string err;
    bool ok = false;
    constexpr int kValidateAttempts = 5;
    for (int i = 0; i < kValidateAttempts && !ok; ++i) {
        if (i > 0) {
            Sleep(static_cast<DWORD>(250 + i * 200));
        }
        ok = httpPostJsonSigned(m_licenseApiBaseUrl, kValidatePath(), req, std::string(), &resp, &err, 4500 + i * 1000, &m_licenseToken, false);
    }
    if (!ok) {
        if (reason) *reason = err.empty() ? "校验请求失败" : err;
        return false;
    }

    std::string token;
    std::string expire;
    std::string planRaw;
    std::string rs;
    if (!parseApiResponse(resp, &token, &expire, &rs, &planRaw)) {
        if (reason) *reason = rs.empty() ? "校验失败" : rs;
        return false;
    }

    if (!token.empty()) m_licenseToken = token;
    m_licenseExpireText = expire.empty() ? "-" : expire;
    if (!planRaw.empty()) m_licensePlanTypeLabel = formatLicensePlanTypeLabel(planRaw);
    m_licenseLastValidateAt = std::chrono::steady_clock::now();
    return true;
}

bool WhizKidPlugin::heartbeatLicense(std::string* reason) {
    if (!whizRunLicensePrecheck(WhizLicenseOp::Heartbeat, m_licenseApiOnlineMode, false, !m_licenseToken.empty(), isLicenseAuthorized(), reason)) {
        return false;
    }
    {
        std::lock_guard<std::mutex> lk(m_licenseMutex);
        const auto now = std::chrono::steady_clock::now();
        if (m_licenseLastHeartbeatAttemptAt.time_since_epoch().count() != 0 &&
            std::chrono::duration_cast<std::chrono::milliseconds>(now - m_licenseLastHeartbeatAttemptAt).count() < 400) {
            if (reason) *reason = "心跳过于频繁";
            return false;
        }
        m_licenseLastHeartbeatAttemptAt = now;
    }

    nlohmann::json payload = {
        {"clientId", wideToUtf8(kClientId())},
        {"clientVersion", wideToUtf8(kClientVersion())},
        {"deviceId", localDeviceId()},
        {"token", m_licenseToken}
    };
    const std::string req = buildSignedBody(decorateLicensePayload(payload));
    if (req.empty()) {
        if (reason) *reason = "签名失败";
        return false;
    }

    std::string resp;
    std::string err;
    const bool ok = httpPostJsonSigned(
        m_licenseApiBaseUrl,
        kHeartbeatPath(),
        req,
        std::string(),
        &resp,
        &err,
        4000,
        &m_licenseToken,
        false);
    if (!ok) {
        if (reason) *reason = err.empty() ? "心跳请求失败" : err;
        return false;
    }

    std::string token;
    std::string expire;
    std::string planRaw;
    std::string rs;
    if (!parseApiResponse(resp, &token, &expire, &rs, &planRaw)) {
        if (reason) *reason = rs.empty() ? "心跳失败" : rs;
        return false;
    }

    if (!token.empty()) m_licenseToken = token;
    if (!expire.empty()) m_licenseExpireText = expire;
    if (!planRaw.empty()) m_licensePlanTypeLabel = formatLicensePlanTypeLabel(planRaw);
    updateLicenseHeartbeatStamp();
    return true;
}

bool WhizKidPlugin::licenseApiSelfCheck(std::string* report) {
    if (!m_licenseApiOnlineMode) {
        if (report) *report = "在线授权已关闭";
        return false;
    }

    std::string reason;
    if (m_licenseToken.empty()) {
        if (report) *report = "未登录，无法执行在线自检";
        return false;
    }

    if (validateLicenseCached(&reason)) {
        if (report) {
            *report = "自检通过";
            if (!m_licenseExpireText.empty() && m_licenseExpireText != "-") {
                *report += "，到期：" + m_licenseExpireText;
            }
        }
        return true;
    }

    if (report) {
        *report = "自检失败";
        if (!reason.empty()) *report += "：" + reason;
    }
    return false;
}

void WhizKidPlugin::forceLicenseLock(const char* reason) {
    std::string mapped = "授权无效";
    bool isBanned = false;
    bool isExpired = false;
    bool isNetworkish = false;

    if (reason && reason[0]) {
        std::string raw = reason;
        if (raw.find("EXPIRED") != std::string::npos || raw.find("expired") != std::string::npos || raw.find("过期") != std::string::npos) {
            mapped = "授权已过期";
            isExpired = true;
        } else if (raw.find("BANNED") != std::string::npos || raw.find("banned") != std::string::npos || raw.find("封禁") != std::string::npos) {
            mapped = "授权已封禁";
            isBanned = true;
        } else if (raw.find("心跳") != std::string::npos || raw.find("timeout") != std::string::npos || raw.find("网络") != std::string::npos || raw.find("请求失败") != std::string::npos) {
            mapped = "心跳超时或网络异常";
            isNetworkish = true;
        } else {
            mapped = sanitizeLicenseUiReason(raw);
        }
    }

    const bool hardInvalid = isBanned || isExpired;
    m_licenseBlocked = isBanned;
    m_licenseStatusText = mapped;

    // 网络抖动不做硬锁，保留当前可用态，避免 UI 跳会员页
    if (!hardInvalid && isNetworkish) {
        return;
    }

    // 明确无效才锁定并清理
    m_licenseVerified = false;
    m_licenseUiLocked = true;

    if (hardInvalid) {
        m_licenseToken.clear();
        m_licenseExpireText = "-";
    }

    m_licensePlanTypeLabel = "-";

    {
        std::lock_guard<std::mutex> lk(m_cfgMutex);
        m_cfg.aimEnabled = false;
    }
    {
        std::lock_guard<std::mutex> lk(m_moveMutex);
        m_moveQueue.clear();
    }
    m_triggerLeftDown = false;
    m_trigLmbPhysBeforeInject = false;
    m_trigSuppressLmbPureMergeUntilClear = false;
    m_triggerRangeLatched = false;
    m_triggerPreDelayDone = false;
    m_triggerPreDelayMsEffective = 0;
    m_triggerToggleDownUp = true;
    m_triggerHasReleasedOnce = false;
    m_triggerLastTick = {};
    m_trigAutoProcessedSeq = 0;
    m_macroFlashDown = false;
    m_macroAdsDown = false;
    m_macroFlashVkDown = 0;
    applyAxisMask(false, false);
    m_showStandaloneWindow = false;
    m_uiMinimized = false;
}

void WhizKidPlugin::markLicenseVerified(const std::string& token, const std::string& expireText) {
    m_licenseVerified = true;
    m_licenseBlocked = false;
    m_licenseUiLocked = false;
    m_licenseToken = token;
    m_licenseStatusText = "已授权";
    m_licenseExpireText = expireText.empty() ? "-" : expireText;
}

void WhizKidPlugin::updateLicenseHeartbeatStamp() {
    m_licenseLastHeartbeatAt = std::chrono::steady_clock::now();
    m_licenseLastHeartbeatText = "刚刚";
}

void WhizLog(const char* text) {
    (void)text;
}

extern "C" __declspec(dllexport) IPlugin* VortexCreatePlugin();

#include "WhizKid.DynamicThresholdPID.cpp"
#include "WhizKid.Pipeline.cpp"
#include "WhizKid.Plankton.cpp"
#include "WhizKid.RefMotTracker.cpp"
#include "third_party/plb/my_enc.cpp"
#define CreateMutex CreateMutexA
#include "third_party/plb/kmboxNet.cpp"
#undef CreateMutex
#include "third_party/plb/api_mouse.cpp"
#include "third_party/plb/api_keyboard.cpp"
#include "WhizKid.Config.cpp"
#include "WhizKid.MakcuDevice.cpp"
#include "WhizKid.VtxMakcu.cpp"
#include "WhizKid.Threads.cpp"
#include "WhizKid.Aim.cpp"
#include "WhizKid.UI.cpp"

bool WhizKidPlugin::init() {
    char dllPath[MAX_PATH] = {};
    HMODULE hSelf = nullptr;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCSTR>(&VortexCreatePlugin), &hSelf);
    if (hSelf) {
        GetModuleFileNameA(hSelf, dllPath, MAX_PATH);
        std::string dir = dllPath;
        const size_t pos = dir.find_last_of("\\/");
        if (pos != std::string::npos) dir = dir.substr(0, pos);
        m_pluginDir = dir;
    } else {
        m_pluginDir = ".";
    }
    m_configDir = m_pluginDir + "\\config";
    m_configPath = m_configDir + "\\main.ini";
    m_currentConfigName = "main";
    {
        std::lock_guard<std::mutex> lk(m_cfgMutex);
        m_cfg = defaultConfig();
    }
    m_licenseVerified = false;
    m_licenseBlocked = false;
    m_licenseUiLocked = true;
    m_licenseStatusText = "未验证";
    m_licenseExpireText = "-";
    m_licensePlanTypeLabel = "-";
    m_licenseLastHeartbeatText = "-";
    m_licenseToken.clear();
    m_licenseKeyInput.clear();
    m_licenseApiBaseUrl = defaultLicenseApiBaseUrl();
    loadConfig();
    refreshConfigList();
    m_pipeline = std::make_unique<WhizAimPipeline>();
    return true;
}

void WhizKidPlugin::performDisableCleanup() {
    stopThreads();
    closeDevice();
    {
        std::lock_guard<std::mutex> lk(m_moveMutex);
        m_moveQueue.clear();
    }
    if (m_pipeline) m_pipeline->reset();
    m_plbTracker.reset();
    m_refMotTracker.reset();
    m_plbTrackBackendApplied = -1;
    whizPlbRecoilResetRuntime(m_plbRecoilRt);
    whizSimpleRecoilResetRuntime(m_simpleRecoilRt);
    m_prevLogicalFireDown = false;
    m_trigLmbPhysBeforeInject = false;
    m_trigSuppressLmbPureMergeUntilClear = false;
    m_trigAutoProcessedSeq = 0;
    for (bool& b : m_trigPhysPrevDown) b = false;
    m_trigPhysPressOrder.clear();
}

void WhizKidPlugin::applyDeferredDisableIfNeeded() {
    if (!m_disablePending) return;
    if (m_enabled.load()) {
        m_disablePending = false;
        return;
    }
    const auto now = std::chrono::steady_clock::now();
    if (now - m_disablePendingAt < std::chrono::milliseconds(1200)) return;
    m_disablePending = false;
    performDisableCleanup();
}

void WhizKidPlugin::shutdown() {
    m_disablePending = false;
    m_enabled.store(false);
    performDisableCleanup();
    saveConfig();
    m_pipeline.reset();
}

void WhizKidPlugin::onEnable() {
    applyDeferredDisableIfNeeded();
    if (m_enabled.exchange(true)) return;
    m_disablePending = false;
    m_showStandaloneWindow = true;
    m_focusStandaloneWindow = true;
    m_disclaimerAccepted = false;
    m_disclaimerDeclined = false;
    m_licenseVerified = false;
    m_licenseBlocked = false;
    m_licenseUiLocked = true;
    m_licenseStatusText = "未验证";
    m_licenseExpireText = "-";
    m_licensePlanTypeLabel = "-";
    m_licenseLastHeartbeatText = "-";
    m_windowIntroAlpha = 0.0f;
    m_windowIntroOffsetY = 12.0f;
    m_windowIntroPlaying = true;
    m_windowOutroPlaying = false;
    m_windowOutroT = 0.0f;
    m_barIntroPlaying = false;
    m_barIntroT = 1.0f;
    // 和 VTX 一致：启用插件后默认不自动连接设备，由用户在设备页手动连接。
    m_isConnected = false;
    m_isListening = false;
    m_connectionStatus = "未连接";

    // 启动校验：加载本地 token 后必须先 validate 成功才允许解锁
    if (!m_licenseToken.empty()) {
        std::string reason;
        if (validateLicenseCached(&reason)) {
            markLicenseVerified(m_licenseToken, m_licenseExpireText);
            m_licenseStatusText = "已授权(启动校验通过)";
            updateLicenseHeartbeatStamp();
        } else {
            forceLicenseLock(reason.c_str());
        }
    }

    startThreads();
}

void WhizKidPlugin::onDisable() {
    if (!m_enabled.exchange(false)) return;
    m_disablePending = true;
    m_disablePendingAt = std::chrono::steady_clock::now();
}

extern "C" __declspec(dllexport) void VortexSetImGuiContext(ImGuiContext* ctx) {
    g_whizImguiContext = ctx;
    if (ctx) ImGui::SetCurrentContext(ctx);
}

extern "C" __declspec(dllexport) IPlugin* VortexCreatePlugin() {
    if (g_whizImguiContext) ImGui::SetCurrentContext(g_whizImguiContext);
    return new WhizKidPlugin();
}

extern "C" __declspec(dllexport) void VortexDestroyPlugin(IPlugin* p) {
    delete p;
}
