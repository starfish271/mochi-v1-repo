# Mochi v1 spec

The design lives at https://claude.ai/artifact/4KgQhs2hWMKt1tfNEurjZg (private to the owner).

- **Screens, left to right:** Agenda, Home, Mochi. PWR is the left arrow and BOOT the right
  arrow; swiping doesn't change screens, and on a task page the arrows don't either. Holding BOOT logs the task on screen; on Agenda (or in full
  sleep) it steps through the modes; elsewhere Mochi emotes, except at school and night. Waking with an arrow lands on Home.
- **Shared Mochi:** Home and Mochi show one Mochi on one background. Moving between them moves
  only the information around Mochi. Mochi slides away with Home when moving to Agenda.
- **Idle:** after 30 seconds with no activity the screen dims. After 10 more it goes to sleep. A
  touch then shows the watch view (the time over Mochi); sliding up on it or an arrow opens Home (or its task if a timer
  is running). The alarm and purple
  experiences keep the screen on. A yellow timer lets it sleep and wakes it when time is up.
- **Battery:** the percentage in Home's status bar; red, with a small battery icon, at 20% or less. PWR held 2 seconds asks "Power off?"
  (red X no, green check yes: saves and turns off). It saves and turns itself off below 3.4 V.
- **Saving:** level, XP, clothes and today's finished tasks survive turning off and restarts.
- **Plan and schedule:** tasks are data: name, icon, type, timer, time of day, days of the week.
  Each day the device lists that day's tasks in time order. A task is due (Mochi's alert) once its
  time comes. The schedule runs the day: the alarm at wake-up time, school on school days, and full
  sleep at bedtime (or after the bedtime task). Finished tasks reset each morning. Holding BOOT on
  Agenda still steps through the modes by hand, until the next scheduled change.
- **Agenda:** Today and Week, scrollable and read-only.
- **Home:** a status bar across the top with the time, date and battery percentage, and no
  background. A level bar up the left side, as tall as the timeline, with the star and level number
  below it. When a task is due, Mochi says "Time for a task!" in a bubble; tapping it goes to the
  next task. With no message, Home shows the time big instead and the status bar hides (it comes
  back on the task pages). The watch view and school use the same big time. The status bar, level bar and timeline stay put while the tasks scroll. The level bar
  hides while a timer runs, since the timer ring uses that corner. The Mochi screen keeps its
  level bar across the top.
- **Timeline:** at the bottom right of Home: a house for Home, then the day's tasks, three icons at
  a time. The page on screen is outlined, done tasks are green, and the column slides along as you
  scroll, so longer task lists from the parent app will fit.
- **Tasks:** under Home in one vertical scroll: scroll up from Home for the next task, and again
  for the one after, in order. Each task is a full-width message bubble over Mochi, and the bubble is the button. White: hold to finish. Yellow: hold to
  start a timer, hold again when done. Purple: hold to start an experience, which finishes by itself.
  Scroll down to go back toward Home. After finishing, it returns to Home.
- **Mochi:** name and level, hat / scarf / glasses on the left, items on the right.
- **School:** silent and dark, Mochi reads, tasks can be logged with no timer, dress-up is locked.
- **Bedtime:** full sleep. Nothing works until the morning alarm, and holding its bubble starts the day.
- **Bluetooth:** the parent app connects over Bluetooth Low Energy (Nordic UART Service layout).
  Messages are lines of JSON, listed in `src/sync/sync.h`: hello, status, get_plan, set_plan,
  set_time, set_name. Pairing needs the 6-digit code Mochi shows on screen, so only someone holding
  the Mochi can pair. Paired phones are remembered. The pet's name is also its Bluetooth name.
