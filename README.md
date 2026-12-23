# SafeStack

A small thread-safe stack in C++17: one header, built on a vector, a mutex and a condition variable.

The demo runs two producers, one slower consumer, a thread that prints stats every 0.2 s and a thread that prints the whole stack every 0.5 s. Part of one run:

```
size 4 | sum 716 | min 109 | max 220
size 7 | sum 1108 | min 72 | max 220
--- 9 items ---
  alpha | upycl | 109
  alpha | lywununiolhy | 220
  alpha | miuwby | 169
  ...
size 18 | sum 2215 | min 16 | max 220
...
finished, consumer took 45 items
```

## How it works

- **Printing from a snapshot.** `print_all_items()` copies the vector under the lock, lets go, then prints. Console output is slow, and nobody should wait for it to push or pop.
- **Waiting until a time, not for a time.** `wait_until_time()` takes an absolute deadline. With `sleep_for(200ms)` in a loop, the time spent working is added to every cycle and the schedule drifts.
- **Stopping.** `finish()` wakes every sleeping thread. Periodic threads stop straight away, and `pop()` hands out what is left before returning false.
- **No nested locks.** The console has its own mutex, and no thread holds it together with the stack's mutex, so the two cannot deadlock.

## What was hard

`push()` adds one item, so waking one thread with `notify_one()` looks like enough. It isn't. The periodic threads sleep on the same condition variable, and if one of them takes the wakeup it goes back to sleep while the thread in `pop()` never hears about the item. So `push()` uses `notify_all()`. Swap it for `notify_one()` and the `push_reaches_pop` test fails.

## Run it

```bash
make demo && ./demo
make test      # stress test under ThreadSanitizer
```

The stress test pushes 20,000 items from 4 threads into 4 consumers while another thread takes snapshots, and checks that each item comes out exactly once.

## Limits

- One mutex guards everything, so it will not scale to many busy threads. I have not benchmarked it.
- `notify_all()` wakes every waiting thread on each push. Two condition variables would avoid that.
- A snapshot copies the whole stack while holding the lock.
- The stack has no size limit, so a slow consumer lets it grow.
- If a periodic thread falls behind, it runs its missed ticks back to back.

MIT licensed.
