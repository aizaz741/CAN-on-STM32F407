#ifndef CAN_SELFTEST_H
#define CAN_SELFTEST_H

#include <stdbool.h>

/**
 * Loopback self-test of the bxCAN acceptance filter.
 * Phase A: accept-all control (every vector must arrive).
 * Phase B: std mask filter 0x120/0x7F0 (only 0x120..0x12F std data frames arrive).
 * Prints a PASS/FAIL line per vector via printf. Returns true if all passed.
 * Leaves the filter in accept-all state.
 */
bool can_selftest_run(void);

#endif /* CAN_SELFTEST_H */
