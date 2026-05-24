import React, { useCallback, useEffect, useMemo, useRef, useState } from "react";
import { Alert, Platform, Pressable, StatusBar, StyleSheet, Text, View } from "react-native";
import { SafeAreaProvider, SafeAreaView } from "react-native-safe-area-context";
import * as LocalAuthentication from "expo-local-authentication";
import { CreditCard, Home, KeyRound, LogOut, ScrollText, Settings, ShieldCheck, WalletCards } from "lucide-react-native";
import { api, configureApi, DEFAULT_API_BASE_URL, setUnauthorizedHandler } from "./src/api";
import { clearSession, loadPreferences, loadSession, savePreferences, saveSession } from "./src/storage";
import { colors, spacing, typography } from "./src/theme";
import LoginScreen from "./src/screens/AgentLoginScreen";
import HomeScreen from "./src/screens/AgentHomeScreen";
import CreateScreen from "./src/screens/AgentCreateScreen";
import CardsScreen from "./src/screens/AgentCardsScreen";
import WalletScreen from "./src/screens/AgentWalletScreen";
import SettingsScreen from "./src/screens/AgentSettingsScreen";

const tabs = [
  { key: "home", label: "首页", icon: Home, component: HomeScreen },
  { key: "create", label: "开卡", icon: CreditCard, component: CreateScreen },
  { key: "cards", label: "卡密", icon: WalletCards, component: CardsScreen },
  { key: "wallet", label: "流水", icon: ScrollText, component: WalletScreen },
  { key: "settings", label: "设置", icon: Settings, component: SettingsScreen }
];

function Header({ session, onLogout }) {
  return (
    <View style={styles.header}>
      <View style={styles.brand}>
        <View style={styles.brandMark}>
          <ShieldCheck size={20} color="#fff" />
        </View>
        <View style={styles.brandCopy}>
          <Text style={styles.brandName}>WhizKid 代理端</Text>
          <Text style={styles.brandSub} numberOfLines={1}>{session?.profile?.username || "agent"}</Text>
        </View>
      </View>
      <Pressable onPress={onLogout} style={({ pressed }) => [styles.logout, pressed ? styles.pressed : null]}>
        <LogOut size={18} color={colors.danger} />
      </Pressable>
    </View>
  );
}

function TabBar({ active, onChange }) {
  return (
    <View style={styles.tabBar}>
      {tabs.map((tab) => {
        const Icon = tab.icon;
        const selected = tab.key === active;
        return (
          <Pressable
            key={tab.key}
            onPress={() => onChange(tab.key)}
            style={({ pressed }) => [styles.tabItem, selected ? styles.tabSelected : null, pressed ? styles.pressed : null]}
          >
            <Icon size={20} color={selected ? colors.primary : colors.muted} />
            <Text style={[styles.tabLabel, selected ? styles.tabLabelSelected : null]} numberOfLines={1}>{tab.label}</Text>
          </Pressable>
        );
      })}
    </View>
  );
}

function ToastBanner({ toast }) {
  if (!toast) return null;
  return (
    <View style={[styles.toast, toast.tone === "danger" ? styles.toastDanger : null]}>
      <Text style={styles.toastTitle}>{toast.title}</Text>
      {toast.message ? <Text style={styles.toastMessage}>{toast.message}</Text> : null}
    </View>
  );
}

function AppShell() {
  const [booting, setBooting] = useState(true);
  const [session, setSessionState] = useState(null);
  const [preferences, setPreferencesState] = useState({ biometricEnabled: false });
  const [activeTab, setActiveTab] = useState("home");
  const [locked, setLocked] = useState(false);
  const [toast, setToast] = useState(null);
  const toastTimer = useRef(null);
  const authExpiredRef = useRef(false);

  const notify = useCallback((title, message = "") => {
    if (toastTimer.current) clearTimeout(toastTimer.current);
    const text = String(message || "");
    const danger = /失败|错误|不足|无效|禁止|unauthorized|error|fail/i.test(`${title}\n${text}`);
    setToast({ title, message: text, tone: danger ? "danger" : "primary", id: Date.now() });
    toastTimer.current = setTimeout(() => setToast(null), danger ? 3800 : 2400);
  }, []);

  const setSession = useCallback(async (next) => {
    setSessionState(next);
    if (next) {
      configureApi({ baseUrl: next.baseUrl, token: next.token });
      await saveSession(next);
    } else {
      configureApi({ baseUrl: DEFAULT_API_BASE_URL, token: "" });
      await clearSession();
      setActiveTab("home");
    }
  }, []);

  const handleAuthExpired = useCallback(() => {
    if (authExpiredRef.current) return;
    authExpiredRef.current = true;
    Alert.alert("令牌失效", "请重新登录。", [
      {
        text: "重新登录",
        onPress: async () => {
          authExpiredRef.current = false;
          await setSession(null);
        }
      }
    ]);
  }, [setSession]);

  const setPreferences = useCallback(async (next) => {
    setPreferencesState(next);
    await savePreferences(next);
  }, []);

  const unlock = useCallback(async () => {
    if (Platform.OS === "web") {
      setLocked(false);
      return true;
    }
    const compatible = await LocalAuthentication.hasHardwareAsync();
    const enrolled = compatible ? await LocalAuthentication.isEnrolledAsync() : false;
    if (!compatible || !enrolled) {
      setLocked(false);
      return true;
    }
    const result = await LocalAuthentication.authenticateAsync({
      promptMessage: "解锁 WhizKid 代理端",
      cancelLabel: "取消"
    });
    setLocked(!result.success);
    return result.success;
  }, []);

  useEffect(() => {
    (async () => {
      const [savedSession, savedPreferences] = await Promise.all([loadSession(), loadPreferences()]);
      setPreferencesState(savedPreferences);
      if (savedSession?.token) {
        configureApi({ baseUrl: savedSession.baseUrl, token: savedSession.token });
        setSessionState(savedSession);
        if (savedPreferences.biometricEnabled) setLocked(true);
      }
      setBooting(false);
    })();
  }, []);

  useEffect(() => {
    if (!booting && locked) unlock();
  }, [booting, locked, unlock]);

  useEffect(() => () => {
    if (toastTimer.current) clearTimeout(toastTimer.current);
  }, []);

  useEffect(() => {
    setUnauthorizedHandler(handleAuthExpired);
    return () => setUnauthorizedHandler(null);
  }, [handleAuthExpired]);

  const confirmLogout = useCallback(() => {
    Alert.alert("退出登录", "确定退出当前代理账号？", [
      { text: "取消", style: "cancel" },
      { text: "退出", style: "destructive", onPress: () => setSession(null) }
    ]);
  }, [setSession]);

  const ActiveComponent = useMemo(() => tabs.find((tab) => tab.key === activeTab)?.component || HomeScreen, [activeTab]);

  if (booting) {
    return (
      <SafeAreaView style={styles.full}>
        <StatusBar barStyle="dark-content" />
        <View style={styles.center}>
          <KeyRound size={32} color={colors.primary} />
          <Text style={styles.bootText}>正在启动</Text>
        </View>
        <ToastBanner toast={toast} />
      </SafeAreaView>
    );
  }

  if (!session?.token) {
    return (
      <SafeAreaView style={styles.full}>
        <StatusBar barStyle="dark-content" />
        <LoginScreen onLogin={setSession} notify={notify} />
        <ToastBanner toast={toast} />
      </SafeAreaView>
    );
  }

  if (locked) {
    return (
      <SafeAreaView style={styles.full}>
        <View style={styles.center}>
          <ShieldCheck size={34} color={colors.primary} />
          <Text style={styles.bootText}>代理端已锁定</Text>
          <Pressable onPress={unlock} style={styles.unlockButton}>
            <Text style={styles.unlockText}>解锁</Text>
          </Pressable>
        </View>
        <ToastBanner toast={toast} />
      </SafeAreaView>
    );
  }

  const shared = {
    api,
    session,
    setSession,
    preferences,
    setPreferences,
    notify,
    goTab: setActiveTab
  };

  return (
    <SafeAreaView style={styles.full}>
      <StatusBar barStyle="dark-content" backgroundColor={colors.bg} />
      <Header session={session} onLogout={confirmLogout} />
      <View style={styles.content}>
        <ActiveComponent {...shared} />
      </View>
      <TabBar active={activeTab} onChange={setActiveTab} />
      <ToastBanner toast={toast} />
    </SafeAreaView>
  );
}

export default function NativeApp() {
  return (
    <SafeAreaProvider>
      <AppShell />
    </SafeAreaProvider>
  );
}

const styles = StyleSheet.create({
  full: {
    flex: 1,
    backgroundColor: colors.bg
  },
  center: {
    flex: 1,
    alignItems: "center",
    justifyContent: "center",
    gap: spacing.md
  },
  bootText: {
    color: colors.ink,
    fontSize: typography.section,
    fontWeight: "800"
  },
  unlockButton: {
    minWidth: 140,
    minHeight: 44,
    alignItems: "center",
    justifyContent: "center",
    borderRadius: 8,
    backgroundColor: colors.primary
  },
  unlockText: {
    color: "#fff",
    fontWeight: "900"
  },
  header: {
    minHeight: 64,
    paddingHorizontal: spacing.lg,
    flexDirection: "row",
    alignItems: "center",
    justifyContent: "space-between",
    borderBottomWidth: 1,
    borderBottomColor: colors.line,
    backgroundColor: colors.surface
  },
  brand: {
    flexDirection: "row",
    alignItems: "center",
    gap: spacing.sm,
    flex: 1
  },
  brandCopy: {
    flex: 1,
    minWidth: 0
  },
  brandMark: {
    width: 38,
    height: 38,
    borderRadius: 8,
    backgroundColor: colors.primary,
    alignItems: "center",
    justifyContent: "center"
  },
  brandName: {
    color: colors.ink,
    fontWeight: "900",
    fontSize: 16
  },
  brandSub: {
    color: colors.muted,
    fontSize: 12,
    marginTop: 2
  },
  logout: {
    width: 40,
    height: 40,
    alignItems: "center",
    justifyContent: "center",
    borderRadius: 8,
    backgroundColor: colors.dangerSoft
  },
  content: {
    flex: 1
  },
  tabBar: {
    minHeight: 66,
    flexDirection: "row",
    borderTopWidth: 1,
    borderTopColor: colors.line,
    backgroundColor: colors.surface,
    paddingHorizontal: spacing.xs,
    paddingBottom: Platform.OS === "android" ? spacing.xs : 0
  },
  tabItem: {
    flex: 1,
    alignItems: "center",
    justifyContent: "center",
    gap: 2,
    borderRadius: 8,
    marginVertical: spacing.xs
  },
  tabSelected: {
    backgroundColor: colors.primarySoft
  },
  tabLabel: {
    color: colors.muted,
    fontSize: 11,
    fontWeight: "800"
  },
  tabLabelSelected: {
    color: colors.primary
  },
  pressed: {
    opacity: 0.72
  },
  toast: {
    position: "absolute",
    left: spacing.lg,
    right: spacing.lg,
    top: spacing.md,
    zIndex: 50,
    elevation: 8,
    borderRadius: 8,
    borderWidth: 1,
    borderColor: colors.primary,
    backgroundColor: colors.primary,
    paddingHorizontal: spacing.md,
    paddingVertical: spacing.sm
  },
  toastDanger: {
    borderColor: colors.danger,
    backgroundColor: colors.danger
  },
  toastTitle: {
    color: "#fff",
    fontWeight: "900"
  },
  toastMessage: {
    color: "#fff",
    marginTop: 2
  }
});
