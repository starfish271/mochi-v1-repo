import React from 'react';
import { Text, View } from 'react-native';
import { Button, Card, Note, PixelIcon, Screen, s } from '../ui';
import { C } from '../theme';
import { daysSummary, friendlyTime, KIND_LABELS, MAX_TASKS, sortTasks, type Plan } from '../protocol';

export function TasksScreen({ plan, onEdit, onAdd, onBack }: {
  plan: Plan; onEdit: (id: number) => void; onAdd: () => void; onBack: () => void;
}) {
  const tasks = sortTasks(plan.tasks);
  return (
    <Screen title="Tasks" onBack={onBack}>
      <Note>Mochi shows each day's tasks in time order. Tap a task to change it.</Note>
      {tasks.map((t) => (
        <Card key={t.id} onPress={() => onEdit(t.id)}>
          <View style={s.row}>
            <PixelIcon name={t.icon} size={36} />
            <View style={{ flex: 1 }}>
              <Text style={s.big}>{t.name}</Text>
              <Text style={s.small}>{friendlyTime(t.time)} · {daysSummary(t.days)}</Text>
              <Text style={[s.small, { color: t.kind === 'plain' ? C.inkSoft : C.purple }]}>
                {KIND_LABELS[t.kind]}{t.kind !== 'plain' ? ` · ${Math.round(t.seconds / 60)} min` : ''}{t.bedtime ? ' · Bedtime' : ''}
              </Text>
            </View>
            <Text style={[s.big, { color: '#B9B0CC' }]}>›</Text>
          </View>
        </Card>
      ))}
      {plan.tasks.length < MAX_TASKS
        ? <Button label="Add a task" onPress={onAdd} />
        : <Note>That's the most tasks Mochi can hold ({MAX_TASKS}).</Note>}
    </Screen>
  );
}
