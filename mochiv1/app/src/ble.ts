/*
 * ble.ts - talking to a real Mochi over Bluetooth Low Energy.
 *
 * Mochi uses the Nordic UART Service layout: we write lines of JSON to RX and
 * it answers through notifications on TX. A line may arrive in several pieces.
 *
 * The first time this phone writes to a Mochi, iOS asks for a pairing code, and
 * Mochi shows that code on its screen. After that, iOS remembers the pairing.
 */
import { BleManager, Device, Subscription } from 'react-native-ble-plx';
import type { FoundMochi, MochiLink, Transport } from './link';
import type { Reply, Request } from './protocol';

const SERVICE = '6e400001-b5a3-f393-e0a9-e50e24dcca9e';
const RX = '6e400002-b5a3-f393-e0a9-e50e24dcca9e';   // we write here
const TX = '6e400003-b5a3-f393-e0a9-e50e24dcca9e';   // Mochi notifies here

let manager: BleManager | null = null;
const getManager = () => (manager ??= new BleManager());

/** Split into pieces small enough for one Bluetooth write, as base64. */
function chunk(bytes: Uint8Array, size = 180): string[] {
  const pieces: string[] = [];
  for (let i = 0; i < bytes.length; i += size) {
    let bin = '';
    bytes.subarray(i, i + size).forEach((b) => (bin += String.fromCharCode(b)));
    pieces.push(btoa(bin));
  }
  return pieces;
}

function fromBase64(b64: string): string {
  const bin = atob(b64);
  const bytes = new Uint8Array(bin.length);
  for (let i = 0; i < bin.length; i++) bytes[i] = bin.charCodeAt(i);
  return new TextDecoder().decode(bytes);
}

class BleLink implements MochiLink {
  private buffer = '';
  private waiting: { resolve: (r: Reply) => void; reject: (e: Error) => void; timer: ReturnType<typeof setTimeout> } | null = null;
  private queue: Promise<unknown> = Promise.resolve();
  private sub: Subscription;
  private chunkSize: number;

  constructor(private device: Device) {
    this.chunkSize = Math.max(20, (device.mtu ?? 23) - 3);
    this.sub = device.monitorCharacteristicForService(SERVICE, TX, (error, ch) => {
      if (error) { this.fail(new Error(error.message)); return; }
      if (!ch?.value) return;
      this.buffer += fromBase64(ch.value);
      let nl: number;
      while ((nl = this.buffer.indexOf('\n')) >= 0) {
        const line = this.buffer.slice(0, nl);
        this.buffer = this.buffer.slice(nl + 1);
        this.deliver(line);
      }
    });
    device.onDisconnected(() => this.fail(new Error('Mochi disconnected')));
  }

  private deliver(line: string) {
    const w = this.waiting;
    if (!w) return;
    this.waiting = null;
    clearTimeout(w.timer);
    try { w.resolve(JSON.parse(line) as Reply); } catch { w.reject(new Error('Mochi sent something unreadable')); }
  }

  private fail(e: Error) {
    const w = this.waiting;
    if (!w) return;
    this.waiting = null;
    clearTimeout(w.timer);
    w.reject(e);
  }

  /** One request at a time, in order. */
  request(req: Request, timeoutMs = 10000): Promise<Reply> {
    const run = async () => {
      const reply = new Promise<Reply>((resolve, reject) => {
        const timer = setTimeout(() => this.fail(new Error('Mochi didn’t answer')), timeoutMs);
        this.waiting = { resolve, reject, timer };
      });
      const bytes = new TextEncoder().encode(JSON.stringify(req) + '\n');
      for (const piece of chunk(bytes, this.chunkSize)) {
        await this.device.writeCharacteristicWithResponseForService(SERVICE, RX, piece);
      }
      return reply;
    };
    const result = this.queue.then(run, run);
    this.queue = result.catch(() => undefined);
    return result;
  }

  async close() {
    this.sub.remove();
    try { await this.device.cancelConnection(); } catch { /* already gone */ }
  }
}

export const bleTransport: Transport = {
  scan(onFound, onError) {
    const m = getManager();
    let stopped = false;
    const start = () => m.startDeviceScan([SERVICE], { allowDuplicates: false }, (error, d) => {
      if (error) { onError(error.message); return; }
      if (d) onFound({ id: d.id, name: d.localName ?? d.name ?? 'Mochi', rssi: d.rssi ?? null } as FoundMochi);
    });
    // Bluetooth may still be starting up when the app opens
    const sub = m.onStateChange((state) => {
      if (state === 'PoweredOn' && !stopped) { start(); sub.remove(); }
      if (state === 'PoweredOff') onError('Turn on Bluetooth to find Mochi.');
      if (state === 'Unauthorized') onError('Allow Bluetooth for this app in Settings.');
    }, true);
    return () => { stopped = true; sub.remove(); m.stopDeviceScan(); };
  },

  async connect(id) {
    const m = getManager();
    const device = await m.connectToDevice(id, { requestMTU: 247, timeout: 15000 });
    await device.discoverAllServicesAndCharacteristics();
    return new BleLink(device);
  },
};
