/*
 * store.ts - the Mochis this phone has paired with, kept on the phone only.
 */
import AsyncStorage from '@react-native-async-storage/async-storage';

export interface SavedMochi {
  id: string;            // Bluetooth identifier
  name: string;          // the pet's name, as Mochi last told us
  pretend?: boolean;     // a preview Mochi, not a real device
  level?: number;
  battery?: number | null;
  lastSeen?: number;     // ms since 1970
}

const KEY = 'mochi.saved.v1';

export async function loadMochis(): Promise<SavedMochi[]> {
  try {
    const raw = await AsyncStorage.getItem(KEY);
    return raw ? (JSON.parse(raw) as SavedMochi[]) : [];
  } catch {
    return [];
  }
}

export async function saveMochi(m: SavedMochi): Promise<SavedMochi[]> {
  const all = (await loadMochis()).filter((x) => x.id !== m.id);
  all.push(m);
  await AsyncStorage.setItem(KEY, JSON.stringify(all));
  return all;
}

export async function forgetMochi(id: string): Promise<SavedMochi[]> {
  const all = (await loadMochis()).filter((x) => x.id !== id);
  await AsyncStorage.setItem(KEY, JSON.stringify(all));
  return all;
}
