# Recording, replaying and graphing play sessions

Tools for comparing two builds, or two settings, on the same play.

**Per-second record.** With `RECOMP_FPS_EVERY_SECOND=1` the log gets one `[perf  ] second ...` line per second:
frames per second, the longest gap between frames, the median and 99th-percentile gap, how many frames were late
(more than 1.5 refresh periods) or hitched (more than 3.5), the render thread's time per frame (busy / on a core),
the card's time per frame (needs `RECOMP_GPU_PROFILE=auto`, otherwise `n/a`), and draws and render passes per frame.

**Gamepad record and replay.** `RECOMP_INPUT_RECORD=file.sfinput` writes every change of what the game receives
(buttons, sticks) with the number of the presented frame. `RECOMP_INPUT_REPLAY=file.sfinput` plays it back at the
same frames, whatever the window focus. The game is not perfectly deterministic (particle and enemy counts differ a
little between replays), but the same scenes arrive at the same moments, so two replays of one file are comparable.
Measured on Corneria with a scripted recording: three runs of the same file gave city averages of 98.1, 96.4 and
95.0 fps, so differences under about 3 fps are noise.

**Graph.** `python3 docs/performance/session_graph.py out.html "Build A=path/recomp_run.log" "Build B=other.log" --to 100`
draws up to three sessions on one clock (time zero = the end of the tutorial, or `--align REGEX`) and prints how
steady each was. `make_charts.py` draws the README's fixed charts.
