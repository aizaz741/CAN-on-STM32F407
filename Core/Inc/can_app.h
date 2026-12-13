/**
 * @file    can_app.h
 * @brief   Thin application layer over HAL bxCAN (CAN1): init, send, ISR-fed
 *          RX queue, hardware filter helpers, counters.
 */
#ifndef CAN_APP_H
#define CAN_APP_H
#define CAN_APP_RX_QUEUE_LEN  16U   /* power of two */

#include "main.h"
#include <stdbool.h>
#include <stdint.h>

typedef struct
{
  uint32_t id;        /* 11-bit if ext == false, 29-bit if ext == true */
  bool     ext;
  uint8_t  dlc;       /* 0..8 */
  uint8_t  data[8];
  uint32_t rx_cycles;   /* DWT->CYCCNT when the ISR queued it (RX only) */
} can_frame_t;

typedef struct
{
  uint32_t tx_ok;       /* frames accepted into a TX mailbox */
  uint32_t tx_err;      /* AddTxMessage failures (e.g. no free mailbox) */
  uint32_t rx_ok;       /* frames that passed the HW filter and were queued */
  uint32_t rx_dropped;  /* passed the filter but SW queue was full */
} can_stats_t;

/** Number of free TX mailboxes (0..3). */
uint32_t can_app_tx_free(void);

/** Applies accept-all filter, starts CAN, enables RX FIFO0 interrupt. */
HAL_StatusTypeDef can_app_init(CAN_HandleTypeDef *hcan);

/** Hardware filter: accept every frame. */
HAL_StatusTypeDef can_app_filter_accept_all(void);

/**
 * Hardware filter: accept only STANDARD data frames where
 * (rx_id & mask) == (id & mask). Extended and remote frames are rejected.
 */
HAL_StatusTypeDef can_app_filter_std_mask(uint16_t id, uint16_t mask);

HAL_StatusTypeDef can_app_send(const can_frame_t *frame);

/** true when all three TX mailboxes are empty. */
bool can_app_tx_idle(void);

/** Pops one frame from the RX queue. Returns false if the queue is empty. */
bool can_app_receive(can_frame_t *out);

can_stats_t can_app_get_stats(void);

#endif /* CAN_APP_H */
