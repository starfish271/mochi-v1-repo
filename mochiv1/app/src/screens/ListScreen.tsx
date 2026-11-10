import React from 'react';
import { Text, View } from 'react-native';
import { Button, Card, Note, PixelIcon, Screen, s } from '../ui';
import type { SavedMochi } from '../store';

export function ListScreen({ saved, onOpen, onAdd, onPretend }: {
  saved: SavedMochi[]; onOpen: (m: SavedMochi) => void; onAdd: () => void; onPretend: () => void;
}) {
  return (
    <Screen title="Your Mochis">
      {saved.length === 0 ? (
        <Card>
          <Text style={s.big}>Welcome!</Text>
          <Note>Add your child's Mochi to set up their tasks and daily schedule. Keep the Mochi turned on and close to your phone.</Note>
        </Card>
      ) : saved.map((m) => (
        <Card key={m.id} onPress={() => onOpen(m)}>
          <View style={s.row}>
            <PixelIcon name="star" size={36} />
            <View style={{ flex: 1 }}>
              <Text style={s.big}>{m.name}{m.pretend ? ' (preview)' : ''}</Text>
              <Text style={s.small}>
                {m.level != null ? `Level ${m.level}` : 'Not connected yet'}
                {m.battery != null ? ` · Battery ${m.battery}%` : ''}
                {m.lastSeen ? ` · Seen ${new Date(m.lastSeen).toLocaleDateString()}` : ''}
              </Text>
            </View>
            <Text style={[s.big, { color: '#B9B0CC' }]}>›</Text>
          </View>
        </Card>
      ))}
      <Button label="Add a Mochi" onPress={onAdd} />
      <Button label="Try it with a pretend Mochi" kind="secondary" onPress={onPretend} />
      <Note>Everything stays on this phone and your Mochi. There are no accounts.</Note>
    </Screen>
  );
}
