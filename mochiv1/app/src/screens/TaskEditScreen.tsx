import React, { useState } from 'react';
import { Pressable, Switch, Text, View } from 'react-native';
import { Button, Chip, Field, Label, Note, PixelIcon, Screen, Stepper, TimePicker, s } from '../ui';
import { C } from '../theme';
import { cleanName, DAYS, dayLabel, ICON_LABELS, ICONS, KIND_LABELS, KINDS, TASK_NAME_MAX, type Day, type Task } from '../protocol';

const KIND_HELP = {
  plain: 'White bubble: hold it when the task is done.',
  timer: 'Yellow bubble: holding it starts a timer, and Mochi reads quietly until time is up.',
  guided: 'Purple bubble: Mochi does it alongside your child (like brushing teeth) with a timer.',
} as const;

export function TaskEditScreen({ task, isNew, busy, error, onSave, onDelete, onBack }: {
  task: Task; isNew: boolean; busy: boolean; error: string | null;
  onSave: (t: Task) => void; onDelete: () => void; onBack: () => void;
}) {
  const [t, setT] = useState<Task>(task);
  const set = (patch: Partial<Task>) => setT((cur) => ({ ...cur, ...patch }));
  const toggleDay = (d: Day) => set({ days: t.days.includes(d) ? t.days.filter((x) => x !== d) : [...t.days, d] });
  const minutes = Math.max(1, Math.round(t.seconds / 60));
  const valid = t.name.trim().length > 0 && t.days.length > 0;

  return (
    <Screen title={isNew ? 'New task' : 'Edit task'} onBack={onBack}>
      {error ? <Note tone="error">{error}</Note> : null}
      <Label>Name</Label>
      <Field value={t.name} onChange={(v) => set({ name: cleanName(v, TASK_NAME_MAX) })} max={TASK_NAME_MAX} placeholder="Brush teeth" />
      <Note>Keep it short; it shows on Mochi's screen. Letters, numbers and punctuation only.</Note>

      <Label>Picture</Label>
      <View style={[s.row, { flexWrap: 'wrap' }]}>
        {ICONS.map((i) => (
          <Pressable key={i} accessibilityLabel={ICON_LABELS[i]} onPress={() => set({ icon: i })}
            style={{ padding: 8, borderRadius: 12, borderWidth: 2, borderColor: t.icon === i ? C.purple : C.line, backgroundColor: C.card, alignItems: 'center' }}>
            <PixelIcon name={i} size={36} />
            <Text style={s.small}>{ICON_LABELS[i]}</Text>
          </Pressable>
        ))}
      </View>

      <Label>Time</Label>
      <TimePicker value={t.time} onChange={(time) => set({ time })} />

      <Label>Days</Label>
      <View style={[s.row, { flexWrap: 'wrap', gap: 8 }]}>
        {DAYS.map((d) => <Chip key={d} label={dayLabel(d)} on={t.days.includes(d)} onPress={() => toggleDay(d)} />)}
      </View>

      <Label>Type</Label>
      <View style={[s.row, { flexWrap: 'wrap', gap: 8 }]}>
        {KINDS.map((k) => <Chip key={k} label={KIND_LABELS[k]} on={t.kind === k}
          onPress={() => set({ kind: k, seconds: k === 'plain' ? 0 : t.seconds || (k === 'guided' ? 120 : 1200) })} />)}
      </View>
      <Note>{KIND_HELP[t.kind]}</Note>
      {t.kind !== 'plain' ? (
        <View style={[s.row, { justifyContent: 'space-between' }]}>
          <Text style={s.text}>Timer: {minutes} min</Text>
          <Stepper label="minutes" onMinus={() => set({ seconds: Math.max(1, minutes - 1) * 60 })} onPlus={() => set({ seconds: Math.min(240, minutes + 1) * 60 })} />
        </View>
      ) : null}

      <View style={[s.row, { justifyContent: 'space-between' }]}>
        <View style={{ flex: 1 }}>
          <Text style={s.text}>Bedtime task</Text>
          <Text style={s.small}>Finishing it puts Mochi to sleep for the night.</Text>
        </View>
        <Switch value={t.bedtime} onValueChange={(bedtime) => set({ bedtime })} />
      </View>

      <Button label={isNew ? 'Add task' : 'Save'} busy={busy} disabled={!valid} onPress={() => onSave({ ...t, name: t.name.trim() })} />
      {!valid ? <Note>Give it a name and at least one day.</Note> : null}
      {!isNew ? <Button label="Delete task" kind="danger" disabled={busy} onPress={onDelete} /> : null}
    </Screen>
  );
}
