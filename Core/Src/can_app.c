/**
 * @file    can_app.c
 * @brief   Application layer over HAL bxCAN (CAN1).
 *
 * The RX interrupt drains FIFO0 into a software ring buffer
 * (single producer = ISR, single consumer = main loop), so back-to-back
 * frames are not lost while main is busy.
 */
#include "can_app.h"
#include <string.h>

//#define RX_QUEUE_LEN  16U   /* must be a power of two */
#define RX_QUEUE_LEN  CAN_APP_RX_QUEUE_LEN      /* replaces the old #define */

static CAN_HandleTypeDef *s_can;

static can_frame_t       s_q[RX_QUEUE_LEN];
static volatile uint32_t s_head;   /* written by ISR only  */
static volatile uint32_t s_tail;   /* written by main only */

static volatile can_stats_t s_stats;

static HAL_StatusTypeDef apply_filter(uint16_t idHigh, uint16_t idLow,
                                      uint16_t maskHigh, uint16_t maskLow)
{
  CAN_FilterTypeDef f = {0};

  f.FilterBank           = 0;
  f.FilterMode           = CAN_FILTERMODE_IDMASK;
  f.FilterScale          = CAN_FILTERSCALE_32BIT;
  f.FilterIdHigh         = idHigh;
  f.FilterIdLow          = idLow;
  f.FilterMaskIdHigh     = maskHigh;
  f.FilterMaskIdLow      = maskLow;
  f.FilterFIFOAssignment = CAN_RX_FIFO0;
  f.FilterActivation     = ENABLE;
  f.SlaveStartFilterBank = 14;   /* banks 0-13 CAN1, 14-27 CAN2 */

  return HAL_CAN_ConfigFilter(s_can, &f);
}

HAL_StatusTypeDef can_app_filter_accept_all(void)
{
  /* mask = 0 -> every bit is "don't care" */
  return apply_filter(0x0000, 0x0000, 0x0000, 0x0000);
}

HAL_StatusTypeDef can_app_filter_std_mask(uint16_t id, uint16_t mask)
{
  /*
   * 32-bit filter layout: STID[10:0] = bits 31..21, EXID = bits 20..3,
   * IDE = bit 2, RTR = bit 1.
   * -> in the HIGH half-word the 11-bit standard ID sits at bits 15..5.
   * Mask bits 2 and 1 set in the LOW half-word with ID bits 2/1 = 0
   * force IDE = 0 (standard) and RTR = 0 (data frame).
   */
  uint16_t idHigh   = (uint16_t)((id   & 0x7FFU) << 5);
  uint16_t maskHigh = (uint16_t)((mask & 0x7FFU) << 5);
  return apply_filter(idHigh, 0x0000, maskHigh, 0x0006);
}

HAL_StatusTypeDef can_app_init(CAN_HandleTypeDef *hcan)
{
  s_can  = hcan;
  s_head = 0;
  s_tail = 0;
  s_stats.tx_ok = 0;
  s_stats.tx_err = 0;
  s_stats.rx_ok = 0;
  s_stats.rx_dropped = 0;
  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
  DWT->CYCCNT = 0;
  DWT->CTRL  |= DWT_CTRL_CYCCNTENA_Msk;

  if (can_app_filter_accept_all() != HAL_OK) return HAL_ERROR;
  if (HAL_CAN_Start(s_can) != HAL_OK)        return HAL_ERROR;
  return HAL_CAN_ActivateNotification(s_can, CAN_IT_RX_FIFO0_MSG_PENDING);
}

uint32_t can_app_tx_free(void)
{
  return HAL_CAN_GetTxMailboxesFreeLevel(s_can);
}

HAL_StatusTypeDef can_app_send(const can_frame_t *frame)
{
  CAN_TxHeaderTypeDef h = {0};
  uint8_t  data[8];
  uint32_t mailbox;

  if (frame->ext) { h.ExtId = frame->id; h.IDE = CAN_ID_EXT; }
  else            { h.StdId = frame->id; h.IDE = CAN_ID_STD; }
  h.RTR = CAN_RTR_DATA;
  h.DLC = frame->dlc;
  h.TransmitGlobalTime = DISABLE;

  memcpy(data, frame->data, 8);

  HAL_StatusTypeDef st = HAL_CAN_AddTxMessage(s_can, &h, data, &mailbox);
  if (st == HAL_OK) s_stats.tx_ok++; else s_stats.tx_err++;
  return st;
}

bool can_app_tx_idle(void)
{
  return HAL_CAN_GetTxMailboxesFreeLevel(s_can) == 3U;
}

bool can_app_receive(can_frame_t *out)
{
  if (s_tail == s_head) return false;
  *out = s_q[s_tail];
  s_tail = (s_tail + 1U) & (RX_QUEUE_LEN - 1U);
  return true;
}

can_stats_t can_app_get_stats(void)
{
  can_stats_t c;
  c.tx_ok      = s_stats.tx_ok;
  c.tx_err     = s_stats.tx_err;
  c.rx_ok      = s_stats.rx_ok;
  c.rx_dropped = s_stats.rx_dropped;
  return c;
}

/* Overrides the weak HAL callback. Remove any other definition from main.c. */
void HAL_CAN_RxFifo0MsgPendingCallback(CAN_HandleTypeDef *hcan)
{
  CAN_RxHeaderTypeDef h;
  uint8_t d[8];

  while (HAL_CAN_GetRxFifoFillLevel(hcan, CAN_RX_FIFO0) > 0U)
  {
    if (HAL_CAN_GetRxMessage(hcan, CAN_RX_FIFO0, &h, d) != HAL_OK) break;

    uint32_t next = (s_head + 1U) & (RX_QUEUE_LEN - 1U);
    if (next == s_tail) { s_stats.rx_dropped++; continue; }

    can_frame_t *f = &s_q[s_head];
    f->ext = (h.IDE == CAN_ID_EXT);
    f->id  = f->ext ? h.ExtId : h.StdId;
    f->dlc = (uint8_t)h.DLC;
    f->rx_cycles = DWT->CYCCNT;
    memcpy(f->data, d, 8);

    s_head = next;
    s_stats.rx_ok++;
  }
}
