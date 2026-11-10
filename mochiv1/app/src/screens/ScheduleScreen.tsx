import React, { useState } from 'react';
import { View } from 'react-native';
import { Button, Chip, Label, Note, Screen, TimePicker, s } from '../ui';
import { DAYS, dayLabel, type Day, type Schedule } from '../protocol';

export function ScheduleScreen({ schedule, busy, error, onSave, onBack }: {
  schedule: Schedule; busy: boolean; error: string | null; onSave: (s: Schedule) => void; onBack: () => void;
}) {
  const [sch, setSch] = useState<Schedule>(schedule);
  const set = (patch: Partial<Schedule>) => setSch((cur) => ({ ...cur, ...patch }));
  const toggle = (d: Day) => set({ school_days: sch.school_days.includes(d) ? sch.school_days.filter((x) => x !== d) : [...sch.school_days, d] });

  return (
    <Screen title="Daily schedule" onBack={onBack}>
      {error ? <Note tone="error">{error}</Note> : null}
      <Label>Wake-up alarm</Label>
      <TimePicker value={sch.wake} onChange={(wake) => set({ wake })} />
      <Note>Mochi wakes your child. Holding Mochi's bubble starts the day.</Note>

      <Label>Bedtime</Label>
      <TimePicker value={sch.bedtime} onChange={(bedtime) => set({ bedtime })} />
      <Note>Mochi falls asleep, and the device does nothing until the alarm.</Note>

      <Label>School starts</Label>
      <TimePicker value={sch.school_start} onChange={(school_start) => set({ school_start })} />
      <Label>School ends</Label>
      <TimePicker value={sch.school_end} onChange={(school_end) => set({ school_end })} />
      <Label>School days</Label>
      <View style={[s.row, { flexWrap: 'wrap', gap: 8 }]}>
        {DAYS.map((d) => <Chip key={d} label={dayLabel(d)} on={sch.school_days.includes(d)} onPress={() => toggle(d)} />)}
      </View>
      <Note>During school Mochi is silent and dark. Your child can still log tasks.</Note>

      <Button label="Save schedule" busy={busy} onPress={() => onSave(sch)} />
    </Screen>
  );
}
