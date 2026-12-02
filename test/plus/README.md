# Plus tests

Host tests (no board) for the TamaPoke Plus game logic: battle engine, move data, party/box storage, gyms, loot,
the sound queue, and the player profile / achievements.

```bash
bash test/plus/run.sh
```

They build from a scratch copy of the sources without the generated `bdex.h` / `movedb.h`, so the expectations
(fallback move ladders, a tiny move fixture in `fixture/`) do not change when you regenerate the real data.
`balance_sim.cpp` is a Monte-Carlo balance check, not part of the pass/fail run.
