import React, { useCallback, useEffect, useState } from "react";
import { RefreshControl, ScrollView, StyleSheet, Text, View } from "react-native";
import { CreditCard, RefreshCw, WalletCards } from "lucide-react-native";
import { Badge, Button, Card, EmptyState, Metric, Row, Screen, SectionTitle } from "../components/Primitives";
import { colors, spacing } from "../theme";
import { compactText, errText, formatDate, money, planLabel, remarkLabel, statusMeta, walletTypeLabel } from "../utils";

function isToday(value) {
  const date = new Date(value);
  if (Number.isNaN(date.getTime())) return false;
  const now = new Date();
  return date.getFullYear() === now.getFullYear() && date.getMonth() === now.getMonth() && date.getDate() === now.getDate();
}

export default function AgentHomeScreen({ api, session, notify, goTab }) {
  const [me, setMe] = useState(session?.profile || null);
  const [logs, setLogs] = useState([]);
  const [cards, setCards] = useState(null);
  const [recentCards, setRecentCards] = useState([]);
  const [loading, setLoading] = useState(false);

  const load = useCallback(async () => {
    setLoading(true);
    try {
      const [meData, logData, cardData] = await Promise.all([
        api.me(),
        api.walletLogs({ page: 1, pageSize: 50 }),
        api.myCards({ page: 1, pageSize: 5 }).catch(() => null)
      ]);
      setMe(meData?.me || null);
      setLogs(logData?.list || []);
      setCards(cardData);
      setRecentCards(cardData?.list || []);
    } catch (error) {
      notify("加载失败", errText(error));
    } finally {
      setLoading(false);
    }
  }, [api, notify]);

  useEffect(() => {
    load();
  }, [load]);

  const todayLogs = logs.filter((item) => isToday(item.created_at));
  const todayDeduct = todayLogs
    .filter((item) => Number(item.change_amount || 0) < 0 || String(item.type || "") === "deduct")
    .reduce((sum, item) => sum + Math.abs(Number(item.change_amount || 0)), 0);
  const todayCards = todayLogs.filter((item) => /开卡|create cards/i.test(remarkLabel(item.remark))).length;

  return (
    <Screen refreshing={loading}>
      <ScrollView
        contentContainerStyle={styles.wrap}
        refreshControl={<RefreshControl refreshing={loading} onRefresh={load} />}
      >
        <SectionTitle
          title="代理首页"
          right={<Button title="刷新" icon={RefreshCw} compact variant="secondary" onPress={load} loading={loading} />}
        />

        <Card>
          <View style={styles.meTop}>
            <View>
              <Text style={styles.agentName}>{me?.username || "-"}</Text>
              <Text style={styles.agentSub}>代理 ID：{me?.id ?? "-"}</Text>
            </View>
            <Badge meta={statusMeta(me?.status)} />
          </View>
        </Card>

        <Row>
          <Metric label="今日开卡" value={todayCards} tone="violet" />
          <Metric label="今日扣款" value={`¥${money(todayDeduct)}`} tone="danger" />
          <Metric label="当前余额" value={`¥${money(me?.balance)}`} tone="accent" />
          <Metric label="最近开卡" value={recentCards[0] ? planLabel(recentCards[0].plan_type) : "-"} tone="primary" />
        </Row>

        <Card>
          <SectionTitle title="快捷操作" />
          <Row>
            <Button title="立即开卡" icon={CreditCard} onPress={() => goTab("create")} />
            <Button title="我的卡密" icon={WalletCards} onPress={() => goTab("cards")} variant="secondary" />
          </Row>
        </Card>

        <Card>
          <SectionTitle title="最近流水" right={<Button title="全部" compact variant="secondary" onPress={() => goTab("wallet")} />} />
          {logs.length ? logs.slice(0, 5).map((item) => (
            <View key={String(item.id)} style={styles.logRow}>
              <View style={styles.logMain}>
                <Text style={styles.logValue}>¥{money(item.change_amount)} · {walletTypeLabel(item.type)}</Text>
                <Text style={styles.logSub} numberOfLines={1}>{compactText(remarkLabel(item.remark), 30)}</Text>
              </View>
              <Text style={styles.logTime}>{formatDate(item.created_at)}</Text>
            </View>
          )) : <EmptyState text="暂无流水" />}
        </Card>

        <Card>
          <SectionTitle title="最近开卡" right={<Button title="查看" compact variant="secondary" onPress={() => goTab("cards")} />} />
          {recentCards.length ? recentCards.slice(0, 3).map((item) => (
            <View key={String(item.id || item.card_key)} style={styles.logRow}>
              <View style={styles.logMain}>
                <Text selectable style={styles.logValue} numberOfLines={1}>{item.card_key}</Text>
                <Text style={styles.logSub} numberOfLines={1}>{planLabel(item.plan_type)} · {formatDate(item.created_at)}</Text>
              </View>
              <Badge meta={statusMeta(item.status)} />
            </View>
          )) : <EmptyState text="暂无最近开卡" />}
        </Card>
      </ScrollView>
    </Screen>
  );
}

const styles = StyleSheet.create({
  wrap: {
    padding: spacing.lg,
    paddingBottom: spacing.xl
  },
  meTop: {
    flexDirection: "row",
    justifyContent: "space-between",
    alignItems: "center",
    gap: spacing.md
  },
  agentName: {
    color: colors.ink,
    fontSize: 20,
    fontWeight: "900"
  },
  agentSub: {
    color: colors.muted,
    marginTop: spacing.xs
  },
  logRow: {
    minHeight: 52,
    borderBottomWidth: 1,
    borderBottomColor: colors.line,
    flexDirection: "row",
    alignItems: "center",
    gap: spacing.md
  },
  logMain: {
    flex: 1
  },
  logValue: {
    color: colors.ink,
    fontWeight: "900"
  },
  logSub: {
    color: colors.muted,
    marginTop: 2
  },
  logTime: {
    color: colors.muted,
    fontSize: 12,
    maxWidth: 126
  }
});
