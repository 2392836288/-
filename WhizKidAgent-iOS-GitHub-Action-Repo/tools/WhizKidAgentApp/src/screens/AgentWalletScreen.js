import React, { useCallback, useEffect, useMemo, useState } from "react";
import { Pressable, RefreshControl, ScrollView, StyleSheet, Text, View } from "react-native";
import { RefreshCw, Search } from "lucide-react-native";
import { Button, Card, EmptyState, Row, Screen, SectionTitle } from "../components/Primitives";
import { colors, spacing } from "../theme";
import { compactText, errText, formatDate, money, remarkLabel, walletTypeLabel } from "../utils";

function WalletRow({ item }) {
  const amount = Number(item.change_amount || 0);
  const positive = amount > 0;
  return (
    <Card style={styles.rowCard}>
      <View style={styles.rowTop}>
        <View style={styles.rowMain}>
          <Text style={[styles.amount, positive ? styles.amountPlus : styles.amountMinus]}>
            {positive ? "+" : ""}¥{money(amount)}
          </Text>
          <Text style={styles.remark} numberOfLines={1}>{compactText(remarkLabel(item.remark), 32)}</Text>
        </View>
        <Text style={styles.type}>{walletTypeLabel(item.type)}</Text>
      </View>
      <View style={styles.balanceRow}>
        <Text style={styles.balanceText}>前 ¥{money(item.balance_before)}</Text>
        <Text style={styles.balanceText}>后 ¥{money(item.balance_after)}</Text>
      </View>
      <Text style={styles.time}>{formatDate(item.created_at)}</Text>
    </Card>
  );
}

function Chip({ label, selected, onPress, tone = "primary" }) {
  const selectedColor = tone === "danger" ? colors.danger : tone === "accent" ? colors.accent : colors.primary;
  return (
    <Pressable onPress={onPress} style={[styles.chip, selected ? { borderColor: selectedColor, backgroundColor: colors.surface } : null]}>
      <Text style={[styles.chipText, selected ? { color: selectedColor } : null]} numberOfLines={1}>{label}</Text>
    </Pressable>
  );
}

export default function AgentWalletScreen({ api, notify }) {
  const [page, setPage] = useState(1);
  const [pageSize] = useState(20);
  const [rows, setRows] = useState([]);
  const [total, setTotal] = useState(0);
  const [loading, setLoading] = useState(false);
  const [typeFilter, setTypeFilter] = useState("");
  const [rangeFilter, setRangeFilter] = useState("all");

  const totalPages = Math.max(1, Math.ceil(total / pageSize));
  const canPrev = page > 1;
  const canNext = page < totalPages;
  const visibleRows = useMemo(() => {
    const now = new Date();
    const start = new Date(now);
    if (rangeFilter === "today") start.setHours(0, 0, 0, 0);
    if (rangeFilter === "week") start.setDate(start.getDate() - 7);
    return rows.filter((item) => {
      if (typeFilter && String(item.type || "") !== typeFilter) return false;
      if (rangeFilter === "all") return true;
      const created = new Date(item.created_at);
      if (Number.isNaN(created.getTime())) return false;
      return created >= start;
    });
  }, [rows, typeFilter, rangeFilter]);

  const load = useCallback(async (nextPage = page) => {
    setLoading(true);
    try {
      const data = await api.walletLogs({ page: nextPage, pageSize });
      setRows(data?.list || []);
      setTotal(Number(data?.total || 0));
      setPage(nextPage);
    } catch (error) {
      notify("流水加载失败", errText(error));
    } finally {
      setLoading(false);
    }
  }, [api, notify, page, pageSize]);

  useEffect(() => {
    load(1);
  }, []);

  return (
    <Screen refreshing={loading}>
      <ScrollView
        contentContainerStyle={styles.wrap}
        refreshControl={<RefreshControl refreshing={loading} onRefresh={() => load(1)} />}
      >
        <SectionTitle
          title="钱包流水"
          right={<Button title="刷新" icon={RefreshCw} compact variant="secondary" onPress={() => load(page)} loading={loading} />}
        />

        <Card>
          <View style={styles.summary}>
            <Text style={styles.summaryText}>共 {total} 条</Text>
            <Text style={styles.summaryText}>第 {page} / {totalPages} 页</Text>
          </View>
          <Text style={styles.filterLabel}>类型筛选</Text>
          <Row style={styles.filterRow}>
            <Chip label="全部" selected={!typeFilter} onPress={() => setTypeFilter("")} />
            <Chip label="充值" selected={typeFilter === "recharge"} onPress={() => setTypeFilter("recharge")} tone="accent" />
            <Chip label="扣款" selected={typeFilter === "deduct"} onPress={() => setTypeFilter("deduct")} tone="danger" />
            <Chip label="调整" selected={typeFilter === "adjust"} onPress={() => setTypeFilter("adjust")} />
          </Row>
          <Text style={styles.filterLabel}>时间范围</Text>
          <Row style={styles.filterRow}>
            <Chip label="今日" selected={rangeFilter === "today"} onPress={() => setRangeFilter("today")} tone="accent" />
            <Chip label="近7天" selected={rangeFilter === "week"} onPress={() => setRangeFilter("week")} />
            <Chip label="全部" selected={rangeFilter === "all"} onPress={() => setRangeFilter("all")} />
          </Row>
          <Row>
            <Button title="上一页" compact variant="secondary" disabled={!canPrev || loading} onPress={() => load(page - 1)} />
            <Button title="下一页" compact variant="secondary" disabled={!canNext || loading} onPress={() => load(page + 1)} />
            <Button title="第一页" compact icon={Search} variant="secondary" disabled={page === 1 || loading} onPress={() => load(1)} />
            <Button title="清空筛选" compact variant="secondary" disabled={!typeFilter && rangeFilter === "all" && page === 1} onPress={() => { setTypeFilter(""); setRangeFilter("all"); load(1); }} />
          </Row>
        </Card>

        {visibleRows.length
          ? visibleRows.map((item) => <WalletRow key={String(item.id)} item={item} />)
          : <EmptyState text={rows.length ? "当前页没有匹配流水" : "暂无流水"} />}
      </ScrollView>
    </Screen>
  );
}

const styles = StyleSheet.create({
  wrap: {
    padding: spacing.lg,
    paddingBottom: spacing.xl
  },
  summary: {
    flexDirection: "row",
    justifyContent: "space-between",
    marginBottom: spacing.md
  },
  summaryText: {
    color: colors.muted,
    fontWeight: "800"
  },
  filterLabel: {
    color: colors.muted,
    fontWeight: "800",
    marginBottom: spacing.xs
  },
  filterRow: {
    marginBottom: spacing.md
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
  rowCard: {
    padding: spacing.md
  },
  rowTop: {
    flexDirection: "row",
    alignItems: "flex-start",
    justifyContent: "space-between",
    gap: spacing.md
  },
  rowMain: {
    flex: 1,
    minWidth: 0
  },
  amount: {
    fontSize: 20,
    fontWeight: "900"
  },
  amountPlus: {
    color: colors.success
  },
  amountMinus: {
    color: colors.danger
  },
  remark: {
    color: colors.muted,
    marginTop: 2
  },
  type: {
    color: colors.ink,
    fontWeight: "800"
  },
  balanceRow: {
    flexDirection: "row",
    gap: spacing.md,
    marginTop: spacing.md
  },
  balanceText: {
    color: colors.muted,
    fontWeight: "700"
  },
  time: {
    color: colors.muted,
    marginTop: spacing.sm,
    fontSize: 12
  }
});
