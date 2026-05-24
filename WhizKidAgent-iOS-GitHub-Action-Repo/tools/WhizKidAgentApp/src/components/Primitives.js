import React from "react";
import { ActivityIndicator, Modal, Pressable, ScrollView, StyleSheet, Text, TextInput, View } from "react-native";
import { X } from "lucide-react-native";
import { colors, radii, spacing, typography } from "../theme";

export function Screen({ children, refreshing = false }) {
  return (
    <View style={styles.screen}>
      {refreshing ? (
        <View style={styles.loadingBar}>
          <ActivityIndicator size="small" color={colors.primary} />
        </View>
      ) : null}
      {children}
    </View>
  );
}

export function Card({ children, style }) {
  return <View style={[styles.card, style]}>{children}</View>;
}

export function SectionTitle({ title, right }) {
  return (
    <View style={styles.sectionTitle}>
      <Text style={styles.sectionText}>{title}</Text>
      {right}
    </View>
  );
}

export function Field({ label, value, onChangeText, placeholder, secureTextEntry, keyboardType, multiline, autoCapitalize = "none" }) {
  return (
    <View style={styles.fieldWrap}>
      {label ? <Text style={styles.label}>{label}</Text> : null}
      <TextInput
        value={value}
        onChangeText={onChangeText}
        placeholder={placeholder}
        placeholderTextColor="#9AA39A"
        secureTextEntry={secureTextEntry}
        keyboardType={keyboardType}
        multiline={multiline}
        autoCapitalize={autoCapitalize}
        style={[styles.input, multiline ? styles.multiline : null]}
      />
    </View>
  );
}

export function Button({ title, onPress, icon: Icon, variant = "primary", disabled, compact, loading }) {
  const variantStyle = styles[`button_${variant}`] || styles.button_primary;
  const textStyle = styles[`buttonText_${variant}`] || styles.buttonText_primary;
  return (
    <Pressable
      onPress={disabled || loading ? undefined : onPress}
      style={({ pressed }) => [
        styles.button,
        compact ? styles.buttonCompact : null,
        variantStyle,
        disabled ? styles.buttonDisabled : null,
        pressed && !disabled ? styles.buttonPressed : null
      ]}
    >
      {loading ? <ActivityIndicator size="small" color={textStyle.color} /> : Icon ? <Icon size={16} color={textStyle.color} /> : null}
      <Text numberOfLines={1} adjustsFontSizeToFit style={[styles.buttonText, textStyle]}>{title}</Text>
    </Pressable>
  );
}

export function IconButton({ onPress, icon: Icon, label, tone = "primary" }) {
  const toneColor = tone === "danger" ? colors.danger : tone === "warning" ? colors.accent : colors.primary;
  return (
    <Pressable onPress={onPress} accessibilityLabel={label} style={({ pressed }) => [styles.iconButton, pressed ? styles.buttonPressed : null]}>
      <Icon size={18} color={toneColor} />
    </Pressable>
  );
}

export function Badge({ meta, text }) {
  const data = meta || { text, color: colors.muted, bg: colors.surfaceAlt };
  return (
    <View style={[styles.badge, { backgroundColor: data.bg }]}>
      <Text style={[styles.badgeText, { color: data.color }]} numberOfLines={1}>{data.text}</Text>
    </View>
  );
}

export function Metric({ label, value, tone = "primary" }) {
  const toneColor = tone === "accent" ? colors.accent : tone === "danger" ? colors.danger : tone === "violet" ? colors.violet : colors.primary;
  return (
    <Card style={styles.metric}>
      <Text style={styles.metricLabel} numberOfLines={1}>{label}</Text>
      <Text style={[styles.metricValue, { color: toneColor }]} numberOfLines={1} adjustsFontSizeToFit>{String(value ?? "-")}</Text>
    </Card>
  );
}

export function Row({ children, style }) {
  return <View style={[styles.row, style]}>{children}</View>;
}

export function EmptyState({ text = "暂无数据" }) {
  return <Text style={styles.empty}>{text}</Text>;
}

export function Sheet({ visible, title, onClose, children }) {
  return (
    <Modal visible={visible} transparent animationType="slide" onRequestClose={onClose}>
      <View style={styles.sheetBackdrop}>
        <View style={styles.sheet}>
          <View style={styles.sheetHead}>
            <Text style={styles.sheetTitle}>{title}</Text>
            <IconButton icon={X} label="关闭" onPress={onClose} />
          </View>
          <ScrollView keyboardShouldPersistTaps="handled">{children}</ScrollView>
        </View>
      </View>
    </Modal>
  );
}

const styles = StyleSheet.create({
  screen: {
    flex: 1,
    backgroundColor: colors.bg
  },
  loadingBar: {
    height: 3,
    alignItems: "center",
    justifyContent: "center"
  },
  card: {
    backgroundColor: colors.surface,
    borderColor: colors.line,
    borderWidth: 1,
    borderRadius: radii.md,
    padding: spacing.lg,
    marginBottom: spacing.md,
    shadowColor: colors.shadow,
    shadowOpacity: 0.08,
    shadowOffset: { width: 0, height: 3 },
    shadowRadius: 8,
    elevation: 1
  },
  sectionTitle: {
    flexDirection: "row",
    alignItems: "center",
    justifyContent: "space-between",
    marginBottom: spacing.md
  },
  sectionText: {
    color: colors.ink,
    fontSize: typography.section,
    fontWeight: "800"
  },
  fieldWrap: {
    marginBottom: spacing.md
  },
  label: {
    color: colors.muted,
    fontSize: typography.small,
    marginBottom: spacing.xs,
    fontWeight: "700"
  },
  input: {
    minHeight: 44,
    borderRadius: radii.sm,
    borderWidth: 1,
    borderColor: colors.line,
    backgroundColor: colors.surface,
    color: colors.ink,
    paddingHorizontal: spacing.md,
    fontSize: typography.body
  },
  multiline: {
    minHeight: 96,
    paddingTop: spacing.md,
    textAlignVertical: "top"
  },
  button: {
    minHeight: 42,
    borderRadius: radii.sm,
    borderWidth: 1,
    paddingHorizontal: spacing.md,
    flexDirection: "row",
    alignItems: "center",
    justifyContent: "center",
    gap: spacing.sm,
    flexShrink: 1
  },
  buttonCompact: {
    minHeight: 34,
    paddingHorizontal: spacing.sm
  },
  button_primary: {
    backgroundColor: colors.primary,
    borderColor: colors.primary
  },
  button_secondary: {
    backgroundColor: colors.surface,
    borderColor: colors.line
  },
  button_warning: {
    backgroundColor: colors.accentSoft,
    borderColor: colors.accent
  },
  button_danger: {
    backgroundColor: colors.dangerSoft,
    borderColor: colors.danger
  },
  buttonDisabled: {
    opacity: 0.45
  },
  buttonPressed: {
    opacity: 0.78
  },
  buttonText: {
    fontWeight: "800",
    fontSize: 14
  },
  buttonText_primary: {
    color: "#FFFFFF"
  },
  buttonText_secondary: {
    color: colors.ink
  },
  buttonText_warning: {
    color: colors.warning
  },
  buttonText_danger: {
    color: colors.danger
  },
  iconButton: {
    width: 36,
    height: 36,
    borderRadius: radii.sm,
    backgroundColor: colors.surfaceAlt,
    alignItems: "center",
    justifyContent: "center"
  },
  badge: {
    minHeight: 24,
    borderRadius: radii.sm,
    paddingHorizontal: spacing.sm,
    alignItems: "center",
    justifyContent: "center"
  },
  badgeText: {
    fontWeight: "800",
    fontSize: typography.small
  },
  metric: {
    flex: 1,
    minWidth: 148,
    marginBottom: spacing.sm
  },
  metricLabel: {
    color: colors.muted,
    fontSize: typography.small,
    marginBottom: spacing.xs,
    fontWeight: "700"
  },
  metricValue: {
    color: colors.primary,
    fontSize: 24,
    fontWeight: "900"
  },
  row: {
    flexDirection: "row",
    flexWrap: "wrap",
    gap: spacing.sm,
    alignItems: "center"
  },
  empty: {
    color: colors.muted,
    paddingVertical: spacing.lg,
    textAlign: "center"
  },
  sheetBackdrop: {
    flex: 1,
    justifyContent: "flex-end",
    backgroundColor: "rgba(0,0,0,0.28)"
  },
  sheet: {
    maxHeight: "86%",
    backgroundColor: colors.bg,
    borderTopLeftRadius: radii.lg,
    borderTopRightRadius: radii.lg,
    padding: spacing.lg
  },
  sheetHead: {
    flexDirection: "row",
    alignItems: "center",
    justifyContent: "space-between",
    marginBottom: spacing.md
  },
  sheetTitle: {
    color: colors.ink,
    fontSize: typography.section,
    fontWeight: "900"
  }
});
