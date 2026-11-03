# Spikes

Throwaway hardware experiments. Each subfolder is a **standalone CMake project** —
deliberately not added to the root `CMakeLists.txt`, which builds the app and its
libraries. A spike that needs a library pulls it in itself via `add_subdirectory`
(see `s3-climate-sensor/CMakeLists.txt`), so it always builds against the current
library source.

A spike exists to answer one question that can't be answered by reading docs, and
to be deleted once answered. Its findings get written back into `PLAN.md` /
`CLAUDE.md`; the code itself is not meant to survive into the application.

| Spike | Question | Plan ref |
| --- | --- | --- |
| `s1-display-power` | Can we actually blank the panel, and does portrait rotation need a QML wrapper? | PLAN.md §3a, Milestone S1 + S2 |
| `s3-climate-sensor` | Does `ClimateSensorLib` read the SHT31 reliably, with plausible values? | PLAN.md Milestone S3 (SHT31 half) |

## Why these come before the app

Milestones M1–M4 are pure software that all assume the hardware cooperates. If
blanking turns out to be impossible on this monitor, the presence feature — the
reason this is a smart mirror rather than a wall poster — changes shape. Better to
know in week one than after four milestones of app code.

There is also a hard deadline: the Xyvolve monitor is inside a **30-day Amazon
return window**, and questions 1–3 in CLAUDE.md ("Open questions → The display")
decide whether it is the right panel at all. `s1-display-power` is built to answer
them.
