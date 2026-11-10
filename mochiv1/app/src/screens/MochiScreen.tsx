import React, { useState } from 'react';
import { Pressable, Text, View } from 'react-native';
import { Button, Card, Field, Label, Note, PixelIcon, ProgressBar, Screen, s } from '../ui';
import { C } from '../theme';
import { cleanName, friendlyTime, PET_NAME_MAX, type Hello, type Status } from '../protocol';

const MODE_TEXT = { day: 'Awake', school: 'At school (quiet)', sleep: 'Asleep', alarm: 'Alarm ringing' } as const;

export function MochiScreen({ hello, status, busy, error, onTasks, onSchedule, onRefresh, onRename, onForget, onBack }: {
  hello: Hello; status: Status; busy: boolean; error: string | null;
  onTasks: () => void; onSchedule: () => void; onRefresh: () => void;
  onRename: (name: string) => void; onForget: () => void; onBack: () => void;
}) {
  const [renaming, setRenaming] = useState(false);
  const [name, setName] = useState(hello.name);
  const done = status.today.filter((t) => t.done).length;

  return (
    <Screen title={status.name} onBack={onBack}
      right={<Pressable onPress={onRefresh} hitSlop={12}><Text style={{ color: C.purple, fontSize: 17 }}>Refresh</Text></Pressable>}>
      {error ? <Note tone="error">{error}</Note> : null}
      <Card>
        <View style={s.row}>
          <PixelIcon name="star" size={40} />
          <View style={{ flex: 1, gap: 6 }}>
            <Text style={s.big}>Level {status.level}</Text>
            <ProgressBar value={status.xp} max={100} />
          </View>
        </View>
        <Text style={s.small}>
          {MODE_TEXT[status.mode]} · {status.battery != null ? `Battery ${status.battery}%` : 'No battery reading'}
        </Text>
      </Card>

      <Label>Today · {done} of {status.today.length} done</Label>
      <Card>
        {status.today.length === 0 ? <Note>No tasks today.</Note> : status.today.map((t) => (
          <View key={t.id} style={[s.row, { paddingVertical: 4 }]}>
            <PixelIcon name={t.icon} size={28} />
            <Text style={[s.text, { flex: 1 }, t.done && { color: C.inkSoft, textDecorationLine: 'line-through' }]}>{t.name}</Text>
            <Text style={s.small}>{friendlyTime(t.time)}</Text>
            <Text style={{ fontSize: 18, color: t.done ? C.green : C.line }}>{t.done ? '✓' : '○'}</Text>
          </View>
        ))}
      </Card>

      <Button label="Tasks" onPress={onTasks} disabled={busy} />
      <Button label="Daily schedule" kind="secondary" onPress={onSchedule} disabled={busy} />

      <Label>Mochi's name</Label>
      {renaming ? (
        <Card>
          <Field value={name} onChange={(v) => setName(cleanName(v, PET_NAME_MAX))} max={PET_NAME_MAX} placeholder="Name" />
          <Button label="Save name" busy={busy} disabled={!name.trim()} onPress={() => { onRename(name.trim()); setRenaming(false); }} />
        </Card>
      ) : (
        <Button label={`Rename ${status.name}`} kind="secondary" onPress={() => setRenaming(true)} />
      )}
      <Note>The clock on Mochi is set from this phone each time you connect.</Note>
      <Button label="Forget this Mochi" kind="danger" onPress={onForget} />
    </Screen>
  );
}
