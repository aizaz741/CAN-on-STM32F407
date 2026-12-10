# Step 2: Refactor into a `can_app` module and acceptance-filter tests

Refactor means reorganising code.

## Weakness of Step 1

1. When a frame arrives, the interrupt copies it into one variable (`rxData`) and sets a flag. Your main loop prints it later. If two frames arrive before the main loop gets to the print, the second overwrites the first, and the first is gone with no error. Step 1 never shows this only because you send one frame every 500 ms. Send a burst of frames and it breaks.

2. bxCAN has hardware filters that was set to "accept-all" (mask = 0), so a frame can be rejected was not demonstrated.

3. CAN setup, filter, ISR and printing all in `main.c`, which was hard to read.

## Goal of Step 2

1. Move all CAN logic out of `main.c` into a `can_app` module.

2. Replace the single-frame receive buffer with a ring buffer (a small waiting line). The interrupt puts each frame at the back of the line, and the main loop takes them from the front. Nothing is overwritten.

3. Add a self-test that checks the filter both accepts and rejects the right frames.

## Strategy

### New module

| File | Role |
|---|---|
| `Core/Inc/can_app.h`, `Core/Src/can_app.c` | CAN API: `can_app_init`, `can_app_send`, `can_app_receive`, `can_app_tx_idle`, `can_app_get_stats`, filter helpers |
| `Core/Inc/can_selftest.h`, `Core/Src/can_selftest.c` | Filter accept/reject self-test |
| `Core/Src/main.c` | Now only initialises the module, runs the self-test, then sends a frame every 500 ms and prints received frames |

### RX path

- When a frame arrives, the CAN hardware triggers an interrupt.
- The interrupt function (`HAL_CAN_RxFifo0MsgPendingCallback`, defined in `can_app.c`) takes every waiting frame out of the hardware receive FIFO and puts it into a software queue (ring buffer) that holds up to 16 frames.
- The main loop later reads the frames from that queue one by one.
- The interrupt only adds frames at the end of the queue and the main loop only removes them from the front, so they never write to the same place and no locking is needed on this single-core Cortex-M4.
- If the buffer is full, the new frame is discarded and the `rx_dropped` is incremented, so overflow is visible instead of silent.

## Filter configuration

The CAN hardware has a filter that decides which received frames reach the program. Frames that do not pass are discarded by the hardware, so the CPU never sees them.

The filter uses two numbers:

- **Filter ID:** the ID pattern to look for.
- **Mask:** says which parts of the ID must match the pattern. A mask bit of 1 means "must match", and a mask bit of 0 means "don't care".

In this project the filter ID is `0x120` and the mask is `0x7F0`. Written in hex, the mask `0x7F0` means: the first two hex digits must match, and the last hex digit is ignored. So the filter accepts every ID that starts with `0x12`:

| Frame ID | Result | Reason |
|---|---|---|
| `0x120` to `0x12F` | accepted | starts with `0x12` |
| `0x11F` | dropped | starts with `0x11` |
| `0x130` | dropped | starts with `0x13` |
| `0x7FF` | dropped | starts with `0x7F` |

The filter is also set to accept only **standard data frames**. A frame with an extended (29-bit) ID is dropped even if its first bits look like `0x123`. This is why the extended test frame `0x048C0000` is rejected in the self-test.

### Technical note (register layout)

The filter register is 32 bits wide, and the 11-bit standard ID is stored near the top of it, at bits 31 to 21. Because the HAL code writes the register in two 16-bit halves, the ID sits at bits 15 to 5 of the high half, so the code shifts it left by 5 (`id << 5`). The two lowest control bits of the register are IDE (0 = standard, 1 = extended) and RTR (0 = data frame, 1 = remote request). The code sets these to 0 in the filter and to 1 in the mask (`0x0006`), which means "IDE must be 0 and RTR must be 0".

## Self-test and Result

SWV ITM console output (Port 0):

<img src="images/step02-swv-output1.png" alt="SWV console output1, step 1" width="600">

**Phase A (accept-all)**: all 7 test frames arrived (got=RX). This is the control, and it proves the setup is healthy.

**Phase B (filter allows only 0x120 to 0x12F)**: the first three frames (0x123, 0x120, 0x12F) arrived, as expected. The last four were blocked (`got=DROP`): 0x11F, 0x130, 0x7FF, and the extended frame.

After the self-test the normal 500 ms stream continues:

`tx=15 rx=11` is a useful check. The test sent 14 frames and then the normal stream's first frame, so 15 were sent. 7 + 3 arrived during the test, plus the first normal frame, so 11 were received. The difference of 4 is exactly the four frames the filter blocked.

After about 500 frames:

<img src="images/step02-swv-output2.png" alt="SWV console output1, step 2" width="600">

- `tx` and `rx` are still 4 apart (501 vs 497). That gap never grows, so no frame has been lost since the test.
- `err=0 drop=0` means no send errors and no overflow in the receive queue.

If the self-test fails, the red LED (PD14) turns on. The green LED (PD12) toggles on every received frame.

## Limitations

- Internal loopback only.
- Only one filter bank and FIFO0 are used.
- Error and bus-off interrupts are not enabled.
- The self-test waits a fixed 2 ms for the RX interrupt, which is ample at 500 kbit/s in loopback but is a timing assumption.

