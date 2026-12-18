# CAN on STM32F407

Implementing bxCAN peripheral on the STM32F407G-DISC1 (STM32F407VGT6), using STM32CubeIDE and the HAL. Each step adds one layer, from a minimal loopback test towards a real two-node bus with error handling.

## Hardware and tools

<img align="right" src="docs/images/STM32F407G-DISC1.jpeg" alt="STM32F407G-DISC1 board running the CAN loopback test" width="200">

- STM32F407G-DISC1
- STM32CubeIDE 1.15.1, STM32 HAL
- Debug output through Serial Wire Viewer (SWV/ITM) as the on-board ST-LINK has no virtual COM port

<br clear="right">

## Steps

| Step | Content | Doc |
|---|---|---|
| 1 | CAN1 loopback at 0.5 Mbit/s, interrupt-driven RX, SWV logging | [step-01](docs/step-01-loopback-baseline.md) |
| 2 | Refactor into a `can_app` module, filter accept/reject tests | [step-02](docs/step-02-can-app-module-and-filter-tests.md) |
| 3 | 10,000-frame stress test, TX-to-RX latency measurement | [step-03](docs/step-03-stress-test.md) | |
| 4 | Bit timing calculator (Python) checked against the hardware config | Planned |
| 5 | Real bus: CAN1 and CAN2 on one board with two transceivers | Planned |
| 6 | Error handling and bus-off recovery | Planned |

## Step 1 Scope

Step 1 runs in **loopback mode**. It checks the clock and bit timing configuration, filter setup, TX mailboxes, the RX interrupt path and the application logic. Frames are sent from CAN1 and received again through the acceptance filter and the RX FIFO0 interrupt. Each payload carries a running counter and is compared byte by byte on reception.

```
RX id=0x123 dlc=8 data=8D 00 00 00 DE AD BE EF  [OK]  tx=142 rx=142 err=0
```

## Step 2 Scope

Step 2 moves all CAN logic into a reusable `can_app` module. Received frames now go through an interrupt-fed ring buffer, so back-to-back frames can no longer overwrite each other. A self-test then checks the hardware acceptance filter: frames inside the ID range `0x120` to `0x12F` must arrive, and out-of-range or extended frames must be dropped.

## Step 3 Scope

Step 3 tests how the `can_app` module behaves under heavy load. The board sends 10,000 frames in quick bursts and checks that every frame arrives complete, unchanged and in the right order. It also measures how long each frame takes from being sent to being received, and reports the shortest, average and longest time. A deliberate overload test then stops the receiver from reading, to confirm that when the queue is full the extra frames are dropped, counted, and the oldest ones are kept in order. Finally, the measured times are compared with the time a frame should take at 500 kbit/s.

```
total=10000 burst=8 gap=1ms  sent=10000 recv=10000
err=0 drop=0 bad=0 out_of_order=0 timeout=no
```

## License

The STM32 HAL and CMSIS files in `Drivers/` carry their own licenses from STMicroelectronics. Application code in `Core/` is the author's own work on top of CubeMX-generated code.
