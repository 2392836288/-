export const API_BASE_URLS = [
  "https://api.whizkid.online:8443",
  "https://api.whizkid.online",
  "https://www.whizkid.online/api"
];

export const DEFAULT_API_BASE_URL = API_BASE_URLS[0];

let runtimeBaseUrl = DEFAULT_API_BASE_URL;
let runtimeBaseUrls = API_BASE_URLS;
let runtimeToken = "";
let unauthorizedHandler = null;

export class ApiError extends Error {
  constructor(message, options = {}) {
    super(message);
    this.name = "ApiError";
    this.status = options.status || 0;
    this.code = options.code || "";
    this.data = options.data || null;
    this.network = !!options.network;
    this.baseUrl = options.baseUrl || options.data?._baseUrl || "";
  }
}

export function normalizeBaseUrl(value) {
  const raw = String(value || DEFAULT_API_BASE_URL).trim().replace(/\/+$/, "");
  if (!raw) return DEFAULT_API_BASE_URL;
  try {
    const url = new URL(raw);
    if (url.hostname === "api.whizkid.online") return raw;
  } catch {
    // Keep the fallback simple for non-standard values.
  }
  return raw.endsWith("/api") ? raw : `${raw}/api`;
}

export function configureApi({ baseUrl, token } = {}) {
  const preferred = normalizeBaseUrl(baseUrl || DEFAULT_API_BASE_URL);
  runtimeBaseUrls = [...new Set([preferred, ...API_BASE_URLS.map(normalizeBaseUrl)])];
  runtimeBaseUrl = preferred;
  runtimeToken = token || "";
}

export function setUnauthorizedHandler(handler) {
  unauthorizedHandler = typeof handler === "function" ? handler : null;
}

function isUnauthorizedError(error) {
  const code = String(error?.code || error?.data?.code || "");
  return Number(error?.status) === 401 || /UNAUTHORIZED|TOKEN_REVOKED|TOKEN_EXPIRED/i.test(code);
}

function handleApiError(error) {
  if (runtimeToken && isUnauthorizedError(error) && unauthorizedHandler) {
    unauthorizedHandler(error);
  }
  return error;
}

function toQuery(params = {}) {
  const pairs = Object.entries(params)
    .filter(([, value]) => value !== undefined && value !== null && value !== "")
    .map(([key, value]) => `${encodeURIComponent(key)}=${encodeURIComponent(String(value))}`);
  return pairs.length ? `?${pairs.join("&")}` : "";
}

function shouldTryNextBase(error) {
  if (!error) return false;
  if (error.network) return true;
  if (error.code === "NON_JSON") return true;
  if ([0, 404, 502, 503, 504].includes(Number(error.status))) return true;
  return /fetch failed|network request failed|connection reset|socket/i.test(String(error.message || ""));
}

async function requestFromBase(baseUrl, path, options = {}) {
  const method = options.method || (options.body ? "POST" : "GET");
  const url = `${baseUrl}${path}${toQuery(options.query)}`;
  const headers = {
    Accept: "application/json",
    ...(options.body ? { "Content-Type": "application/json" } : {}),
    ...(runtimeToken ? { "x-agent-token": runtimeToken } : {}),
    ...(options.headers || {})
  };

  let response;
  try {
    response = await fetch(url, {
      method,
      headers,
      body: options.body ? JSON.stringify(options.body) : undefined
    });
  } catch (error) {
    throw new ApiError(error?.message || "网络请求失败", {
      status: 0,
      code: "NETWORK_ERROR",
      baseUrl,
      data: { _baseUrl: baseUrl },
      network: true
    });
  }

  const text = await response.text();
  const contentType = response.headers?.get?.("content-type") || "";
  let data = null;
  try {
    data = text ? JSON.parse(text) : null;
  } catch {
    data = text;
  }

  if (!response.ok) {
    const message = data?.message || data?.msg || `HTTP ${response.status}`;
    throw handleApiError(new ApiError(message, {
      status: response.status,
      code: data?.code,
      baseUrl,
      data: data && typeof data === "object" ? { ...data, _baseUrl: baseUrl } : { _baseUrl: baseUrl, preview: String(data || text).slice(0, 160) }
    }));
  }

  if (text && !contentType.includes("json") && (typeof data !== "object" || data === null)) {
    throw new ApiError("接口返回不是 JSON", {
      status: response.status,
      code: "NON_JSON",
      baseUrl,
      data: { _baseUrl: baseUrl, preview: String(text).slice(0, 120) }
    });
  }

  if (data && data.code && data.code !== "OK") {
    throw handleApiError(new ApiError(data.message || data.code, {
      status: response.status,
      code: data.code,
      baseUrl,
      data: { ...data, _baseUrl: baseUrl }
    }));
  }

  return data || { code: "OK" };
}

async function request(path, options = {}) {
  let lastError;
  for (const baseUrl of runtimeBaseUrls) {
    try {
      const data = await requestFromBase(baseUrl, path, options);
      runtimeBaseUrl = baseUrl;
      return data;
    } catch (error) {
      lastError = error;
      if (!shouldTryNextBase(error)) throw error;
    }
  }
  throw lastError || new ApiError("接口不可用");
}

async function probeFromBase(baseUrl) {
  try {
    const response = await fetch(`${baseUrl}/agent/me`, {
      method: "GET",
      headers: { Accept: "application/json" }
    });
    const text = await response.text();
    let data = null;
    try {
      data = text ? JSON.parse(text) : null;
    } catch {
      data = null;
    }
    return {
      baseUrl,
      reachable: response.status === 401 || response.ok,
      status: response.status,
      code: data?.code || "",
      message: data?.message || data?.msg || ""
    };
  } catch (error) {
    return {
      baseUrl,
      reachable: false,
      status: 0,
      code: "NETWORK_ERROR",
      message: error?.message || "网络请求失败"
    };
  }
}

function normalizeCardQuery(params = {}) {
  return {
    page: params.page,
    pageSize: params.pageSize,
    cardKey: params.cardKey,
    status: params.status,
    planType: params.planType,
    plan_type: params.planType || params.plan_type,
    deviceId: params.deviceId
  };
}

export const api = {
  setConfig: configureApi,
  probe: async () => Promise.all(runtimeBaseUrls.map(probeFromBase)),
  me: () => request("/agent/me"),
  planPrices: () => request("/agent/plans/prices"),
  walletLogs: (params = {}) => request("/agent/wallet/logs", { query: params }),
  createCards: (payload) => request("/agent/cards/create", { method: "POST", body: payload }),
  myCards: (params = {}) => request("/agent/cards/mine", { query: normalizeCardQuery(params) }),
  resetDevice: (cardId, reason = "agent_mobile_reset") => request("/agent/cards/reset-device", { method: "POST", body: { card_id: cardId, reason } }),
  banCard: (cardId, reason = "agent_mobile_ban") => request("/agent/cards/ban", { method: "POST", body: { card_id: cardId, reason } }),
  unbanCard: (cardId, reason = "agent_mobile_unban") => request("/agent/cards/unban", { method: "POST", body: { card_id: cardId, reason } }),
  deleteCard: (cardId) => request("/agent/cards/delete", { method: "POST", body: { card_id: cardId } }),
  cleanupExpired: () => request("/agent/cards/cleanup-expired", { method: "POST", body: {} }),
  currentBaseUrl: () => runtimeBaseUrl
};
