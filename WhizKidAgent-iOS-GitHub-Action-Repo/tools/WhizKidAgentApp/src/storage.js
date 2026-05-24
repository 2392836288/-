import { Platform } from "react-native";
import AsyncStorage from "@react-native-async-storage/async-storage";
import * as SecureStore from "expo-secure-store";

const SESSION_KEY = "wk_agent_app_session_v1";
const PREF_KEY = "wk_agent_app_preferences_v1";

async function canUseSecureStore() {
  if (Platform.OS === "web") return false;
  try {
    return await SecureStore.isAvailableAsync();
  } catch {
    return false;
  }
}

async function readValue(key) {
  if (await canUseSecureStore()) {
    const value = await SecureStore.getItemAsync(key);
    if (value != null) return value;
  }
  return AsyncStorage.getItem(key);
}

async function writeValue(key, value) {
  const text = value == null ? "" : String(value);
  if (await canUseSecureStore()) {
    await SecureStore.setItemAsync(key, text);
  }
  await AsyncStorage.setItem(key, text);
}

async function deleteValue(key) {
  if (await canUseSecureStore()) {
    await SecureStore.deleteItemAsync(key);
  }
  await AsyncStorage.removeItem(key);
}

function parseJson(text, fallback) {
  try {
    return text ? JSON.parse(text) : fallback;
  } catch {
    return fallback;
  }
}

export async function loadSession() {
  return parseJson(await readValue(SESSION_KEY), null);
}

export async function saveSession(session) {
  await writeValue(SESSION_KEY, JSON.stringify(session || null));
}

export async function clearSession() {
  await deleteValue(SESSION_KEY);
}

export async function loadPreferences() {
  return {
    biometricEnabled: false,
    ...(parseJson(await readValue(PREF_KEY), {}) || {})
  };
}

export async function savePreferences(preferences) {
  await writeValue(PREF_KEY, JSON.stringify(preferences || {}));
}
