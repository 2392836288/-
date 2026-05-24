import React from "react";
import { Alert, Pressable, ScrollView, StyleSheet, Text, View } from "react-native";
import * as Clipboard from "expo-clipboard";
import { Copy, Fingerprint, LogOut } from "lucide-react-native";
import { Button, Card, Row, Screen, SectionTitle } from "../components/Primitives";
import { colors, spacing } from "../theme";
import { formatDate } from "../utils";

function ToggleRow({ title, subtitle, enabled, onPress }) {
  return (
    <Pressable onPress={onPress} style={styles.toggleRow}>
      <View style={styles.toggleText}>
        <Text style={styles.toggleTitle}>{title}</Text>
        {subtitle ? <Text style={styles.toggleSub}>{subtitle}</Text> : null}
      </View>
      <View style={[styles.switchTrack, enabled ? styles.switchOn : null]}>
        <View style={[styles.switchThumb, enabled ? styles.switchThumbOn : null]} />
      </View>
    </Pressable>
  );
}

export default function AgentSettingsScreen({ api, session, setSession, preferences, setPreferences, notify }) {
  async function copyToken() {
    await Clipboard.setStringAsync(session?.token || "");
    notify("已复制", "代理令牌已复制到剪贴板");
  }

  function logout() {
    Alert.alert("退出登录", "确认清除本机保存的代理令牌？", [
      { text: "取消", style: "cancel" },
      { text: "退出", style: "destructive", onPress: () => setSession(null) }
    ]);
  }

  return (
    <Screen>
      <ScrollView contentContainerStyle={styles.wrap}>
        <SectionTitle title="设置" />

        <Card>
          <Text style={styles.name}>{session?.profile?.username || "agent"}</Text>
          <Text style={styles.meta}>代理 ID：{session?.profile?.id ?? "-"}</Text>
          <Text style={styles.meta}>保存时间：{formatDate(session?.savedAt)}</Text>
          <Row style={styles.actionRow}>
            <Button title="复制令牌" icon={Copy} variant="secondary" onPress={copyToken} />
          </Row>
        </Card>

        <Card>
          <ToggleRow
            title="启动后生物识别锁定"
            subtitle="支持指纹或系统人脸识别的设备会先验证再进入"
            enabled={!!preferences?.biometricEnabled}
            onPress={() => setPreferences({ ...preferences, biometricEnabled: !preferences?.biometricEnabled })}
          />
          <View style={styles.iconHint}>
            <Fingerprint size={18} color={colors.primary} />
            <Text style={styles.hintText}>令牌保存在系统安全存储里，同时保留本机备份以兼容不同 Android 版本。</Text>
          </View>
        </Card>

        <Button title="退出登录" icon={LogOut} variant="danger" onPress={logout} />
      </ScrollView>
    </Screen>
  );
}

const styles = StyleSheet.create({
  wrap: {
    padding: spacing.lg,
    paddingBottom: spacing.xl
  },
  name: {
    color: colors.ink,
    fontSize: 20,
    fontWeight: "900"
  },
  meta: {
    color: colors.muted,
    marginTop: spacing.xs,
    fontWeight: "700"
  },
  actionRow: {
    marginTop: spacing.md
  },
  toggleRow: {
    minHeight: 58,
    flexDirection: "row",
    alignItems: "center",
    justifyContent: "space-between",
    gap: spacing.md
  },
  toggleText: {
    flex: 1,
    minWidth: 0
  },
  toggleTitle: {
    color: colors.ink,
    fontWeight: "900"
  },
  toggleSub: {
    color: colors.muted,
    marginTop: 2,
    lineHeight: 18
  },
  switchTrack: {
    width: 46,
    height: 28,
    borderRadius: 14,
    padding: 3,
    backgroundColor: colors.surfaceAlt,
    borderWidth: 1,
    borderColor: colors.line
  },
  switchOn: {
    backgroundColor: colors.primarySoft,
    borderColor: colors.primary
  },
  switchThumb: {
    width: 20,
    height: 20,
    borderRadius: 10,
    backgroundColor: colors.muted
  },
  switchThumbOn: {
    backgroundColor: colors.primary,
    transform: [{ translateX: 18 }]
  },
  iconHint: {
    flexDirection: "row",
    gap: spacing.sm,
    alignItems: "flex-start",
    marginTop: spacing.md
  },
  hintText: {
    color: colors.muted,
    flex: 1,
    lineHeight: 18
  },
});
