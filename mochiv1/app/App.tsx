/*
 * App.tsx - the Mochi parent app.
 *
 * Screens: your Mochis -> add one (pairing) -> one Mochi's day -> its tasks
 * (and a task editor) or its daily schedule. Everything is local: the phone
 * talks to Mochi over Bluetooth, and remembers paired Mochis on the phone.
 */
import React, { useCallback, useEffect, useRef, useState } from 'react';
import { ActivityIndicator, Text, View } from 'react-native';
import { StatusBar } from 'expo-status-bar';
import { realTransport } from './src/transport';
import { mockTransport } from './src/mock';
import type { FoundMochi, MochiLink, Transport } from './src/link';
import { forgetMochi, loadMochis, saveMochi, type SavedMochi } from './src/store';
import { localTimeString, nextTaskId, type Hello, type Plan, type Schedule, type Status, type Task } from './src/protocol';
import { ListScreen } from './src/screens/ListScreen';
import { PairScreen } from './src/screens/PairScreen';
import { MochiScreen } from './src/screens/MochiScreen';
import { TasksScreen } from './src/screens/TasksScreen';
import { TaskEditScreen } from './src/screens/TaskEditScreen';
import { ScheduleScreen } from './src/screens/ScheduleScreen';
import { Note, Screen, s } from './src/ui';

type Route =
  | { name: 'list' }
  | { name: 'pair'; pretend: boolean }
  | { name: 'connecting'; mochi: SavedMochi }
  | { name: 'mochi' }
  | { name: 'tasks' }
  | { name: 'task'; id: number | null }
  | { name: 'schedule' };

interface Session {
  saved: SavedMochi;
  link: MochiLink;
  hello: Hello;
  status: Status;
  plan: Plan;
}

const PAIRING_TIMEOUT_MS = 90_000;   // the first message waits while you type the pairing code

function transportFor(m: { pretend?: boolean }): Transport {
  return m.pretend ? mockTransport : realTransport;
}

async function ask<T>(link: MochiLink, req: Parameters<MochiLink['request']>[0], timeout?: number): Promise<T> {
  const r = await link.request(req, timeout);
  if (!r.ok) throw new Error(r.error ?? 'Mochi said no');
  return r as unknown as T;
}

export default function App() {
  const [route, setRoute] = useState<Route>({ name: 'list' });
  const [saved, setSaved] = useState<SavedMochi[]>([]);
  const [session, setSession] = useState<Session | null>(null);
  const [busy, setBusy] = useState(false);
  const [busyId, setBusyId] = useState<string | null>(null);
  const [error, setError] = useState<string | null>(null);
  const sessionRef = useRef<Session | null>(null);
  sessionRef.current = session;

  useEffect(() => { loadMochis().then(setSaved); }, []);

  const go = (r: Route) => { setError(null); setRoute(r); };

  /** Connect, say hello (this is when iOS asks for the pairing code), set the clock, and read everything. */
  const connect = useCallback(async (m: SavedMochi): Promise<Session> => {
    const link = await transportFor(m).connect(m.id);
    try {
      const hello = await ask<Hello>(link, { cmd: 'hello' }, PAIRING_TIMEOUT_MS);
      await ask(link, { cmd: 'set_time', time: localTimeString() });
      const status = await ask<Status>(link, { cmd: 'status' });
      const { plan } = await ask<{ plan: Plan }>(link, { cmd: 'get_plan' });
      const updated: SavedMochi = { ...m, name: hello.name, level: hello.level, battery: hello.battery, lastSeen: Date.now() };
      setSaved(await saveMochi(updated));
      return { saved: updated, link, hello, status, plan };
    } catch (e) {
      await link.close();
      throw e;
    }
  }, []);

  const open = async (m: SavedMochi) => {
    go({ name: 'connecting', mochi: m });
    try {
      setSession(await connect(m));
      setRoute({ name: 'mochi' });
    } catch (e) {
      setError(`Couldn't reach ${m.name}: ${(e as Error).message}. Is it on and close by?`);
      setRoute({ name: 'list' });
    }
  };

  const pair = async (found: FoundMochi, pretend: boolean) => {
    setBusyId(found.id);
    setError(null);
    try {
      setSession(await connect({ id: found.id, name: found.name, pretend }));
      setRoute({ name: 'mochi' });
    } catch (e) {
      setError(`Pairing didn't finish: ${(e as Error).message}. Try again, and type the code shown on Mochi.`);
    } finally {
      setBusyId(null);
    }
  };

  const leave = async () => {
    const cur = sessionRef.current;
    setSession(null);
    go({ name: 'list' });
    if (cur) await cur.link.close();
  };

  const refresh = async () => {
    const cur = sessionRef.current;
    if (!cur) return;
    setBusy(true);
    setError(null);
    try {
      const status = await ask<Status>(cur.link, { cmd: 'status' });
      setSession({ ...cur, status });
    } catch (e) {
      setError((e as Error).message);
    } finally {
      setBusy(false);
    }
  };

  /** Send the whole plan; Mochi checks it, saves it, and rebuilds today. */
  const savePlan = async (plan: Plan, after: Route) => {
    const cur = sessionRef.current;
    if (!cur) return;
    setBusy(true);
    setError(null);
    try {
      await ask(cur.link, { cmd: 'set_plan', plan });
      const status = await ask<Status>(cur.link, { cmd: 'status' });
      setSession({ ...cur, plan, status });
      setRoute(after);
    } catch (e) {
      setError(`Mochi didn't take the change: ${(e as Error).message}`);
    } finally {
      setBusy(false);
    }
  };

  const rename = async (name: string) => {
    const cur = sessionRef.current;
    if (!cur) return;
    setBusy(true);
    try {
      await ask(cur.link, { cmd: 'set_name', name });
      const status = await ask<Status>(cur.link, { cmd: 'status' });
      const updated = { ...cur.saved, name };
      setSaved(await saveMochi(updated));
      setSession({ ...cur, saved: updated, status, hello: { ...cur.hello, name } });
    } catch (e) {
      setError((e as Error).message);
    } finally {
      setBusy(false);
    }
  };

  const forget = async () => {
    const cur = sessionRef.current;
    if (!cur) return;
    setSaved(await forgetMochi(cur.saved.id));
    await leave();
  };

  let screen: React.ReactNode;
  switch (route.name) {
    case 'list':
      screen = (
        <>
          {error ? <View style={{ position: 'absolute', bottom: 24, left: 16, right: 16, zIndex: 2 }}><Note tone="error">{error}</Note></View> : null}
          <ListScreen saved={saved} onOpen={open} onAdd={() => go({ name: 'pair', pretend: false })} onPretend={() => go({ name: 'pair', pretend: true })} />
        </>
      );
      break;
    case 'pair':
      screen = <PairScreen transport={route.pretend ? mockTransport : realTransport} busyId={busyId} error={error}
        onPick={(m) => pair(m, route.pretend)} onBack={() => go({ name: 'list' })} />;
      break;
    case 'connecting':
      screen = (
        <Screen title={route.mochi.name} onBack={() => go({ name: 'list' })} scroll={false}>
          <View style={{ alignItems: 'center', gap: 12, paddingTop: 60 }}>
            <ActivityIndicator size="large" />
            <Text style={s.text}>Connecting to {route.mochi.name}…</Text>
          </View>
        </Screen>
      );
      break;
    case 'mochi':
      screen = session && (
        <MochiScreen hello={session.hello} status={session.status} busy={busy} error={error}
          onTasks={() => go({ name: 'tasks' })} onSchedule={() => go({ name: 'schedule' })}
          onRefresh={refresh} onRename={rename} onForget={forget} onBack={leave} />
      );
      break;
    case 'tasks':
      screen = session && (
        <TasksScreen plan={session.plan} onEdit={(id) => go({ name: 'task', id })} onAdd={() => go({ name: 'task', id: null })}
          onBack={() => go({ name: 'mochi' })} />
      );
      break;
    case 'task': {
      if (!session) break;
      const existing = route.id != null ? session.plan.tasks.find((t) => t.id === route.id) : undefined;
      const blank: Task = { id: nextTaskId(session.plan.tasks), name: '', icon: 'ball', kind: 'plain', time: '17:00', seconds: 0,
        days: ['mon', 'tue', 'wed', 'thu', 'fri'], bedtime: false };
      const task = existing ?? blank;
      screen = (
        <TaskEditScreen key={task.id} task={task} isNew={!existing} busy={busy} error={error}
          onBack={() => go({ name: 'tasks' })}
          onSave={(t) => savePlan({ ...session.plan, tasks: existing ? session.plan.tasks.map((x) => (x.id === t.id ? t : x)) : [...session.plan.tasks, t] }, { name: 'tasks' })}
          onDelete={() => savePlan({ ...session.plan, tasks: session.plan.tasks.filter((x) => x.id !== task.id) }, { name: 'tasks' })} />
      );
      break;
    }
    case 'schedule':
      screen = session && (
        <ScheduleScreen schedule={session.plan.schedule} busy={busy} error={error}
          onSave={(schedule: Schedule) => savePlan({ ...session.plan, schedule }, { name: 'mochi' })}
          onBack={() => go({ name: 'mochi' })} />
      );
      break;
  }

  return (
    <>
      <StatusBar style="dark" />
      {screen ?? <Screen title="Mochi" onBack={leave}><Note>Lost the connection. Go back and open your Mochi again.</Note></Screen>}
    </>
  );
}
