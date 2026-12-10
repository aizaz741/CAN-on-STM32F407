# CAN on STM32F407

Implementing bxCAN peripheral on the STM32F407G-DISC1 (STM32F407VGT6), using STM32CubeIDE and the HAL. Each step adds one layer, from a minimal loopback test towards a real two-node bus with error handling.

## Hardware and tools

<img align="right" src="docs/images/STM32F407G-DISC1.jpg" alt="STM32F407G-DISC1 board running the CAN loopback test" width="150">

- STM32F407G-DISC1
- STM32CubeIDE 1.15.1, STM32 HAL
- Debug output through Serial Wire Viewer (SWV/ITM) as the on-board ST-LINK has no virtual COM port

<br clear="right">

## Steps

| Step | Content | Doc |
|---|---|---|
| 1 | CAN1 loopback at 0.5 Mbit/s, interrupt-driven RX, SWV logging | [step-01](docs/step-01-loopback-baseline.md) |
| 2 | Refactor into a `can_app` module, filter accept/reject tests | [step-02](docs/step-02-can-app-module-and-filter-tests.md) |
| 3 | 10,000-frame stress test, TX-to-RX latency measurement | Planned | |
| 4 | Bit timing calculator (Python) checked against the hardware config | Planned |
| 5 | Real bus: CAN1 and CAN2 on one board with two transceivers | Planned |
| 6 | Error handling and bus-off recovery | Planned |

## Step 1 Scope

Step 1 runs in **loopback mode**. It checks the clock and bit timing configuration, filter setup, TX mailboxes, the RX interrupt path and the application logic. Frames are sent from CAN1 and received again through the acceptance filter and the RX FIFO0 interrupt. Each payload carries a running counter and is compared byte by byte on reception.

```
RX id=0x123 dlc=8 data=8D 00 00 00 DE AD BE EF  [OK]  tx=142 rx=142 err=0
```

## Step 2 Scope

Step 2 stays in **loopback mode** and moves all CAN logic into a reusable `can_app` module. Received frames now go through an interrupt-fed ring buffer, so back-to-back frames can no longer overwrite each other. A self-test then checks the hardware acceptance filter: frames inside the ID range `0x120` to `0x12F` must arrive, and out-of-range or extended frames must be dropped.

## License

The STM32 HAL and CMSIS files in `Drivers/` carry their own licenses from STMicroelectronics. Application code in `Core/` is the author's own work on top of CubeMX-generated code.
