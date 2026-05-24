import React, { useCallback, useEffect, useMemo, useState } from "react";
import { Alert, Pressable, RefreshControl, ScrollView, StyleSheet, Text, View } from "react-native";
import AsyncStorage from "@react-native-async-storage/async-storage";
import * as Clipboard from "expo-clipboard";
import * as FileSystem from "expo-file-system";
import * as Sharing from "expo-sharing";
import { Ban, CheckCircle2, Copy, RefreshCw, Search, Share2, Trash2 } from "lucide-react-native";
import { Badge, Button, Card, EmptyState, Field, Row, Screen, SectionTitle } from "../components/Primitives";
import { colors, spacing } from "../theme";
import { cardPlanOptions, compactText, errText, formatDate, planLabel, remarkLabel, statusMeta, statusOptions } from "../utils";

const initialFilters = { cardKey: "", status: "", planType: "", deviceId: "", page: 1, pageSize: 20 };
const LAST_CREATED_KEY = "wk_agent_last_created_cards_v1";

function Chip({ label, selected, onPress, tone = "primary" }) {
  const selectedColor = tone === "danger" ? colors.danger : tone === "accent" ? colors.accent : colors.primary;
  return (
    <Pressable onPress={onPress} style={[styles.chip, selected ? { borderColor: selectedColor, backgroundColor: colors.surface } : null]}>
      <Text style={[styles.chipText, selected ? { color: selectedColor } : null]} numberOfLines={1}>{label}</Text>
    </Pressable>
  );
}

function CardRow({ item, selected, onToggle, onAction }) {
  return (
    <Card style={styles.cardRow}>
      <View style={styles.cardTop}>
        <Pressable onPress={onToggle} style={[styles.selectBox, selected ? styles.selectBoxOn : null]}>
          <Text style={[styles.selectText, selected ? styles.selectTextOn : null]}>{selected ? "已选" : "选择"}</Text>
        </Pressable>
        <View style={styles.cardTitleWrap}>
          <Text selectable style={styles.cardKey} numberOfLines={1}>{item.card_key}</Text>
          <Text style={styles.cardMeta} numberOfLines={1}>#{item.id} · {planLabel(item.plan_type)} · {formatDate(item.created_at)}</Text>
        </View>
        <Badge meta={statusMeta(item.status)} />
      </View>

      <View style={styles.cardInfoGrid}>
        <Text style={styles.infoText} numberOfLines={1}>设备：{compactText(item.device_id || "-", 24)}</Text>
        <Text style={styles.infoText} numberOfLines={1}>到期：{formatDate(item.expires_at)}</Text>
        <Text style={styles.infoText} numberOfLines={1}>备注：{compactText(remarkLabel(item.remark), 28)}</Text>
      </View>

      <Row style={styles.actions}>
        <Button title="复制" icon={Copy} compact variant="secondary" onPress={() => onAction("copy", item)} />
        {item.status === "banned" ? (
          <Button title="解封" icon={CheckCircle2} compact variant="warning" onPress={() => onAction("unban", item)} />
        ) : (
          <Button title="封禁" icon={Ban} compact variant="danger" onPress={() => onAction("ban", item)} />
        )}
        <Button title="重置设备" icon={RefreshCw} compact variant="warning" onPress={() => onAction("reset", item)} />
        <Button title="删除" icon={Trash2} compact variant="danger" onPress={() => onAction("delete", item)} />
      </Row>
    </Card>
  );
}

export default function AgentCardsScreen({ api, notify }) {
  const [filters, setFilters] = useState(initialFilters);
  const [rows, setRows] = useState([]);
  const [total, setTotal] = useState(0);
  const [loading, setLoading] = useState(false);
  const [selected, setSelected] = useState({});
  const [recentOnly, setRecentOnly] = useState(false);

  const selectedRows = useMemo(() => Object.values(selected).filter(Boolean), [selected]);
  const selectedKeys = useMemo(() => selectedRows.map((item) => item.card_key).filter(Boolean), [selectedRows]);
  const currentPage = Math.max(1, Number(filters.page || 1));
  const pageSize = Math.max(1, Number(filters.pageSize || 20));
  const totalPages = Math.max(1, Math.ceil(total / pageSize));
  const canPrev = currentPage > 1;
  const canNext = currentPage < totalPages;

  const load = useCallback(async (next = {}) => {
    setLoading(true);
    try {
      const q = { ...filters, ...next };
      if (q.recentOnly) {
        const cached = JSON.parse(await AsyncStorage.getItem(LAST_CREATED_KEY) || "{}");
        const cachedRows = Array.isArray(cached?.rows) ? cached.rows : [];
        setRows(cachedRows);
        setTotal(cachedRows.length);
        setRecentOnly(true);
        setFilters({ ...initialFilters, page: 1 });
        return;
      }
      setRecentOnly(false);
      setFilters(q);
      const data = await api.myCards(q);
      setRows(data?.list || []);
      setTotal(Number(data?.total || 0));
    } catch (error) {
      notify("查询失败", errText(error));
    } finally {
      setLoading(false);
    }
  }, [api, filters, notify]);

  useEffect(() => {
    load({ page: 1 });
  }, []);

  function toggle(item) {
    setSelected((old) => {
      const next = { ...old };
      if (next[item.card_key]) delete next[item.card_key];
      else next[item.card_key] = item;
      return next;
    });
  }

  function selectCurrentPage() {
    setSelected((old) => {
      const next = { ...old };
      rows.forEach((item) => {
        if (item.card_key) next[item.card_key] = item;
      });
      return next;
    });
  }

  async function copyText(text, title = "已复制") {
    await Clipboard.setStringAsync(text);
    notify(title, "");
  }

  async function exportCards() {
    const keys = selectedKeys.length ? selectedKeys : rows.map((item) => item.card_key).filter(Boolean);
    if (!keys.length) return notify("没有可导出的卡密", "");
    const text = keys.join("\n");
    await Clipboard.setStringAsync(text);
    try {
      const file = `${FileSystem.cacheDirectory}whizkid_agent_cards_${Date.now()}.txt`;
      await FileSystem.writeAsStringAsync(file, text);
      if (await Sharing.isAvailableAsync()) await Sharing.shareAsync(file);
    } catch {
      // Clipboard copy is enough if sharing is unavailable.
    }
    notify("已导出", `共 ${keys.length} 张`);
  }

  function clearSelected() {
    setSelected({});
  }

  function resetFilters() {
    setRecentOnly(false);
    setSelected({});
    setFilters(initialFilters);
    load({ ...initialFilters, page: 1 });
  }

  function applyQuickFilter(type) {
    const quick = {
      new: { ...initialFilters, status: "new" },
      active: { ...initialFilters, status: "active" },
      expired: { ...initialFilters, status: "expired" },
      banned: { ...initialFilters, status: "banned" },
      lifetime: { ...initialFilters, planType: "lifetime" }
    }[type] || initialFilters;
    setSelected({});
    setRecentOnly(false);
    setFilters(quick);
    load({ ...quick, page: 1 });
  }

  async function showRecentCreated() {
    setSelected({});
    await load({ recentOnly: true });
  }

  function runBatchAction(action) {
    if (!selectedRows.length) {
      notify("请先选择卡密", "");
      return;
    }
    const config = {
      ban: { title: "批量封禁", task: (item) => api.banCard(item.id, "代理端批量封禁"), destructive: true },
      unban: { title: "批量解封", task: (item) => api.unbanCard(item.id, "代理端批量解封") },
      reset: { title: "批量重置设备", task: (item) => api.resetDevice(item.id, "代理端批量重置设备") },
      delete: { title: "批量删除", task: (item) => api.deleteCard(item.id), destructive: true }
    }[action];
    if (!config) return;
    Alert.alert(
      config.title,
      `将处理 ${selectedRows.length} 张卡密\n\n${selectedKeys.slice(0, 5).join("\n")}${selectedKeys.length > 5 ? "\n..." : ""}`,
      [
      { text: "取消", style: "cancel" },
      {
        text: "确认",
        style: config.destructive ? "destructive" : "default",
        onPress: async () => {
          setLoading(true);
          const failed = [];
          let ok = 0;
          for (const item of selectedRows) {
            try {
              await config.task(item);
              ok += 1;
            } catch (error) {
              failed.push({ item, error });
            }
          }
          setLoading(false);
          setSelected((old) => {
            const next = { ...old };
            selectedRows.forEach((item) => {
              if (!failed.some((x) => x.item.card_key === item.card_key)) delete next[item.card_key];
            });
            return next;
          });
          notify(config.title, `成功 ${ok} 张，失败 ${failed.length} 张`);
          await load();
        }
      }
    ]);
  }

  async function cleanupExpired() {
    Alert.alert("清理过期卡密", "将删除你名下已过期卡密。", [
      { text: "取消", style: "cancel" },
      {
        text: "确认",
        style: "destructive",
        onPress: async () => {
          try {
            const data = await api.cleanupExpired();
            notify("清理完成", data?.message || `删除 ${data?.deleted || 0} 条`);
            await load({ page: 1 });
          } catch (error) {
            notify("清理失败", errText(error));
          }
        }
      }
    ]);
  }

  async function runAction(action, item) {
    try {
      if (action === "copy") {
        await copyText(item.card_key);
        return;
      }
      const confirmMap = {
        ban: ["封禁卡密", () => api.banCard(item.id, "代理端封禁")],
        unban: ["解封卡密", () => api.unbanCard(item.id, "代理端解封")],
        reset: ["重置设备", () => api.resetDevice(item.id, "代理端重置设备")],
        delete: ["删除卡密", () => api.deleteCard(item.id)]
      };
      const [title, task] = confirmMap[action] || [];
      Alert.alert(title, item.card_key, [
        { text: "取消", style: "cancel" },
        {
          text: "确认",
          style: action === "delete" ? "destructive" : "default",
          onPress: async () => {
            try {
              await task();
              notify("操作完成", item.card_key);
              await load();
            } catch (error) {
              notify("操作失败", errText(error));
            }
          }
        }
      ]);
    } catch (error) {
      notify("操作失败", errText(error));
    }
  }

  return (
    <Screen refreshing={loading}>
      <ScrollView
        contentContainerStyle={styles.wrap}
        keyboardShouldPersistTaps="handled"
        refreshControl={<RefreshControl refreshing={loading} onRefresh={() => recentOnly ? showRecentCreated() : load({ page: 1 })} />}
      >
        <SectionTitle
          title="我的卡密"
          right={<Button title="刷新" icon={RefreshCw} compact variant="secondary" onPress={() => load()} loading={loading} />}
        />

        <Card>
          <Field label="卡密关键词" value={filters.cardKey} onChangeText={(cardKey) => setFilters((x) => ({ ...x, cardKey }))} placeholder="WK..." />
          <Field label="设备 ID" value={filters.deviceId} onChangeText={(deviceId) => setFilters((x) => ({ ...x, deviceId }))} placeholder="设备 ID" />
          <Text style={styles.filterLabel}>快捷筛选</Text>
          <Row>
            <Chip label="新建" selected={filters.status === "new"} onPress={() => applyQuickFilter("new")} />
            <Chip label="已激活" selected={filters.status === "active"} onPress={() => applyQuickFilter("active")} />
            <Chip label="已过期" selected={filters.status === "expired"} onPress={() => applyQuickFilter("expired")} tone="danger" />
            <Chip label="已封禁" selected={filters.status === "banned"} onPress={() => applyQuickFilter("banned")} tone="danger" />
            <Chip label="永久卡" selected={filters.planType === "lifetime"} onPress={() => applyQuickFilter("lifetime")} />
            <Chip label="刚生成" selected={recentOnly} onPress={showRecentCreated} tone="accent" />
          </Row>
          <Text style={styles.filterLabel}>状态</Text>
          <Row>{statusOptions.map((item) => <Chip key={item.value || "all"} label={item.label} selected={filters.status === item.value} onPress={() => setFilters((x) => ({ ...x, status: item.value }))} />)}</Row>
          <Text style={styles.filterLabel}>套餐</Text>
          <Row>{cardPlanOptions.map((item) => <Chip key={item.value || "all"} label={item.label} selected={filters.planType === item.value} onPress={() => setFilters((x) => ({ ...x, planType: item.value }))} />)}</Row>
          <Row style={styles.queryRow}>
            <Button title="查询" icon={Search} onPress={() => { clearSelected(); load({ page: 1 }); }} />
            <Button title="清空筛选" icon={RefreshCw} onPress={resetFilters} variant="secondary" />
            <Button title="导出" icon={Share2} onPress={exportCards} variant="secondary" />
            <Button title="清理过期" icon={Trash2} onPress={cleanupExpired} variant="danger" />
          </Row>
        </Card>

        <View style={styles.pageHeader}>
          <Text style={styles.total}>{recentOnly ? "仅看刚生成 · " : ""}共 {total} 条，已选 {selectedKeys.length} 条</Text>
          <Text style={styles.pageText}>第 {currentPage} / {totalPages} 页</Text>
        </View>
        <Row style={styles.pager}>
          <Button title="上一页" compact variant="secondary" disabled={!canPrev || loading} onPress={() => load({ page: currentPage - 1 })} />
          <Button title="下一页" compact variant="secondary" disabled={!canNext || loading} onPress={() => load({ page: currentPage + 1 })} />
          <Button title="选本页" compact variant="secondary" disabled={!rows.length} onPress={selectCurrentPage} />
          <Button title="清空" compact variant="secondary" disabled={!selectedRows.length} onPress={clearSelected} />
        </Row>

        {selectedRows.length ? (
          <Card style={styles.batchCard}>
            <Text style={styles.batchTitle}>已跨页选择 {selectedRows.length} 张</Text>
            <Row>
              <Button title="复制" icon={Copy} compact variant="secondary" onPress={exportCards} />
              <Button title="封禁" icon={Ban} compact variant="danger" onPress={() => runBatchAction("ban")} />
              <Button title="解封" icon={CheckCircle2} compact variant="warning" onPress={() => runBatchAction("unban")} />
              <Button title="重置设备" icon={RefreshCw} compact variant="warning" onPress={() => runBatchAction("reset")} />
              <Button title="删除" icon={Trash2} compact variant="danger" onPress={() => runBatchAction("delete")} />
            </Row>
          </Card>
        ) : null}

        {rows.length ? rows.map((item) => (
          <CardRow
            key={item.card_key || String(item.id)}
            item={item}
            selected={!!selected[item.card_key]}
            onToggle={() => toggle(item)}
            onAction={runAction}
          />
        )) : <EmptyState />}
      </ScrollView>
    </Screen>
  );
}

const styles = StyleSheet.create({
  wrap: {
    padding: spacing.lg,
    paddingBottom: spacing.xl
  },
  chip: {
    minHeight: 34,
    borderRadius: 8,
    borderWidth: 1,
    borderColor: colors.line,
    backgroundColor: colors.surfaceAlt,
    paddingHorizontal: spacing.md,
    alignItems: "center",
    justifyContent: "center"
  },
  chipText: {
    color: colors.muted,
    fontWeight: "800"
  },
  filterLabel: {
    color: colors.muted,
    fontWeight: "800",
    marginTop: spacing.sm,
    marginBottom: spacing.xs
  },
  queryRow: {
    marginTop: spacing.md
  },
  pageHeader: {
    flexDirection: "row",
    justifyContent: "space-between",
    alignItems: "center",
    gap: spacing.sm,
    marginBottom: spacing.sm
  },
  total: {
    color: colors.muted,
    fontWeight: "800"
  },
  pageText: {
    color: colors.muted,
    fontWeight: "800"
  },
  pager: {
    marginBottom: spacing.md
  },
  batchCard: {
    padding: spacing.md,
    marginBottom: spacing.md
  },
  batchTitle: {
    color: colors.ink,
    fontWeight: "900",
    marginBottom: spacing.sm
  },
  cardRow: {
    padding: spacing.md
  },
  cardTop: {
    flexDirection: "row",
    alignItems: "center",
    gap: spacing.sm
  },
  cardTitleWrap: {
    flex: 1,
    minWidth: 0
  },
  cardKey: {
    color: colors.ink,
    fontWeight: "900"
  },
  cardMeta: {
    color: colors.muted,
    marginTop: 2,
    fontSize: 12
  },
  selectBox: {
    width: 48,
    minHeight: 30,
    borderRadius: 6,
    borderWidth: 1,
    borderColor: colors.line,
    alignItems: "center",
    justifyContent: "center",
    backgroundColor: colors.surfaceAlt
  },
  selectBoxOn: {
    borderColor: colors.primary,
    backgroundColor: colors.primarySoft
  },
  selectText: {
    color: colors.muted,
    fontSize: 12,
    fontWeight: "800"
  },
  selectTextOn: {
    color: colors.primary
  },
  cardInfoGrid: {
    marginTop: spacing.md,
    gap: spacing.xs
  },
  infoText: {
    color: colors.muted
  },
  actions: {
    marginTop: spacing.md
  }
});
