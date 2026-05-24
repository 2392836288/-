import React, { useState } from "react";
import { KeyboardAvoidingView, Platform, ScrollView, StyleSheet, Text, View } from "react-native";
import { KeyRound, LogIn } from "lucide-react-native";
import { api, DEFAULT_API_BASE_URL } from "../api";
import { Button, Card, Field } from "../components/Primitives";
import { colors, spacing, typography } from "../theme";
import { errText } from "../utils";

export default function AgentLoginScreen({ onLogin, notify }) {
  const [token, setToken] = useState("");
  const [loading, setLoading] = useState(false);

  async function submit() {
    setLoading(true);
    try {
      const value = token.trim();
      if (!value) throw new Error("请输入代理令牌");
      api.setConfig({ baseUrl: DEFAULT_API_BASE_URL, token: value });
      const data = await api.me();
      const profile = data?.me || { username: "agent" };
      await onLogin({
        baseUrl: DEFAULT_API_BASE_URL,
        token: value,
        profile,
        savedAt: new Date().toISOString()
      });
    } catch (error) {
      notify("登录失败", errText(error));
    } finally {
      setLoading(false);
    }
  }

  return (
    <KeyboardAvoidingView style={styles.full} behavior={Platform.OS === "ios" ? "padding" : undefined}>
      <ScrollView contentContainerStyle={styles.wrap} keyboardShouldPersistTaps="handled">
        <View style={styles.hero}>
          <View style={styles.logo}>
            <KeyRound size={28} color="#fff" />
          </View>
          <Text style={styles.title}>WhizKid 代理端</Text>
          <Text style={styles.subtitle}>安卓 / iOS 工作台</Text>
        </View>

        <Card>
          <Field label="代理令牌" value={token} onChangeText={setToken} placeholder="请输入代理令牌" secureTextEntry />
          <Button title="进入代理端" icon={LogIn} onPress={submit} loading={loading} />
        </Card>
      </ScrollView>
    </KeyboardAvoidingView>
  );
}

const styles = StyleSheet.create({
  full: {
    flex: 1,
    backgroundColor: colors.bg
  },
  wrap: {
    flexGrow: 1,
    padding: spacing.lg,
    justifyContent: "center"
  },
  hero: {
    alignItems: "center",
    marginBottom: spacing.xl
  },
  logo: {
    width: 60,
    height: 60,
    borderRadius: 12,
    backgroundColor: colors.primary,
    alignItems: "center",
    justifyContent: "center",
    marginBottom: spacing.md
  },
  title: {
    color: colors.ink,
    fontSize: typography.title,
    fontWeight: "900"
  },
  subtitle: {
    color: colors.muted,
    marginTop: spacing.xs,
    fontWeight: "700"
  },
});
