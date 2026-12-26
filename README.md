# Distributed Batch Processor

A C++17 batch processor, built step by step. **Today:** a multithreaded
processor, and a TCP coordinator that distributes jobs to several worker
processes on one machine (loopback). **Next:** failure handling.

## Status

- [x] Milestone 1: Sequential batch processor
- [x] Milestone 2: Multithreaded execution (worker pool + job queue)
- [x] Milestone 3 (prototyoe): Coordinator and workers over TCP
- [ ] Milestone 4: Task states and scheduling
- [ ] Milestone 5: Failure detection and retries

## How it works

```
jobs file -> parse/validate -> vector<job> (each job has a unique index)
                  |
        main thread: push() each job, then close()
                  |
   JobQueue (mutex + condition_variable + queue + closed flag)
                  |
   N worker threads: while (pop(j)) results[j.index] = count_primes(j.n)
                  |
        join() -> print results and total time
```
## TCP version (prototype)

```
coordinator: queue of jobs -> one thread per connected worker
   thread: pop job -> send "id n" -> wait for "id count" -> store at job index
worker (separate process): receive job -> count primes -> send reply
```

- Messages use a 4-byte length prefix (network byte order), with a size limit.
- The coordinator validates every reply: format, matching job id, non-negative count.
- If a worker disconnects mid-job, that job is reported as `FAILED` (no retry yet).
- The coordinator listens on `127.0.0.1:5000` only.

Build and run (three terminals, or start the workers in the background):

```bash
g++ -std=c++17 -O2 -pthread network/coordinator_jobs.cpp -o build/coordinator_jobs
g++ -std=c++17 -O2 -pthread network/worker.cpp -o build/worker
./build/coordinator_jobs        # waits for 3 workers, runs 12 built-in jobs
./build/worker                  # start 3 of these
```

Current limits: 3 workers and 12 jobs are hardcoded, everything runs on one
machine, and the coordinator waits until all 3 workers have connected.
- **Workload:** count primes below N (CPU-bound, deterministic, easy to verify).
- **JobQueue:** workers sleep when it is empty; after `close()` they finish
  the remaining jobs and exit. `push()` after `close()` returns `false`.
- **Results:** each job writes to its own index in a pre-sized vector, and
  results are read only after all threads are joined.

## Build and run

```bash
g++ -std=c++17 -O2 -pthread src/batch_processor.cpp -o batch_processor
./batch_processor [thread_count] # default: hardware_concurrency()
```

The program reads `jobs.txt` from the current directory. Each line is:

```
id N
```

Invalid lines and negative values are rejected with a message on stderr.
A sample file is in `data/`.

## Benchmarks

48 jobs of different sizes, `-O2`, no sanitizers. Each row is a single run.

| Machine | CPU | RAM |
|---|---|---|
| Laptop/PC | Intel i5-10400F, 6 cores / 12 threads | 16 GB |
| Server | Intel Xeon L5640 2.27 GHz (2010-era), 12 cores / 24 threads, CentOS 7, GCC 9 | 47 GB |

| Threads | PC time (s) | PC speedup | Server time (s) | Server speedup |
|---:|---:|---:|---:|---:|
| 1 | 83.2 | 1.00x | 127.1 | 1.00x |
| 2 | 43.4 | 1.92x | 65.7 | 1.93x |
| 4 | 22.7 | 3.67x | 34.9 | 3.65x |
| 8 | 14.0 | 5.93x | 19.8 | 6.41x |
| 12 | 12.0 | 6.96x | 15.0 | 8.46x |
| 24 | n/a | n/a | 13.3 | 9.57x |

Notes:
- Speedup = time with 1 thread / time with N threads.
- Gains flatten beyond the physical core count (6 on the PC, 12 on the
  server), consistent with hyperthreading: two threads on one core do not
  run at 2x.
- The server's CPU is much older, so its absolute times are slower. The
  PC's higher per-core speed is likely due to a newer architecture and
  clock, not measured separately.
- Server load average was about 1.2 during the runs.
- Single runs, so small variations are expected.

## Testing

ThreadSanitizer (`-fsanitize=thread`) was run on the job queue and the worker
pool with no reports. Test programs are in `experiments/`.

## Limitations

- Distribution is multi-process on one host, not multi-machine.
- No retry: a job lost to a worker crash stays `FAILED`.
- No timeouts: a hung (not crashed) worker blocks its thread.
- No persistence: a coordinator crash loses all state.

## Roadmap

- [ ] Coordinator and worker processes over TCP
- [ ] Task states, timeouts, retries
- [ ] Failure demo (kill a worker, jobs still finish)
- [ ] Distributed benchmarks
