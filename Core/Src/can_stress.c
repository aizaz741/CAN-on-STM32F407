/**
 * @file    can_stress.c
 * @brief   Step 3: loopback stress test with TX->RX-queue latency (DWT).
 *
 * Payload: bytes 0..3 = sequence number, bytes 4..7 = ~sequence number.
 * The TX timestamp is kept in a local table indexed by sequence number, the
 * RX timestamp is taken by the ISR when the frame is pushed into the queue
 * (can_frame_t.rx_cycles). Latency = rx_cycles - tx_cycles[seq].
 *
 * Do not printf inside the measured loops: ITM_SendChar can block.
 */
#include "can_stress.h"
#include "can_app.h"
#include <stdio.h>
#include <string.h>

#define STRESS_ID  0x123U

static uint32_t s_tx_cycles[STRESS_MAX_FRAMES];
static uint32_t s_last_progress;

static void put32(uint8_t *p, uint32_t v)
{
  p[0] = (uint8_t)v;         p[1] = (uint8_t)(v >> 8);
  p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

static uint32_t get32(const uint8_t *p)
{
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
         ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint64_t cycles_to_ns(uint64_t c)
{
  return c * 1000000000ULL / SystemCoreClock;
}

static void print_us(const char *label, uint64_t cycles)
{
  uint64_t ns = cycles_to_ns(cycles);
  printf("  %-8s %6lu.%03lu us  (%lu cycles)\r\n", label,
         (unsigned long)(ns / 1000U), (unsigned long)(ns % 1000U),
         (unsigned long)cycles);
}

static void drain(stress_result_t *r, uint32_t *expect)
{
  can_frame_t rx;
  while (can_app_receive(&rx))
  {
    r->received++;
    s_last_progress = HAL_GetTick();

    uint32_t seq = get32(&rx.data[0]);
    uint32_t inv = get32(&rx.data[4]);
    bool ok = (rx.id == STRESS_ID) && !rx.ext && (rx.dlc == 8U) &&
              (inv == ~seq) && (seq < STRESS_MAX_FRAMES);
    if (!ok) { r->bad_payload++; continue; }

    if (seq != *expect) r->out_of_order++;
    *expect = seq + 1U;                       /* resync after a gap */

    uint32_t lat = rx.rx_cycles - s_tx_cycles[seq];   /* wrap-safe */
    if (lat < r->lat_min) r->lat_min = lat;
    if (lat > r->lat_max) r->lat_max = lat;
    r->lat_sum += lat;
  }
}

bool can_stress_run(uint32_t total, uint32_t burst, uint32_t gap_ms,
                    stress_result_t *r)
{
  if (total == 0U || total > STRESS_MAX_FRAMES || burst == 0U) return false;

  memset(r, 0, sizeof(*r));
  r->total = total; r->burst = burst; r->gap_ms = gap_ms;
  r->lat_min = UINT32_MAX;

  can_frame_t junk;
  while (can_app_receive(&junk)) { }
  can_stats_t s0 = can_app_get_stats();

  uint32_t sent = 0, expect = 0;
  s_last_progress = HAL_GetTick();
  uint32_t t_start = DWT->CYCCNT;

  while (r->received < total && !r->timeout)
  {
    /* --- one burst: as fast as the 3 TX mailboxes allow --- */
    for (uint32_t b = 0; b < burst && sent < total && !r->timeout; )
    {
      if (can_app_tx_free() > 0U)
      {
        can_frame_t f = { .id = STRESS_ID, .ext = false, .dlc = 8 };
        put32(&f.data[0], sent);
        put32(&f.data[4], ~sent);

        s_tx_cycles[sent] = DWT->CYCCNT;      /* stamp right before send */
        (void)can_app_send(&f);               /* failures show up in tx_err */
        sent++; b++;
        s_last_progress = HAL_GetTick();
      }
      drain(r, &expect);
      if (HAL_GetTick() - s_last_progress > 200U) r->timeout = true;
    }

    /* --- gap between bursts (keep consuming) --- */
    uint32_t t_gap = HAL_GetTick();
    do
    {
      drain(r, &expect);
      if (HAL_GetTick() - s_last_progress > 200U) { r->timeout = true; break; }
    } while ((HAL_GetTick() - t_gap) < gap_ms);
  }

  r->elapsed = DWT->CYCCNT - t_start;
  r->sent    = sent;

  can_stats_t s1 = can_app_get_stats();
  r->tx_err = s1.tx_err     - s0.tx_err;
  r->drop   = s1.rx_dropped - s0.rx_dropped;

  return !r->timeout && r->sent == total && r->received == total &&
         r->bad_payload == 0U && r->out_of_order == 0U &&
         r->tx_err == 0U && r->drop == 0U;
}

bool can_stress_overload(void)
{
  const uint32_t N   = 24U;
  const uint32_t CAP = CAN_APP_RX_QUEUE_LEN - 1U;   /* one slot is sacrificed */

  can_frame_t rx;
  while (can_app_receive(&rx)) { }
  can_stats_t s0 = can_app_get_stats();

  /* Send N frames while NOT consuming. */
  for (uint32_t i = 0; i < N; i++)
  {
    while (can_app_tx_free() == 0U) { }
    can_frame_t f = { .id = STRESS_ID, .ext = false, .dlc = 8 };
    put32(&f.data[0], i);
    put32(&f.data[4], ~i);
    (void)can_app_send(&f);
  }

  uint32_t t0 = HAL_GetTick();
  while (!can_app_tx_idle() && (HAL_GetTick() - t0) < 50U) { }
  HAL_Delay(2);

  can_stats_t s1 = can_app_get_stats();
  uint32_t d_rx   = s1.rx_ok      - s0.rx_ok;
  uint32_t d_drop = s1.rx_dropped - s0.rx_dropped;

  /* Drop-newest policy: the queue must hold seq 0..CAP-1, in order. */
  uint32_t n = 0; bool order_ok = true;
  while (can_app_receive(&rx))
  {
    if (get32(&rx.data[0]) != n) order_ok = false;
    n++;
  }

  bool pass = (d_rx == CAP) && (d_drop == N - CAP) && (n == CAP) && order_ok;
  printf("--- Overload (consumer stalled, %lu frames, queue cap %lu) ---\r\n",
         (unsigned long)N, (unsigned long)CAP);
  printf("  [%s] queued=%lu (exp %lu) dropped=%lu (exp %lu) oldest-kept-in-order=%s\r\n",
         pass ? "PASS" : "FAIL",
         (unsigned long)d_rx, (unsigned long)CAP,
         (unsigned long)d_drop, (unsigned long)(N - CAP),
         order_ok ? "yes" : "no");
  return pass;
}

void can_stress_print(const char *title, const stress_result_t *r)
{
  bool pass = !r->timeout && r->sent == r->total && r->received == r->total &&
              r->bad_payload == 0U && r->out_of_order == 0U &&
              r->tx_err == 0U && r->drop == 0U;

  printf("--- %s ---\r\n", title);
  printf("  total=%lu burst=%lu gap=%lums  sent=%lu recv=%lu\r\n",
         (unsigned long)r->total, (unsigned long)r->burst,
         (unsigned long)r->gap_ms, (unsigned long)r->sent,
         (unsigned long)r->received);
  printf("  err=%lu drop=%lu bad=%lu out_of_order=%lu timeout=%s\r\n",
         (unsigned long)r->tx_err, (unsigned long)r->drop,
         (unsigned long)r->bad_payload, (unsigned long)r->out_of_order,
         r->timeout ? "YES" : "no");

  if (r->received > 0U)
  {
    print_us("min", r->lat_min);
    print_us("avg", r->lat_sum / r->received);
    print_us("max", r->lat_max);
  }
  uint64_t ms_x1000 = cycles_to_ns(r->elapsed) / 1000U;   /* us */
  printf("  elapsed  %lu.%03lu ms\r\n",
         (unsigned long)(ms_x1000 / 1000U), (unsigned long)(ms_x1000 % 1000U));
  printf("  [%s]\r\n\r\n", pass ? "PASS" : "FAIL");
}
