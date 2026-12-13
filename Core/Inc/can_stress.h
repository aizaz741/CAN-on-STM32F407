/**
 * @file    can_stress.h
 * @brief   Step 3: loopback stress test with TX->RX-queue latency (DWT).
 */
#ifndef CAN_STRESS_H
#define CAN_STRESS_H

#include <stdbool.h>
#include <stdint.h>

#define STRESS_MAX_FRAMES  10000U   /* size of the TX timestamp table (40 kB) */

typedef struct
{
  uint32_t total;          /* requested */
  uint32_t burst;
  uint32_t gap_ms;

  uint32_t sent;
  uint32_t received;
  uint32_t bad_payload;    /* wrong id/ext/dlc or seq != ~inv */
  uint32_t out_of_order;
  uint32_t tx_err;         /* delta of can_stats_t.tx_err during the run */
  uint32_t drop;           /* delta of can_stats_t.rx_dropped during the run */
  bool     timeout;

  uint32_t lat_min;        /* CPU cycles */
  uint32_t lat_max;
  uint64_t lat_sum;
  uint32_t elapsed;        /* CPU cycles, first send -> last frame received */
} stress_result_t;

/** Sends `total` frames in bursts of `burst` with `gap_ms` between bursts.
 *  Returns true only if every frame arrived intact, in order, err=0, drop=0. */
bool can_stress_run(uint32_t total, uint32_t burst, uint32_t gap_ms,
                    stress_result_t *r);

/** Stalls the consumer on purpose and checks the ring buffer drops exactly
 *  the frames it should (newest are dropped, oldest are kept in order). */
bool can_stress_overload(void);

void can_stress_print(const char *title, const stress_result_t *r);

#endif /* CAN_STRESS_H */
