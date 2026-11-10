/*
 * ui.tsx - small building blocks shared by the screens.
 */
import React from 'react';
import { ActivityIndicator, Image, Pressable, SafeAreaView, ScrollView, StyleSheet, Text, TextInput, View, type ViewStyle } from 'react-native';
import { C } from './theme';
import { fromMinutes, friendlyTime, toMinutes, type IconName } from './protocol';

const ICON_IMAGES: Record<IconName | 'star' | 'home', number> = {
  tooth: require('../assets/icons/tooth.png'),
  bag: require('../assets/icons/bag.png'),
  book: require('../assets/icons/book.png'),
  bowl: require('../assets/icons/bowl.png'),
  moon: require('../assets/icons/moon.png'),
  ball: require('../assets/icons/ball.png'),
  star: require('../assets/icons/star.png'),
  home: require('../assets/icons/home.png'),
};

export function PixelIcon({ name, size = 32 }: { name: IconName | 'star' | 'home'; size?: number }) {
  // Pixel art: keep the edges crisp
  return <Image source={ICON_IMAGES[name]} style={{ width: size, height: size }} resizeMode="contain" />;
}

export function Screen({ title, onBack, right, children, scroll = true }: {
  title: string; onBack?: () => void; right?: React.ReactNode; children: React.ReactNode; scroll?: boolean;
}) {
  const body = <View style={s.body}>{children}</View>;
  return (
    <SafeAreaView style={s.safe}>
      <View style={s.header}>
        <View style={s.headerSide}>
          {onBack ? <Pressable accessibilityRole="button" onPress={onBack} hitSlop={12}><Text style={s.back}>‹ Back</Text></Pressable> : null}
        </View>
        <Text style={s.title} numberOfLines={1}>{title}</Text>
        <View style={[s.headerSide, { alignItems: 'flex-end' }]}>{right}</View>
      </View>
      {scroll ? <ScrollView contentContainerStyle={{ paddingBottom: 40 }}>{body}</ScrollView> : body}
    </SafeAreaView>
  );
}

export function Card({ children, style, onPress }: { children: React.ReactNode; style?: ViewStyle; onPress?: () => void }) {
  if (onPress) {
    return <Pressable accessibilityRole="button" onPress={onPress} style={({ pressed }) => [s.card, style, pressed && { opacity: 0.7 }]}>{children}</Pressable>;
  }
  return <View style={[s.card, style]}>{children}</View>;
}

export function Button({ label, onPress, kind = 'primary', disabled, busy }: {
  label: string; onPress: () => void; kind?: 'primary' | 'secondary' | 'danger'; disabled?: boolean; busy?: boolean;
}) {
  const bg = kind === 'primary' ? C.purple : kind === 'danger' ? '#FFF0F2' : C.card;
  const fg = kind === 'primary' ? '#fff' : kind === 'danger' ? C.red : C.purple;
  return (
    <Pressable accessibilityRole="button" disabled={disabled || busy} onPress={onPress}
      style={({ pressed }) => [s.button, { backgroundColor: bg, borderColor: kind === 'primary' ? C.purple : kind === 'danger' ? C.red : C.line },
        (disabled || pressed) && { opacity: 0.55 }]}>
      {busy ? <ActivityIndicator color={fg} /> : <Text style={[s.buttonText, { color: fg }]}>{label}</Text>}
    </Pressable>
  );
}

export function Label({ children }: { children: React.ReactNode }) {
  return <Text style={s.label}>{children}</Text>;
}

export function Note({ children, tone = 'plain' }: { children: React.ReactNode; tone?: 'plain' | 'error' }) {
  return <Text style={[s.note, tone === 'error' && { color: C.red }]}>{children}</Text>;
}

export function Field({ value, onChange, placeholder, max }: { value: string; onChange: (v: string) => void; placeholder?: string; max: number }) {
  return (
    <TextInput value={value} onChangeText={onChange} placeholder={placeholder} maxLength={max}
      autoCorrect={false} style={s.field} placeholderTextColor={C.inkSoft} />
  );
}

export function Chip({ label, on, onPress }: { label: string; on: boolean; onPress: () => void }) {
  return (
    <Pressable accessibilityRole="checkbox" accessibilityState={{ checked: on }} onPress={onPress}
      style={[s.chip, on && { backgroundColor: C.purple, borderColor: C.purple }]}>
      <Text style={[s.chipText, on && { color: '#fff' }]}>{label}</Text>
    </Pressable>
  );
}

/** A time of day with − and + buttons: hours, and minutes in 5s. */
export function TimePicker({ value, onChange }: { value: string; onChange: (v: string) => void }) {
  const min = toMinutes(value);
  const step = (d: number) => onChange(fromMinutes(min + d));
  return (
    <View style={s.timeRow}>
      <Stepper label="hour" onMinus={() => step(-60)} onPlus={() => step(60)} />
      <Text style={s.timeText}>{friendlyTime(value)}</Text>
      <Stepper label="min" onMinus={() => step(-5)} onPlus={() => step(5)} />
    </View>
  );
}

export function Stepper({ label, onMinus, onPlus }: { label: string; onMinus: () => void; onPlus: () => void }) {
  return (
    <View style={{ alignItems: 'center' }}>
      <View style={{ flexDirection: 'row', gap: 6 }}>
        <Pressable accessibilityLabel={`${label} down`} onPress={onMinus} style={s.step}><Text style={s.stepText}>−</Text></Pressable>
        <Pressable accessibilityLabel={`${label} up`} onPress={onPlus} style={s.step}><Text style={s.stepText}>+</Text></Pressable>
      </View>
      <Text style={s.stepLabel}>{label}</Text>
    </View>
  );
}

export function ProgressBar({ value, max, color = C.pink }: { value: number; max: number; color?: string }) {
  const pct = max > 0 ? Math.min(1, value / max) : 0;
  return (
    <View style={s.bar}><View style={[s.barFill, { width: `${pct * 100}%`, backgroundColor: color }]} /></View>
  );
}

export const s = StyleSheet.create({
  safe: { flex: 1, backgroundColor: C.bg },
  header: { flexDirection: 'row', alignItems: 'center', paddingHorizontal: 16, paddingVertical: 12 },
  headerSide: { width: 80 },
  back: { color: C.purple, fontSize: 17 },
  title: { flex: 1, textAlign: 'center', fontSize: 18, fontWeight: '700', color: C.ink },
  body: { paddingHorizontal: 16, gap: 12 },
  card: { backgroundColor: C.card, borderRadius: 16, padding: 16, borderWidth: 1, borderColor: C.line, gap: 8 },
  button: { borderRadius: 14, paddingVertical: 14, alignItems: 'center', borderWidth: 1.5 },
  buttonText: { fontSize: 16, fontWeight: '600' },
  label: { fontSize: 13, fontWeight: '600', color: C.inkSoft, textTransform: 'uppercase', letterSpacing: 0.5, marginTop: 4 },
  note: { fontSize: 14, color: C.inkSoft, lineHeight: 20 },
  field: { backgroundColor: C.card, borderRadius: 12, borderWidth: 1, borderColor: C.line, paddingHorizontal: 14, paddingVertical: 12, fontSize: 17, color: C.ink },
  chip: { paddingHorizontal: 12, paddingVertical: 8, borderRadius: 20, borderWidth: 1.5, borderColor: C.line, backgroundColor: C.card },
  chipText: { fontSize: 14, fontWeight: '600', color: C.ink },
  timeRow: { flexDirection: 'row', alignItems: 'center', justifyContent: 'space-between', backgroundColor: C.card, borderRadius: 12, borderWidth: 1, borderColor: C.line, padding: 10 },
  timeText: { fontSize: 22, fontWeight: '700', color: C.ink, fontVariant: ['tabular-nums'] },
  step: { width: 40, height: 36, borderRadius: 10, backgroundColor: C.purpleSoft, alignItems: 'center', justifyContent: 'center' },
  stepText: { fontSize: 22, color: C.purple, fontWeight: '700' },
  stepLabel: { fontSize: 11, color: C.inkSoft, marginTop: 2 },
  bar: { height: 10, borderRadius: 5, backgroundColor: C.line, overflow: 'hidden' },
  barFill: { height: 10, borderRadius: 5 },
  row: { flexDirection: 'row', alignItems: 'center', gap: 12 },
  big: { fontSize: 22, fontWeight: '700', color: C.ink },
  text: { fontSize: 16, color: C.ink },
  small: { fontSize: 13, color: C.inkSoft },
});
