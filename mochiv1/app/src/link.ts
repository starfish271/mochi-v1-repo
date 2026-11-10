/*
 * link.ts - a connection to one Mochi. On a phone it's Bluetooth (ble.ts);
 * in the browser preview it's a pretend Mochi (mock.ts).
 */
import type { Reply, Request } from './protocol';

export interface FoundMochi {
  id: string;          // Bluetooth identifier (on iPhone, a code your phone makes up for this Mochi)
  name: string;
  rssi: number | null; // signal strength: closer to 0 is nearer
}

export interface MochiLink {
  request(req: Request, timeoutMs?: number): Promise<Reply>;
  close(): Promise<void>;
}

export interface Transport {
  /** Look for Mochis nearby. Returns a function that stops looking. */
  scan(onFound: (m: FoundMochi) => void, onError: (message: string) => void): () => void;
  connect(id: string): Promise<MochiLink>;
}
