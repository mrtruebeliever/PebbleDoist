# PebbleDoist

<img src="store/icon-144.png" width="72" align="right" alt="PebbleDoist icon">

**Your Todoist tasks on your wrist — add them by voice.**

PebbleDoist is a Pebble Time 2 watchapp for Todoist (also built for the Pebble Round 2
and Pebble 2 Duo). Browse your tasks per list or
**by label**, see a **Today** view (today + overdue) with **due dates on every row**,
open a task's **details** (description + labels), **dictate new tasks** (with
natural-language due dates like "friday …"), and **complete or delete** them — straight
from the watch. Tasks with a deadline can also appear as **timeline pins**. Your API token
stays on the phone and is never sent to the watch.

> Available in **English, Nederlands, Français, Deutsch, Español**. By default it follows
> your watch's system language; you can also pick a fixed language in the phone settings.
> Screenshots below use English sample data.

## Screenshots

| Overview | List | Today |
|---|---|---|
| ![Overview](pebbledoist_overview.png) | ![List](pebbledoist_project.png) | ![Today](pebbledoist_today.png) |
| **Details** | **Subtasks** | **Labels** |
| ![Details](pebbledoist_detail.png) | ![Subtasks](pebbledoist_subtasks.png) | ![Labels](pebbledoist_labels.png) |
| **Actions** | **Sections** | |
| ![Actions](pebbledoist_actions.png) | ![Sections](pebbledoist_sections.png) | |

## What it does

- **Overview** — a **Today** row, the lists you selected (each with an open-task count), and a
  **Labels** row. The accent **top bar** shows the app icon, where you are, the number of open
  tasks and the time.
- **Today** — everything due today or overdue; items are prefixed with their list name
  (e.g. `Work · Review the quote`). It reads as a day plan: overdue tasks first, then today's in
  the order they start, then those without a time. A task of today shows its start and, with a
  duration in Todoist, its end (`14:00-14:30`); an overdue one shows its **due date**. The task
  planned for this moment has a bar beside it; without a duration that is until the next one
  starts, for an hour at most. Optionally Today opens right there, or at the
  next task (phone settings).
- **Sections** — a list's tasks are grouped under their Todoist **section** headers, in
  Todoist's order: tasks without a section first, then each section that has open tasks.
  **Select** or a tap on a header folds the section, leaving its name and the number of tasks;
  your phone remembers it per section. Whether sections start open or folded is a setting.
- **Order of the lists** — as arranged in Todoist (inbox first, sublists under their parent),
  alphabetical, or most open tasks first.
- **Labels** — open **Labels** to browse your Todoist labels; pick one to see every task
  carrying it, across all your lists.
- **Details** — select a task → **Details** to read its full title, deadline, **description**
  and **labels** (shown as coloured badges).
- **Subtasks** — a task with subtasks shows how many are open, and an arrow. **Select** or a
  tap opens them as a list of their own, at any depth; **BACK** goes up one level, to the task
  you came from, and **+ New task** there adds a subtask. Such a task is only completed
  through its menu (long press → **Complete** → **Yes, with subtasks**), as Todoist completes
  the subtasks along with it.
- **Subtasks in the detail view** — they are listed there too, each with a checkbox.
  Tap one to tick it off, or walk the rows with **Up/Down** (they page through the text
  first, then step row by row) and press **Select** — you can tick
  several, and undo each, before they are completed together as in Quick-complete. **Add subtask** — in the task menu or behind a long
  press of Select in the detail view — dictates a new one straight into that task. A project
  shows its top-level tasks only. Today and label lists still show a subtask in its
  own right.
- **Add by voice** — pick **+ New task**, dictate, and the phone posts it to Todoist.
  Natural-language dates are parsed (e.g. "…friday" sets a due date). Opened via Quick
  Launch → "Dictate right away", you dictate first and pick the target list afterward.
- **Touch** (Pebble Time 2, firmware 4.33.2 or newer) — tap a row to open it or tick it off,
  drag a list to scroll it, swipe left-to-right to go back (one level up among subtasks; from
  the overview it leaves the app, as BACK does), and tap a subtask in the detail view to tick it off. One tap is enough
  everywhere in the app. The buttons keep working exactly as before; after a touch-scroll the
  selection sits on the row in the middle of the screen, so the next button press carries on
  from what you are looking at. Menus the watch itself draws — a task's **Complete / Details /
  Add subtask / Delete**, for one — take two taps: the first highlights an entry, the second
  confirms it. A long press of **Select** opens those menus from anywhere.
- **Complete / delete** — select a task to open its menu (for one with subtasks: a long
  press): **Complete** closes it in Todoist (instantly, no waiting), or **Delete** (with a confirmation) removes it.
- **Quick-complete** *(optional)* — turn it on in the phone settings and a single **Select**
  ticks a task without subtasks off; long-press still opens the menu. Ticked tasks stay in place, crossed out,
  and pressing one again undoes it. They are completed together once you leave the watch alone
  for four seconds, or when you leave the list.
- **Sound on completion** *(optional)* — a short two-note tone when a task is ticked off,
  on top of the vibration. Silent during Quiet Time or when the watch speaker is muted.
- **Background** — light, dark, or following the watch's own Dark Mode (PebbleOS 4.47 and later;
  `darkmode.c` tells how).
- **Text size** — **Automatic** (the default) follows the watch's own text size; or set task
  lists to **Small**, **Medium** or **Large** in the phone settings. The rows grow with the
  text so more titles fit, or fewer but bigger ones do.
- **Today in the app list** — Doist's line in the launcher shows how many tasks are due today
  or overdue ("Today: 5"), and drops it at midnight.
- **Timeline pins** *(optional)* — turn on **Show on timeline** in the phone settings and
  your tasks due in the next few days appear as pins on the Pebble timeline, each with a
  reminder that buzzes at the deadline. Completing, deleting or rescheduling a task clears
  or moves its pin automatically. Tasks with a date but no time are pinned at 8:00; turn off
  **Include tasks without a time** to leave those out.

The Todoist API token lives **only on your phone** (Clay settings) and is never sent
to the watch.

## Setup

1. Get a Todoist API token: Todoist → **Settings → Integrations → Developer → API token**.
2. On the phone, open the app's settings (Clay). **First time is two steps** because the
   list of Todoist lists can only be fetched once a token is present:
   - Enter the **API token** and **save**.
   - Reopen settings → tick the **lists** to show on the watch, choose the **Quick Launch**
     start screen, optionally enable **Show on timeline**, and save again.

   **Language** and **text size** can be set at any point, with or without a token.
3. (Optional) Bind PebbleDoist to **Quick Launch** on the watch (Settings → Quick Launch)
   for a one-press "speak a task" flow.

## Build & run

```sh
pebble clean && pebble build          # clean is required after messageKeys/resource changes
pebble install --emulator emery       # emery emulator (dictation needs a real device)
pebble install --cloudpebble          # real PT2 via Dev Connect
python3 tools/release.py              # size-optimized build/PebbleDoist-release.pbw for the store
```

`tools/release.py` produces the `.pbw` to upload to the appstore: it minifies the JS bundle
and drops the source map, roughly halving the download (needs `node`/`npx`; terser is fetched
on first run).

The emulator's JS reaches the real internet, so with a real token you can test the
lists, add and complete in the emulator. **Dictation needs a real device** (the emulator
has no microphone), and **timeline pins need a real device** (they use your phone's
Pebble/Rebble account).

**Touch in the emulator.** The pebble tool has no touch command, but qemu-pebble does emulate
the Time 2 touchscreen, so gestures can be injected over QEMU's QMP socket:

```sh
export PEBBLE_QEMU_PATH=$PWD/tools/qemu-touch-wrapper.sh   # adds -icount and the QMP socket
pebble install --emulator emery
tools/touch.py tap 100 60                  # screen pixels
tools/touch.py swipe 100 200 100 90
```

Needs **SDK 4.33.1 or newer**: the 4.33 emulator image still faults the moment an app opts
into touch navigation. The wrapper's `-icount` is a separate workaround, for emulated timers
stalling under WSL2.

## Architecture

- `src/pkjs/index.js` — Todoist API v1 (Bearer auth): `GET /projects`, `GET /labels`,
  `GET /tasks` (per list, `today | overdue`, `@label` and `subtask` filters, page by page),
  `GET /tasks/{id}` (details on demand), `POST /tasks` (with `due_string`), `POST /tasks/{id}/close`, `DELETE /tasks/{id}`.
  Fetches on the phone and streams only `id + title + due + done` to the watch, one message per
  ACK, so the inbox never overflows; a task's description + labels are fetched separately when
  its detail view opens. When enabled, it also pushes timeline pins to the Rebble timeline web
  API (`getTimelineToken` → `PUT`/`DELETE /v1/user/pins/{id}`), keyed by task id.
- `src/pkjs/due.js` (reading a due date), `today.js` (order and times of the Today list),
  `projects.js` (order of the lists), `levels.js` (tasks within tasks), `sections.js`
  (which sections are folded, kept on the phone) — tests in `tools/test/`, run with `node`.
- `src/pkjs/i18n.js` — translations and the Clay settings page; the list checkboxes are
  generated at runtime from your live Todoist lists.
- `src/c/` — `data` (fixed arrays + the on-demand detail buffer), `config` (AppMessage
  inbox/outbox + persisted settings), `project_list` / `task_list` / `label_list` (MenuLayer +
  ActionMenu), `task_detail` (scrolling detail with description + label badges), `header_bar`
  (shared accent top bar: icon / title / open-task count / time), `dictation_flow` (voice
  capture), `cache` (persisted lists for instant paint), `i18n` (on-watch translations),
  `touch_nav` (the app's own tap/pan recognizers on top of the system touch bridge, plus the
  hand-rolled raw-touch path kept behind `TOUCH_NAV_SYSTEM_BRIDGE`), `pebbledoist` (main;
  Quick-Launch gating via `launch_reason()`).

Store assets live in `store/`: `DESCRIPTION.md` (the listing text), `icon-80.png`
and `icon-144.png`, and `screenshots/`. The launcher menu icon and the store icons
are generated by `tools/gen_icon.py` / `tools/gen_marketing.py`
(Pillow via a local `uv` venv).

## Possible follow-ups

See [`TODO.md`](TODO.md) for the roadmap (dictated dates in every language, on-watch
reschedule, priority display + sort, reopen recently-completed, and performance/size cleanups).
