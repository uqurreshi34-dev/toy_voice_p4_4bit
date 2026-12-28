// Running one piece of work on both of the ESP32-P4's cores.
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

// fn(arg, part) does half the work: part 0 or part 1. two_cores_run() runs part 1 on core 1 and
// part 0 here (core 0), and returns when both are done. The two parts must not write the same
// memory. Called from core 1, or if the helper task cannot start, both parts run here in turn.
typedef void (*two_cores_fn)(void *arg, int part);

void two_cores_run(two_cores_fn fn, void *arg);

#ifdef __cplusplus
}
#endif
