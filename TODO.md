# PebbleDoist — roadmap

Backlog from code/UX reviews and user feedback, last checked against 1.11.0. What has shipped
is in [`CHANGELOG.md`](CHANGELOG.md).

Effort: **S** small · **M** medium · **L** large.

## Next

- **Open subtasks instead of completing the parent** — Select on a task with subtasks completes
  it, and Todoist then completes every subtask along with it. Open the subtasks instead, at any
  depth ([#9](https://github.com/mrtruebeliever/PebbleDoist/issues/9)). **M–L**
- **Dictated dates in every language** — only Dutch dates are recognised now, and never with a
  time ([#8](https://github.com/mrtruebeliever/PebbleDoist/issues/8)). **M**
- **Duration on timeline pins** — a pin takes a `duration` in minutes; pass on the one from
  Todoist, as Today does. **S**
- **Reschedule / snooze on the watch** — a menu with *Today / Tomorrow / Next week* that calls
  the phone. The API has no separate reschedule call, only updating the task, and does not say
  whether a recurring task then keeps its recurrence: find that out first. **M**
- **Priority (p1–p4) display + sort** — Todoist returns `priority` on every task (4 = urgent)
  but the phone drops it. Show a coloured flag/bar on the row, distinct from the mark of the
  current task in Today, and sort p1 first. **M**
- **Recently-completed / reopen** — a short list of just-completed tasks that can be reopened
  (`POST /tasks/{id}/reopen`); the natural home for a longer-lived undo. **M**

## Features

- **Keep completed tasks without a connection** — tasks ticked off while the phone is out of
  reach wait in memory, so closing the app loses them. Save the queue (`s_closes` in
  `config.c`) and send it at the next start, with its number, so that a recurring task is
  never completed twice. **S–M**
- **Richer Today** — overdue tasks come first since 1.11.0; give them a heading of their own
  and colour their date red. **S–M**
- **Act from the detail view** — complete / reschedule directly in Details instead of backing
  out to the list. **S–M**
- **Project colours** — Todoist projects carry a colour; tint a leading glyph / left stripe,
  snapped to Pebble's palette. **S–M**
- **On-watch options menu** — extend the overview long-press menu (currently only *Refresh*)
  with *Sort* (priority/due) and *Text size*, so those aren't phone-only. **S**
- **Search / filter** — dictation-driven "find task" that filters the current list (phone does
  the matching; no keyboard). **M**
- **Quick-add from Today / label lists** — those contexts have no "+ New task"; add one that
  files to the default project. **S**

## UX / polish

- **12-hour times** — times of tasks are always shown in 24 hours, also on a watch set to 12
  (Today makes its own labels on the watch, the other lists get theirs from the phone). **S**
- **Project opens on the first task, not "+ New task"** — the add row is row 0, so opening a
  project highlights dictation and pushes tasks below the fold. Move the add row to the bottom
  (as the overview does) or pre-select the first task. **S**
- **Overview row-type glyphs** — Today / projects / Labels / New task all look identical; add a
  small leading icon per type (calendar / folder / tag / plus) for scannability. **S–M**
- **Marquee polish** — the scrolling selected title clips its first glyph (checkbox column is
  repainted over mid-glyph text) and the 60 ms timer runs the whole time the list is open.
  Add a small left inset, start only after the selection has been still ~1 s, and stop the
  timer when the title actually fits. **M** *(also a battery/CPU win)*
- **Detail loading feedback** — description + labels are fetched on demand and currently pop
  in; show a faint "Loading…" placeholder until `data_detail_ready()`, and show the task's
  priority + project. **S**
- **Contrast** — black on the #E44332 accent is ~3.9:1; fine indoors, worth a glance in bright
  sun. **S**

## Performance & size

- **Stop per-item full reloads** — a list that is refreshed is swapped in at once since 1.10.1,
  but on a first load `on_data_changed` still fires after every streamed item, and the overview
  reloads along even while hidden (no `is_shown` guard). Throttle, and skip windows that aren't
  shown. **S–M**
- **Drop the dead `taskCache` + parallelize counts** — `loadProjects` does up to 16 *serial*
  full-task fetches just for counts, feeding a `taskCache` that is never read. Delete the cache
  and fire the count requests in parallel — the slowest step on cold open. **M**
- **Share the three MenuLayer windows** — `project_list` / `task_list` / `label_list` duplicate
  `list_ready`, the refresh-bar helpers, `draw_text_row`, `draw_status_row` and most of
  `window_load`; extract a shared `list_ui` module. **M–L**
- **Trim RAM** — the lists are allocated to size, but a full one (64 tasks, ~12.5 KB) still
  leaves only about 5 KB on a Pebble 2 Duo. The label list (1 KB) could move to the heap too.
  Minor: drop `s_sel_task_id` (use `s_sel_task.id`), cache `open_task_total()`, share
  `getTodayTasks`/`getLabelTasks`. **S**
