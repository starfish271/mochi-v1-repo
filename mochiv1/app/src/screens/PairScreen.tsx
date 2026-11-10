import React, { useEffect, useState } from 'react';
import { ActivityIndicator, Text, View } from 'react-native';
import { Card, Note, PixelIcon, Screen, s } from '../ui';
import type { FoundMochi, Transport } from '../link';

export function PairScreen({ transport, busyId, error, onPick, onBack }: {
  transport: Transport; busyId: string | null; error: string | null; onPick: (m: FoundMochi) => void; onBack: () => void;
}) {
  const [found, setFound] = useState<FoundMochi[]>([]);
  const [scanError, setScanError] = useState<string | null>(null);

  useEffect(() => {
    const stop = transport.scan(
      (m) => setFound((all) => (all.some((x) => x.id === m.id) ? all : [...all, m])),
      (msg) => setScanError(msg),
    );
    return stop;
  }, [transport]);

  return (
    <Screen title="Add a Mochi" onBack={onBack}>
      <Card>
        <Text style={s.text}>1. Turn on the Mochi and keep it next to your phone.</Text>
        <Text style={s.text}>2. Tap it below.</Text>
        <Text style={s.text}>3. Mochi shows a 6-digit code. Type it when your iPhone asks.</Text>
      </Card>
      {scanError ? <Note tone="error">{scanError}</Note> : null}
      {error ? <Note tone="error">{error}</Note> : null}
      {found.length === 0 ? (
        <View style={[s.row, { justifyContent: 'center', padding: 24 }]}>
          <ActivityIndicator />
          <Text style={s.small}>Looking for Mochis nearby…</Text>
        </View>
      ) : found.map((m) => (
        <Card key={m.id} onPress={busyId ? undefined : () => onPick(m)}>
          <View style={s.row}>
            <PixelIcon name="star" size={32} />
            <View style={{ flex: 1 }}>
              <Text style={s.big}>{m.name}</Text>
              <Text style={s.small}>{signal(m.rssi)}</Text>
            </View>
            {busyId === m.id ? <ActivityIndicator /> : <Text style={[s.big, { color: '#B9B0CC' }]}>›</Text>}
          </View>
          {busyId === m.id ? <Note>Connecting… if your iPhone asks for a code, it's on Mochi's screen.</Note> : null}
        </Card>
      ))}
    </Screen>
  );
}

function signal(rssi: number | null): string {
  if (rssi == null) return '';
  return rssi > -60 ? 'Very close' : rssi > -75 ? 'Nearby' : 'Far away';
}
