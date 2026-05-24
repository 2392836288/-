import React, { useEffect, useMemo, useState } from "react";
import { Pressable, RefreshControl, ScrollView, StyleSheet, Text, View } from "react-native";
import AsyncStorage from "@react-native-async-storage/async-storage";
import * as Clipboard from "expo-clipboard";
import * as FileSystem from "expo-file-system";
import * as Sharing from "expo-sharing";
import { Copy, CreditCard, Share2 } from "lucide-react-native";
import { Button, Card, Field, Row, Screen, SectionTitle, Sheet } from "../components/Primitives";
import { colors, spacing } from "../theme";
import { errText, formatPrice, money, normalizePlanOptions, planAmount, planOptions, planPrice } from "../utils";

const CREATE_PREF_KEY = "wk_agent_create_pref_v1";
const LAST_CREATED_KEY = "wk_agent_last_created_cards_v1";

function PlanChip({ item, selected, onPress }) {
  return (
    <Pressable onPress={onPress} style={[styles.planChip, selected ? styles.planChipOn : null]}>
      <Text style={[styles.planName, selected ? styles.planNameOn : null]}>{item.label}</Text>
      <Text style={[styles.planPrice, selected ? styles.planPriceOn : null]}>{item.price}</Text>
    </Pressable>
  );
}

function rowsForBatch(batch) {
  return (batch?.cards || []).map((card_key) => ({
    card_key,
    plan_type: batch.planType,
    status: "new",
    remark: "代理端开卡",
    created_at: batch.createdAt
  }));
}

function normalizeCreatedBatches(cached) {
  if (Array.isArray(cached?.batches)) return cached.batches.slice(0, 12);
  if (Array.isArray(cached?.cards) && cached.cards.length) {
    return [{
      id: cached.savedAt || "last",
      planType: cached.rows?.[0]?.plan_type || "day",
      planLabel: "最近生成",
      qty: cached.cards.length,
      cards: cached.cards,
      totalAmount: 0,
      batchNo: "",
      createdAt: cached.savedAt || new Date().toISOString()
    }];
  }
  return [];
}

function createdPayload(batches) {
  const rows = batches.flatMap(rowsForBatch);
  return {
    savedAt: new Date().toISOString(),
    batches,
    cards: rows.map((row) => row.card_key),
    rows
  };
}

export default function AgentCreateScreen({ api, session, notify, goTab }) {
  const [form, setForm] = useState({ planType: "day", qty: "1", remark: "" });
  const [me, setMe] = useState(session?.profile || null);
  const [loading, setLoading] = useState(false);
  const [priceLoading, setPriceLoading] = useState(false);
  const [confirmOpen, setConfirmOpen] = useState(false);
  const [priceSyncedAt, setPriceSyncedAt] = useState("");
  const [plans, setPlans] = useState(planOptions);
  const [cardBatches, setCardBatches] = useState([]);
  const qty = Math.max(0, Number(form.qty || 0));
  const unit = planAmount(form.planType, plans);
  const estimate = unit ? unit * qty : null;
  const balanceBefore = Number(me?.balance ?? session?.profile?.balance);
  const hasBalance = Number.isFinite(balanceBefore);
  const balanceAfter = hasBalance && estimate !== null ? balanceBefore - estimate : null;
  const selectedPlan = useMemo(() => plans.find((x) => x.value === form.planType) || planOptions[0], [form.planType, plans]);
  const allCreatedCards = useMemo(() => cardBatches.flatMap((batch) => batch.cards || []), [cardBatches]);

  async function loadPrices() {
    setPriceLoading(true);
    try {
      const data = await api.planPrices();
      setPlans(normalizePlanOptions(data?.plans || data?.list || []));
      setPriceSyncedAt(new Date().toLocaleTimeString("zh-CN", { hour: "2-digit", minute: "2-digit" }));
    } catch {
      setPlans(normalizePlanOptions([]));
    } finally {
      setPriceLoading(false);
    }
  }

  useEffect(() => {
    (async () => {
      try {
        const saved = JSON.parse(await AsyncStorage.getItem(CREATE_PREF_KEY) || "{}");
        if (saved?.planType || saved?.qty) {
          setForm((x) => ({
            ...x,
            planType: saved.planType || x.planType,
            qty: saved.qty || x.qty
          }));
        }
      } catch {
        // Keep defaults if local preference is unavailable.
      }
      try {
        const cached = JSON.parse(await AsyncStorage.getItem(LAST_CREATED_KEY) || "{}");
        setCardBatches(normalizeCreatedBatches(cached));
      } catch {
        // Ignore stale local cache.
      }
      loadPrices();
      try {
        const data = await api.me();
        setMe(data?.me || null);
      } catch {
        // Home/settings will surface auth problems; this is only for balance preview.
      }
    })();
  }, []);

  useEffect(() => {
    AsyncStorage.setItem(CREATE_PREF_KEY, JSON.stringify({ planType: form.planType, qty: form.qty })).catch(() => {});
  }, [form.planType, form.qty]);

  async function copyCards(cards = null) {
    const list = Array.isArray(cards) ? cards : allCreatedCards;
    const text = list.join("\n");
    if (!text) return;
    await Clipboard.setStringAsync(text);
    notify("已复制", `共 ${list.length} 张卡密`);
  }

  async function shareCards(cards = null) {
    const list = Array.isArray(cards) ? cards : allCreatedCards;
    const text = list.join("\n");
    if (!text) return;
    await Clipboard.setStringAsync(text);
    try {
      const file = `${FileSystem.cacheDirectory}whizkid_agent_cards_${Date.now()}.txt`;
      await FileSystem.writeAsStringAsync(file, text);
      if (await Sharing.isAvailableAsync()) await Sharing.shareAsync(file);
    } catch {
      // Clipboard already has the cards.
    }
  }

  async function submit() {
    if (loading) return;
    const count = Number(form.qty);
    if (!Number.isInteger(count) || count <= 0 || count > 500) {
      notify("开卡失败", "数量需要是 1-500");
      return;
    }
    if (hasBalance && estimate !== null && balanceAfter < 0) {
      notify("余额不足", `还差 ¥${money(Math.abs(balanceAfter))}`);
      return;
    }
    setConfirmOpen(true);
  }

  async function confirmSubmit() {
    if (loading) return;
    const count = Number(form.qty);
    setLoading(true);
    try {
      const data = await api.createCards({
        planType: form.planType,
        qty: count,
        remark: form.remark || "代理端开卡"
      });
      const cards = data?.cards || [];
      if (cards.length) {
        const batch = {
          id: `${Date.now()}-${form.planType}`,
          planType: form.planType,
          planLabel: selectedPlan?.label || form.planType,
          planPrice: selectedPlan?.price || "",
          qty: count,
          cards,
          result: data || {},
          totalAmount: Number(data?.totalAmount ?? estimate ?? 0),
          batchNo: data?.batchNo || "",
          createdAt: new Date().toISOString()
        };
        const cached = JSON.parse(await AsyncStorage.getItem(LAST_CREATED_KEY) || "{}");
        const nextBatches = [batch, ...normalizeCreatedBatches(cached)].slice(0, 12);
        setCardBatches(nextBatches);
        await AsyncStorage.setItem(LAST_CREATED_KEY, JSON.stringify(createdPayload(nextBatches)));
      }
      setMe((old) => data?.balanceAfter !== undefined ? { ...(old || {}), balance: data.balanceAfter } : old);
      setConfirmOpen(false);
      await copyCards(cards);
      notify("开卡成功", `生成 ${cards.length || count} 张，实际扣款 ¥${money(data?.totalAmount ?? estimate ?? 0)}`);
    } catch (error) {
      notify("开卡失败", errText(error));
    } finally {
      setLoading(false);
    }
  }

  return (
    <Screen refreshing={loading}>
      <ScrollView
        contentContainerStyle={styles.wrap}
        keyboardShouldPersistTaps="handled"
        refreshControl={<RefreshControl refreshing={priceLoading || loading} onRefresh={loadPrices} />}
      >
        <SectionTitle title="代理开卡" right={<Button title={priceLoading ? "价格同步中" : "刷新价格"} compact variant="secondary" onPress={loadPrices} loading={priceLoading} />} />

        <Card>
          {priceSyncedAt ? <Text style={styles.syncStatus}>价格已同步 {priceSyncedAt}</Text> : null}
          <Text style={styles.label}>套餐</Text>
          <Row>
            {plans.map((item) => (
              <PlanChip key={item.value} item={item} selected={form.planType === item.value} onPress={() => setForm((x) => ({ ...x, planType: item.value }))} />
            ))}
          </Row>
          <Field label="数量" value={form.qty} onChangeText={(qtyValue) => setForm((x) => ({ ...x, qty: qtyValue }))} keyboardType="numeric" />
          <Field label="备注" value={form.remark} onChangeText={(remark) => setForm((x) => ({ ...x, remark }))} placeholder="可选" />
          <View style={styles.estimate}>
            <Text style={styles.estimateLabel}>预计扣款</Text>
            <Text style={styles.estimateValue}>{estimate ? formatPrice(estimate) : planPrice(form.planType, plans)}</Text>
          </View>
          <View style={styles.balanceBox}>
            <Text style={styles.balanceText}>余额前：{hasBalance ? `¥${money(balanceBefore)}` : "-"}</Text>
            <Text style={styles.balanceText}>预计扣款：{estimate ? formatPrice(estimate) : "服务器价"}</Text>
            <Text style={[styles.balanceText, balanceAfter !== null && balanceAfter < 0 ? styles.balanceDanger : null]}>
              开卡后：{balanceAfter !== null ? `¥${money(balanceAfter)}` : "-"}
            </Text>
          </View>
          <Text style={styles.priceNote}>显示价格来自服务器，最终以服务器扣款结果为准。</Text>
          <Button title="提交开卡" icon={CreditCard} onPress={submit} loading={loading} />
        </Card>

        <Card>
          <SectionTitle
            title="生成记录"
            right={cardBatches.length ? <Button title="清空记录" compact variant="secondary" onPress={() => { setCardBatches([]); AsyncStorage.removeItem(LAST_CREATED_KEY).catch(() => {}); }} /> : null}
          />
          {cardBatches.length ? (
            <>
              <View style={styles.cardsBox}>
                {cardBatches.map((batch) => (
                  <View key={batch.id} style={styles.generatedBatch}>
                    <Text style={styles.resultMeta}>
                      {batch.planLabel} ×{batch.qty} · 扣款 ¥{money(batch.totalAmount || 0)}
                    </Text>
                    {batch.batchNo ? <Text style={styles.more}>批次 {batch.batchNo}</Text> : null}
                    {(batch.cards || []).slice(0, 12).map((card) => <Text selectable key={card} style={styles.cardKey}>{card}</Text>)}
                    {(batch.cards || []).length > 12 ? <Text style={styles.more}>还有 {(batch.cards || []).length - 12} 张已复制到剪贴板</Text> : null}
                    <Row>
                      <Button title="复制本批" icon={Copy} compact variant="secondary" onPress={() => copyCards(batch.cards)} />
                      <Button title="分享本批" icon={Share2} compact variant="secondary" onPress={() => shareCards(batch.cards)} />
                    </Row>
                  </View>
                ))}
              </View>
              <Row>
                <Button title="复制全部" icon={Copy} variant="secondary" onPress={() => copyCards()} />
                <Button title="分享全部" icon={Share2} variant="secondary" onPress={() => shareCards()} />
                <Button title="去卡密列表" variant="secondary" onPress={() => goTab?.("cards")} />
              </Row>
            </>
          ) : (
            <Text style={styles.empty}>开卡后会自动复制卡密</Text>
          )}
        </Card>

        <Sheet visible={confirmOpen} title="确认开卡" onClose={() => (!loading ? setConfirmOpen(false) : null)}>
          <View style={styles.confirmBox}>
            <View style={styles.confirmRow}>
              <Text style={styles.confirmLabel}>套餐</Text>
              <Text style={styles.confirmValue}>{selectedPlan?.label || form.planType} {selectedPlan?.price || ""}</Text>
            </View>
            <View style={styles.confirmRow}>
              <Text style={styles.confirmLabel}>数量</Text>
              <Text style={styles.confirmValue}>{Number(form.qty || 0)} 张</Text>
            </View>
            <View style={styles.confirmRow}>
              <Text style={styles.confirmLabel}>预计扣款</Text>
              <Text style={styles.confirmTotal}>{estimate ? formatPrice(estimate) : "服务器价"}</Text>
            </View>
            <View style={styles.confirmRow}>
              <Text style={styles.confirmLabel}>余额前</Text>
              <Text style={styles.confirmValue}>{hasBalance ? `¥${money(balanceBefore)}` : "-"}</Text>
            </View>
            <View style={styles.confirmRow}>
              <Text style={styles.confirmLabel}>开卡后</Text>
              <Text style={[styles.confirmValue, balanceAfter !== null && balanceAfter < 0 ? styles.balanceDanger : null]}>
                {balanceAfter !== null ? `¥${money(balanceAfter)}` : "-"}
              </Text>
            </View>
            <Text style={styles.priceNote}>提交后会以服务器实际扣款为准，成功后自动复制卡密。</Text>
          </View>
          <Row>
            <Button title="取消" variant="secondary" onPress={() => setConfirmOpen(false)} disabled={loading} />
            <Button title="确认提交" icon={CreditCard} onPress={confirmSubmit} loading={loading} />
          </Row>
        </Sheet>
      </ScrollView>
    </Screen>
  );
}

const styles = StyleSheet.create({
  wrap: {
    padding: spacing.lg,
    paddingBottom: spacing.xl
  },
  label: {
    color: colors.muted,
    fontWeight: "800",
    marginBottom: spacing.sm
  },
  syncStatus: {
    alignSelf: "flex-start",
    color: colors.primary,
    backgroundColor: colors.primarySoft,
    borderRadius: 8,
    paddingHorizontal: spacing.sm,
    paddingVertical: 4,
    marginBottom: spacing.sm,
    fontWeight: "800"
  },
  planChip: {
    minWidth: 96,
    minHeight: 58,
    borderWidth: 1,
    borderColor: colors.line,
    borderRadius: 8,
    backgroundColor: colors.surfaceAlt,
    alignItems: "center",
    justifyContent: "center",
    paddingHorizontal: spacing.md,
    marginBottom: spacing.sm
  },
  planChipOn: {
    borderColor: colors.primary,
    backgroundColor: colors.primarySoft
  },
  planName: {
    color: colors.ink,
    fontWeight: "900"
  },
  planNameOn: {
    color: colors.primary
  },
  planPrice: {
    color: colors.muted,
    marginTop: 2
  },
  planPriceOn: {
    color: colors.primary
  },
  estimate: {
    flexDirection: "row",
    justifyContent: "space-between",
    alignItems: "center",
    minHeight: 42,
    marginBottom: spacing.md
  },
  estimateLabel: {
    color: colors.muted,
    fontWeight: "800"
  },
  estimateValue: {
    color: colors.accent,
    fontSize: 22,
    fontWeight: "900"
  },
  balanceBox: {
    borderWidth: 1,
    borderColor: colors.line,
    backgroundColor: colors.surfaceAlt,
    borderRadius: 8,
    padding: spacing.md,
    marginBottom: spacing.md,
    gap: 4
  },
  balanceText: {
    color: colors.muted,
    fontWeight: "800"
  },
  balanceDanger: {
    color: colors.danger
  },
  priceNote: {
    color: colors.muted,
    marginTop: -spacing.sm,
    marginBottom: spacing.md
  },
  confirmBox: {
    backgroundColor: colors.surface,
    borderColor: colors.line,
    borderWidth: 1,
    borderRadius: 8,
    padding: spacing.md,
    marginBottom: spacing.md
  },
  confirmRow: {
    minHeight: 34,
    flexDirection: "row",
    alignItems: "center",
    justifyContent: "space-between"
  },
  confirmLabel: {
    color: colors.muted,
    fontWeight: "800"
  },
  confirmValue: {
    color: colors.ink,
    fontWeight: "900"
  },
  confirmTotal: {
    color: colors.accent,
    fontSize: 20,
    fontWeight: "900"
  },
  cardsBox: {
    backgroundColor: colors.surfaceAlt,
    borderRadius: 8,
    padding: spacing.md,
    marginBottom: spacing.md
  },
  cardKey: {
    color: colors.ink,
    fontWeight: "800",
    marginBottom: spacing.xs
  },
  resultMeta: {
    color: colors.muted,
    fontWeight: "800",
    marginBottom: spacing.sm
  },
  generatedBatch: {
    borderTopWidth: 1,
    borderTopColor: colors.line,
    paddingTop: spacing.md,
    marginTop: spacing.md
  },
  more: {
    color: colors.muted,
    marginTop: spacing.sm
  },
  empty: {
    color: colors.muted
  }
});
