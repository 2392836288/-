import { colors } from "./theme";

export const planOptions = [
  { value: "day", label: "日卡", price: "服务器价", amount: null },
  { value: "month", label: "月卡", price: "服务器价", amount: null },
  { value: "quarter", label: "季卡", price: "服务器价", amount: null },
  { value: "year", label: "年卡", price: "服务器价", amount: null }
];

export const cardPlanOptions = [
  { value: "", label: "全部" },
  ...planOptions,
  { value: "lifetime", label: "永久卡", price: "-" }
];

export const statusOptions = [
  { value: "", label: "全部" },
  { value: "new", label: "新建" },
  { value: "active", label: "激活" },
  { value: "expired", label: "过期" },
  { value: "banned", label: "封禁" }
];

export function formatPrice(value) {
  const n = Number(value);
  if (!Number.isFinite(n) || n <= 0) return "服务器价";
  return `¥${n.toFixed(2).replace(/\.00$/, "").replace(/(\.\d)0$/, "$1")}`;
}

export function normalizePlanOptions(remotePlans = []) {
  const map = new Map(planOptions.map((item) => [item.value, { ...item }]));
  for (const item of remotePlans || []) {
    const value = String(item.value || item.planType || item.plan_type || "").trim();
    if (!value) continue;
    const amount = Number(item.amount ?? item.price ?? item.unitPrice ?? item.unit_price);
    const base = map.get(value) || { value, label: value };
    map.set(value, {
      ...base,
      label: item.label || base.label || value,
      amount: Number.isFinite(amount) && amount > 0 ? amount : null,
      price: item.priceText || item.price_text || formatPrice(amount)
    });
  }
  return planOptions.map((item) => map.get(item.value) || item);
}

export function planLabel(value, options = cardPlanOptions) {
  return options.find((x) => x.value === value)?.label || value || "-";
}

export function walletTypeLabel(value) {
  const map = {
    recharge: "充值",
    deduct: "扣款",
    refund: "退款",
    adjust: "调整",
    cleanup: "清理"
  };
  return map[value] || value || "-";
}

export function remarkLabel(value) {
  let text = String(value || "");
  if (!text) return "-";
  const direct = {
    "mobile-agent-create": "代理端开卡",
    "agent_mobile_ban": "代理端封禁",
    "agent_mobile_unban": "代理端解封",
    "agent_mobile_reset": "代理端重置设备",
    "manual_batch_ban": "批量封禁",
    "ui-create": "网页端开卡"
  };
  if (direct[text]) return direct[text];
  text = text
    .replace(/agent create cards:/gi, "代理开卡：")
    .replace(/admin create cards:/gi, "后台代理开卡：")
    .replace(/mobile-agent-create/g, "代理端开卡")
    .replace(/agent_mobile_ban/g, "代理端封禁")
    .replace(/agent_mobile_unban/g, "代理端解封")
    .replace(/agent_mobile_reset/g, "代理端重置设备")
    .replace(/ui-create/g, "网页端开卡")
    .replace(/\bday\b/g, "日卡")
    .replace(/\bmonth\b/g, "月卡")
    .replace(/\bquarter\b/g, "季卡")
    .replace(/\byear\b/g, "年卡")
    .replace(/\blifetime\b/g, "永久卡")
    .replace(/"agentId"\s*:/g, '"代理ID":')
    .replace(/"planType"\s*:/g, '"套餐":')
    .replace(/"qty"\s*:/g, '"数量":')
    .replace(/"totalAmount"\s*:/g, '"总扣款":')
    .replace(/"batchNo"\s*:/g, '"批次":')
    .replace(/\sx(\d+)/g, " ×$1");
  return text || "-";
}

export function planPrice(value, options = planOptions) {
  return options.find((x) => x.value === value)?.price || "服务器价";
}

export function planAmount(value, options = planOptions) {
  const amount = Number(options.find((x) => x.value === value)?.amount);
  return Number.isFinite(amount) && amount > 0 ? amount : null;
}

export function statusMeta(value) {
  const map = {
    new: { text: "新建", color: colors.info, bg: colors.infoSoft },
    active: { text: "激活", color: colors.success, bg: colors.successSoft },
    expired: { text: "过期", color: colors.warning, bg: colors.warningSoft },
    banned: { text: "封禁", color: colors.danger, bg: colors.dangerSoft },
    frozen: { text: "冻结", color: colors.warning, bg: colors.warningSoft }
  };
  return map[value] || { text: value || "-", color: colors.muted, bg: colors.surfaceAlt };
}

export function money(value) {
  const n = Number(value || 0);
  if (!Number.isFinite(n)) return "0.00";
  return n.toFixed(2);
}

export function formatDate(value) {
  if (!value) return "-";
  const d = new Date(value);
  if (Number.isNaN(d.getTime())) return String(value);
  const p = (n) => String(n).padStart(2, "0");
  return `${d.getFullYear()}-${p(d.getMonth() + 1)}-${p(d.getDate())} ${p(d.getHours())}:${p(d.getMinutes())}`;
}

export function compactText(value, size = 22) {
  const text = String(value || "");
  if (!text) return "-";
  if (text.length <= size) return text;
  return `${text.slice(0, Math.max(4, size - 5))}...${text.slice(-4)}`;
}

function codeLabel(value) {
  const map = {
    NETWORK_ERROR: "网络请求失败",
    AGENT_UNAUTHORIZED: "代理令牌无效",
    ADMIN_UNAUTHORIZED: "管理令牌无效",
    BAD_REQUEST: "请求参数错误",
    NOT_FOUND: "未找到数据",
    INTERNAL_ERROR: "服务器内部错误",
    INSUFFICIENT_BALANCE: "余额不足",
    AGENT_DISABLED: "代理已禁用"
  };
  return map[value] || "";
}

function messageLabel(value) {
  const map = {
    "network request failed": "网络请求失败",
    "fetch failed": "网络请求失败",
    "missing agent token": "缺少代理令牌",
    "invalid agent token": "代理令牌无效",
    "invalid admin token": "管理令牌无效",
    "agent not found": "代理不存在",
    "agent not active": "代理未启用",
    "insufficient balance": "余额不足",
    "card not found": "卡密不存在"
  };
  const text = String(value || "");
  return map[text] || text;
}

export function errText(error, fallback = "操作失败") {
  const code = String(error?.code || error?.data?.code || "");
  const status = Number(error?.status || 0);
  if (status === 401 || /UNAUTHORIZED|TOKEN_REVOKED|TOKEN_EXPIRED/i.test(code)) {
    return "令牌失效，请重新登录";
  }
  if (error?.network || status === 0 || code === "NETWORK_ERROR") {
    return "网络连接失败，请稍后重试";
  }

  const parts = [];
  if (code) parts.push(codeLabel(code));
  const message = messageLabel(error?.data?.message || error?.message);
  if (
    message &&
    !/^HTTP\s*\d+/i.test(message) &&
    !/NETWORK_ERROR|fetch failed|network request failed|SocketException|Connection reset|https?:\/\//i.test(message)
  ) {
    parts.push(message);
  }
  return [...new Set(parts.filter(Boolean))].join("\n") || fallback;
}
