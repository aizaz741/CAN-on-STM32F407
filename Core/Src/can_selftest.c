#include "can_selftest.h"
#include "can_app.h"
#include <stdio.h>
#include <string.h>

#define FILTER_ID    0x120U
#define FILTER_MASK  0x7F0U   /* accepts std IDs 0x120..0x12F */

typedef struct
{
  const char *name;
  uint32_t    id;
  bool        ext;
  bool        passes_filter;   /* expected result in Phase B */
} vec_t;

static const vec_t k_vec[] =
{
  { "std 0x123 inside range",     0x123U,        false, true  },
  { "std 0x120 range low edge",   0x120U,        false, true  },
  { "std 0x12F range high edge",  0x12FU,        false, true  },
  { "std 0x11F just below",       0x11FU,        false, false },
  { "std 0x130 just above",       0x130U,        false, false },
  { "std 0x7FF max std ID",       0x7FFU,        false, false },
  /* upper 11 bits of the 29-bit ID equal 0x123, but IDE=1 must still reject */
  { "ext, STID bits match 0x123", 0x123U << 18,  true,  false },
};
#define N_VEC  (sizeof(k_vec) / sizeof(k_vec[0]))

static bool run_one(uint8_t idx, const vec_t *v, bool expect_rx)
{
  can_frame_t tx = { .id = v->id, .ext = v->ext, .dlc = 8 };
  for (uint8_t i = 0; i < 8; i++) tx.data[i] = (uint8_t)(0xA0U + idx * 8U + i);

  can_frame_t rx;
  while (can_app_receive(&rx)) { }               /* flush stale frames */

  uint32_t before = can_app_get_stats().rx_ok;
  bool sent = (can_app_send(&tx) == HAL_OK);

  uint32_t t0 = HAL_GetTick();
  while (!can_app_tx_idle() && (HAL_GetTick() - t0) < 10U) { }
  HAL_Delay(2);                                   /* let the RX ISR finish */

  uint32_t got  = can_app_get_stats().rx_ok - before;
  bool     have = can_app_receive(&rx);

  bool pass = sent && (got == (expect_rx ? 1U : 0U)) && (have == expect_rx);
  if (pass && have)
    pass = (rx.id == tx.id) && (rx.ext == tx.ext) && (rx.dlc == tx.dlc) &&
           (memcmp(rx.data, tx.data, 8) == 0);

  printf("  [%s] %-28s id=0x%08lX %s expect=%s got=%s\r\n",
         pass ? "PASS" : "FAIL", v->name, (unsigned long)v->id,
         v->ext ? "EXT" : "STD",
         expect_rx ? "RX  " : "DROP", have ? "RX" : "DROP");
  return pass;
}

static bool run_phase(bool accept_all)
{
  bool ok = true;
  for (uint8_t i = 0; i < N_VEC; i++)
  {
    bool expect_rx = accept_all ? true : k_vec[i].passes_filter;
    if (!run_one(i, &k_vec[i], expect_rx)) ok = false;
  }
  return ok;
}

bool can_selftest_run(void)
{
  bool all = true;

  printf("\r\n--- Phase A: accept-all (control) ---\r\n");
  if (can_app_filter_accept_all() != HAL_OK) return false;
  if (!run_phase(true)) all = false;

  printf("--- Phase B: std mask id=0x%03X mask=0x%03X ---\r\n",
         FILTER_ID, FILTER_MASK);
  if (can_app_filter_std_mask(FILTER_ID, FILTER_MASK) != HAL_OK) return false;
  if (!run_phase(false)) all = false;

  if (can_app_filter_accept_all() != HAL_OK) return false;

  printf("--- Self-test %s ---\r\n\r\n", all ? "PASSED" : "FAILED");
  return all;
}
