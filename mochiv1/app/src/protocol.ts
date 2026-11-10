/*
 * protocol.ts - the messages between this app and Mochi. They match the
 * device's sync.h exactly: one line of JSON each way, ending in "\n".
 */

export const ICONS = ['tooth', 'bag', 'book', 'bowl', 'moon', 'ball'] as const;
export type IconName = (typeof ICONS)[number];

export const KINDS = ['plain', 'timer', 'guided'] as const;
export type Kind = (typeof KINDS)[number];

export const DAYS = ['sun', 'mon', 'tue', 'wed', 'thu', 'fri', 'sat'] as const;
export type Day = (typeof DAYS)[number];

export const MAX_TASKS = 24;
export const TASK_NAME_MAX = 23;   // the device keeps 23 characters
export const PET_NAME_MAX = 15;

export interface Task {
  id: number;            // 0..31, unique; the device uses it to remember what's done
  name: string;
  icon: IconName;
  kind: Kind;            // plain: hold to finish; timer: a countdown; guided: an animation with a timer
  time: string;          // "HH:MM", when it's due
  seconds: number;       // timer length (timer and guided)
  days: Day[];
  bedtime: boolean;      // finishing it puts Mochi to sleep
}

export interface Schedule {
  wake: string;
  bedtime: string;
  school_start: string;
  school_end: string;
  school_days: Day[];
}

export interface Plan {
  tasks: Task[];
  schedule: Schedule;
}

export type Mode = 'day' | 'school' | 'sleep' | 'alarm';

export interface Basics {
  name: string;
  level: number;
  xp: number;
  battery: number | null;
  time: string;
  mode: Mode;
}

export interface Hello extends Basics {
  proto: number;
  fw: string;
  tasks_today: number;
  done_today: number;
}

export interface TodayTask {
  id: number;
  name: string;
  icon: IconName;
  time: string;
  done: boolean;
}

export interface Status extends Basics {
  due: boolean;
  today: TodayTask[];
}

export type Request =
  | { cmd: 'hello' }
  | { cmd: 'status' }
  | { cmd: 'get_plan' }
  | { cmd: 'set_plan'; plan: Plan }
  | { cmd: 'set_time'; time: string }
  | { cmd: 'set_name'; name: string };

export interface Reply {
  ok: boolean;
  cmd: string;
  error?: string;
  [key: string]: unknown;
}

/* ---------- helpers ---------- */

/** Local time as the device wants it: 2026-11-09T15:40:00 (no time zone). */
export function localTimeString(d = new Date()): string {
  const p = (n: number) => String(n).padStart(2, '0');
  return `${d.getFullYear()}-${p(d.getMonth() + 1)}-${p(d.getDate())}T${p(d.getHours())}:${p(d.getMinutes())}:${p(d.getSeconds())}`;
}

export function toMinutes(hhmm: string): number {
  const [h, m] = hhmm.split(':').map(Number);
  return h * 60 + m;
}

export function fromMinutes(min: number): string {
  const m = ((min % 1440) + 1440) % 1440;
  return `${String(Math.floor(m / 60)).padStart(2, '0')}:${String(m % 60).padStart(2, '0')}`;
}

/** 07:30 -> "7:30 AM" */
export function friendlyTime(hhmm: string): string {
  const min = toMinutes(hhmm);
  const h = Math.floor(min / 60), m = min % 60;
  return `${h % 12 === 0 ? 12 : h % 12}:${String(m).padStart(2, '0')} ${h < 12 ? 'AM' : 'PM'}`;
}

const DAY_LABELS: Record<Day, string> = { sun: 'Sun', mon: 'Mon', tue: 'Tue', wed: 'Wed', thu: 'Thu', fri: 'Fri', sat: 'Sat' };
export const dayLabel = (d: Day) => DAY_LABELS[d];

export function daysSummary(days: Day[]): string {
  const set = new Set(days);
  if (set.size === 7) return 'Every day';
  if (set.size === 0) return 'Never';
  const weekdays: Day[] = ['mon', 'tue', 'wed', 'thu', 'fri'];
  if (set.size === 5 && weekdays.every((d) => set.has(d))) return 'Weekdays';
  if (set.size === 2 && set.has('sat') && set.has('sun')) return 'Weekends';
  return DAYS.filter((d) => set.has(d)).map(dayLabel).join(', ');
}

/** Only characters the device can draw (its font is plain ASCII). */
export function cleanName(s: string, max: number): string {
  return s.replace(/[^\x20-\x7e]/g, '').slice(0, max);
}

export function nextTaskId(tasks: Task[]): number {
  const used = new Set(tasks.map((t) => t.id));
  for (let id = 1; id < 32; id++) if (!used.has(id)) return id;
  return -1;
}

export function sortTasks(tasks: Task[]): Task[] {
  return [...tasks].sort((a, b) => toMinutes(a.time) - toMinutes(b.time));
}

export const KIND_LABELS: Record<Kind, string> = {
  plain: 'Just do it',
  timer: 'With a timer',
  guided: 'Do it with Mochi',
};

export const ICON_LABELS: Record<IconName, string> = {
  tooth: 'Teeth', bag: 'Bag', book: 'Book', bowl: 'Food', moon: 'Bedtime', ball: 'Play',
};
