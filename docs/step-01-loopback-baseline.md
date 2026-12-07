# Step 1: CAN1 loopback baseline

## Objective

- To configure CAN1 peripheral on the STM32F407 correctly.
- Transmit a frame, pass it through the acceptance filter, and receive it by interrupt, and verify that the received payload matches the transmitted one.

## Data path

Loopback mode makes this possible on a single board without a transceiver or a second node.

```mermaid
flowchart TD
    A["Main loop<br/>HAL_CAN_AddTxMessage()"]:::app
    B["bxCAN<br/>TX mailbox"]:::hw
    C["bxCAN<br/>Internal loopback"]:::hw
    D["bxCAN<br/>Acceptance filter"]:::hw
    E["bxCAN<br/>RX FIFO0"]:::hw
    F["Interrupt<br/>RxFifo0MsgPendingCallback()<br/>reads frame, sets rxFlag"]:::isr
    G["Main loop<br/>Print frame, compare payload,<br/>toggle LED"]:::app

    A --> B --> C --> D --> E
    E -->|"message pending"| F
    F -->|"rxFlag = 1"| G

    classDef app fill:#388bfd33,stroke:#388bfd
    classDef hw fill:#8b949e33,stroke:#8b949e
    classDef isr fill:#d2992233,stroke:#d29922
```

## Configuration summary

| Item | Value |
|---|---|
| System clock | 168 MHz (HSE 8 MHz, PLL) |
| APB1 (CAN clock) | 42 MHz |
| Prescaler / BS1 / BS2 / SJW | 6 / 11 tq / 2 tq / 1 tq |
| Bit rate | 500 kbit/s (14 tq per bit, sample point 85.7 %) |
| Mode | Loopback |
| CAN1 pins | PD0 (RX), PD1 (TX) |

## Bit timing

The CAN peripheral is clocked by APB1 at 42 MHz.

<img src="images/step01-CAN1-parameter-config.png" alt="CAN1 paramter configuration, step 1" width="500">

| Parameter | Value | Note |
|---|---|---|
| Prescaler | 6 | Divides the CAN peripheral clock (APB1 = 42 MHz) to make the tq clock. 42 MHz / 6 = 7 MHz. |
| Time quantum | 142.857 ns | Computed: 1 / 7 MHz. This is the length of one tq |
| Bit Segment 1 (BS1) | 11 tq | Time before the sample point. It absorbs cable delay and clock mismatch between nodes. |
| Bit Segment 2 (BS2) | 2 tq | Time after the sample point. It leaves room for resynchronization and for the bit to finish. |
| Resync Jump Width (SJW) | 1 tq | How many tq a node may stretch or shrink a bit to re-align with the sender's edges. 1 is fine for a short bus with accurate clocks. |
| Time for one Bit | 2000 ns | Computed: (1 + BS1 + BS2) × tq = 14 × 142.857 ns. The extra 1 tq is the fixed sync segment. |
| Baud Rate | 500 kbit/s | Computed: 1 / 2000 ns. |
| Sample point | 85.7 % | The sample point is at (1 + BS1) / total = (1 + 11) / 14 ≈ 85.7% of the bit. |

## Other CAN settings

| Setting | Value | Reason |
|---|---|---|
| Mode | Loopback | no transceiver or second node needed |
| Automatic bus-off management | Enabled | If a node's transmit error counter exceeds 255, it goes "bus-off" and stops talking. |
| Automatic retransmission | Enabled | If a frame loses arbitration or gets no ACK can be retransmissited. |
| Receive FIFO locked | Disabled | If the FIFO fills up, the newest message overwrites the oldest. If Enabled, new messages are dropped and the old ones are kept. |
| Transmit FIFO priority | Disabled | Disable means the mailbox with the lowest ID goes out first. Enable sends in request order (chronological). |
| Filter | bank 0, mask mode, mask 0 | accepts every frame |

## Firmware behavior

- Every 500 ms a frame with ID `0x123` (standard, 8 bytes) is sent. Bytes 0 to 3 hold a running counter, bytes 4 to 7 hold `DE AD BE EF`.
- The RX interrupt callback reads the frame from FIFO0 and sets a flag. Printing is done in the main loop to keep the ISR short.
- The main loop compares the received payload with the transmitted one and prints the result together with tx, rx and error counters.
- Debug output through Serial Wire Viewer (SWV/ITM), because the on-board ST-LINK of STM32F407G-DISC1 provides no virtual COM port.
- If initialization fails, `Error_Handler()` lights the red LED.

## Result

<img src="images/step01-swv-output.png" alt="SWV console output, step 1" width="1300">

16 frames sent, 16 received, 0 errors, every payload identical. The counter in the payload is one lower than the tx count at the time of printing, because the counter is written into the frame before the tx count is incremented.
