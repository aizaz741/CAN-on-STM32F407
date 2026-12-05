# Step 1: CAN1 loopback baseline

## Goal

Show that CAN1 on the STM32F407 is configured correctly and that firmware can transmit a frame, have it pass the acceptance filter, and receive it by interrupt with the data intact. Loopback mode makes this possible on a single board without a transceiver or a second node.

## Data path

```
main loop                  bxCAN peripheral                          ISR
---------                  ----------------                          ---
AddTxMessage() --> TX mailbox --> (internal loopback) --> filter --> RX FIFO0
                                                                       |
                                                    interrupt: message pending
                                                                       |
                                       HAL_CAN_RxFifo0MsgPendingCallback()
                                         reads the frame, sets rxFlag
                                                                       |
main loop sees rxFlag <------------------------------------------------+
prints the frame, compares payload, toggles LED
```

## Bit timing

The CAN peripheral is clocked by APB1 at 42 MHz.

| Parameter | Value | Note |
|---|---|---|
| Prescaler | 6 | 42 MHz / 6 = 7 MHz tq clock |
| Time quantum | 142.857 ns | 1 / 7 MHz |
| BS1 | 11 tq | before the sample point |
| BS2 | 2 tq | after the sample point |
| SJW | 1 tq | resynchronization jump width |
| Bit time | 14 tq = 2 us | 1 sync tq + BS1 + BS2 |
| Bit rate | 500 kbit/s | 1 / 2 us |
| Sample point | 85.7 % | (1 + 11) / 14 |

## Other CAN settings

| Setting | Value | Reason |
|---|---|---|
| Mode | Loopback | no transceiver or second node needed |
| Automatic bus-off management | Enabled | hardware recovers from bus-off |
| Automatic retransmission | Enabled | normal CAN behavior |
| Receive FIFO locked | Disabled | newest frame overwrites oldest if full |
| Transmit FIFO priority | Disabled | lowest ID goes out first |
| Filter | bank 0, mask mode, mask 0 | accepts every frame |

## Firmware behavior

- Every 500 ms a frame with ID `0x123` (standard, 8 bytes) is sent. Bytes 0 to 3 hold a running counter, bytes 4 to 7 hold `DE AD BE EF`.
- The RX interrupt callback reads the frame from FIFO0 and sets a flag. Printing is done in the main loop to keep the ISR short.
- The main loop compares the received payload with the transmitted one and prints the result together with tx, rx and error counters.
- Debug output goes through ITM (SWV), because the on-board ST-LINK provides no virtual COM port.
- If initialization fails, `Error_Handler()` lights the red LED.

## Result

<img src="docs/images/step01-swv-output.png" alt="STM32F407G-DISC1 board" width="500">

16 frames sent, 16 received, 0 errors, every payload identical. The counter in the payload is one lower than the tx count at the time of printing, because the counter is written into the frame before the tx count is incremented.

## What this proves, and what it does not

Proven:

- The clock tree and bit timing values are accepted by the peripheral.
- Initialization, start, TX mailbox handling and the RX interrupt path work.
- An accept-all filter delivers frames to FIFO0.
- Payload integrity holds through the internal path.

Not proven:

- That the 0.5 Mbit/s timing works on a real wire (propagation delay, sample point margin).
- Arbitration, ACK behavior and error frames, since no second node is involved.
- Transceiver and pin behavior.
- Filter rejection, because the filter accepts everything. This is the first item of Step 2.

## Next

Step 2 moves the CAN code into its own module and adds filter tests with pass/fail results.
