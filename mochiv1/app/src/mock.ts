/*
 * mock.ts - a pretend Mochi, for the browser preview and for trying the app
 * without a device. It follows the same rules as the real one (sync.c), loosely.
 */
import type { FoundMochi, MochiLink, Transport } from './link';
import { DAYS, ICONS, KINDS, localTimeString, toMinutes, type Plan, type Reply, type Request } from './protocol';

const every = [...DAYS];
const weekdays = ['mon', 'tue', 'wed', 'thu', 'fri'] as const;

function starterPlan(): Plan {
  return {
    tasks: [
      { id: 1, name: 'Brush teeth', icon: 'tooth', kind: 'guided', time: '07:30', seconds: 120, days: every, bedtime: false },
      { id: 2, name: 'Pack your bag', icon: 'bag', kind: 'plain', time: '07:45', seconds: 0, days: [...weekdays], bedtime: false },
      { id: 3, name: 'Do homework', icon: 'book', kind: 'timer', time: '16:00', seconds: 1200, days: [...weekdays], bedtime: false },
      { id: 4, name: 'Feed the cat', icon: 'bowl', kind: 'plain', time: '17:30', seconds: 0, days: every, bedtime: false },
      { id: 5, name: 'Get ready for bed', icon: 'moon', kind: 'plain', time: '19:30', seconds: 0, days: every, bedtime: true },
    ],
    schedule: { wake: '07:00', bedtime: '20:00', school_start: '08:30', school_end: '15:00', school_days: [...weekdays] },
  };
}

class FakeMochi {
  plan = starterPlan();
  name: string;
  level = 4;
  xp = 60;
  done = new Set<number>([1]);
  constructor(name: string) { this.name = name; }

  basics() {
    return { name: this.name, level: this.level, xp: this.xp, battery: 76, time: localTimeString(), mode: 'day' };
  }

  today() {
    const wd = DAYS[new Date().getDay()];
    return this.plan.tasks.filter((t) => t.days.includes(wd)).sort((a, b) => toMinutes(a.time) - toMinutes(b.time));
  }

  handle(req: Request): Reply {
    switch (req.cmd) {
      case 'hello':
        return { ok: true, cmd: 'hello', proto: 1, fw: 'preview', ...this.basics(),
                 tasks_today: this.today().length, done_today: this.today().filter((t) => this.done.has(t.id)).length };
      case 'status':
        return { ok: true, cmd: 'status', ...this.basics(), due: false,
                 today: this.today().map((t) => ({ id: t.id, name: t.name, icon: t.icon, time: t.time, done: this.done.has(t.id) })) };
      case 'get_plan':
        return { ok: true, cmd: 'get_plan', plan: JSON.parse(JSON.stringify(this.plan)) };
      case 'set_plan': {
        const bad = req.plan.tasks.find((t) => !ICONS.includes(t.icon) || !KINDS.includes(t.kind) || !t.name);
        if (bad) return { ok: false, cmd: 'set_plan', error: 'the plan has a mistake' };
        this.plan = JSON.parse(JSON.stringify(req.plan));
        return { ok: true, cmd: 'set_plan', tasks_today: this.today().length };
      }
      case 'set_time':
        return { ok: true, cmd: 'set_time', time: req.time };
      case 'set_name':
        this.name = req.name;
        return { ok: true, cmd: 'set_name', name: req.name };
    }
  }
}

const fakes: Record<string, FakeMochi> = {
  'preview-1': new FakeMochi('Pip'),
  'preview-2': new FakeMochi('Biscuit'),
};

export const mockTransport: Transport = {
  scan(onFound) {
    const t = setTimeout(() => {
      onFound({ id: 'preview-1', name: fakes['preview-1'].name, rssi: -48 } as FoundMochi);
      onFound({ id: 'preview-2', name: fakes['preview-2'].name, rssi: -71 } as FoundMochi);
    }, 600);
    return () => clearTimeout(t);
  },
  async connect(id) {
    const fake = fakes[id];
    if (!fake) throw new Error('No such Mochi');
    await new Promise((r) => setTimeout(r, 300));
    const link: MochiLink = {
      request: async (req) => { await new Promise((r) => setTimeout(r, 120)); return fake.handle(req); },
      close: async () => undefined,
    };
    return link;
  },
};
