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

Step 2 reorganizes the Step 1 code by moving all CAN logic out of `main.c` into `can_app` (init, send, receive, filter helpers, counters). Received frames now go through a 16-entry ring buffer filled by the RX interrupt, which fixes the Step 1 weakness where a second frame arriving early could overwrite the first without any error.

A self-test then checks the hardware acceptance filter in two phases. Phase A uses an accept-all filter as a control, and all 7 test frames must arrive. Phase B uses a mask filter for IDs `0x120` to `0x12F`, and only frames in that range may arrive, while out-of-range IDs and an extended frame with matching ID bits must be dropped. Each frame is compared byte by byte on reception.

```text
--- Phase B: std mask id=0x120 mask=0x7F0 ---
  [PASS] std 0x123 inside range       id=0x00000123 STD expect=RX   got=RX
  [PASS] std 0x11F just below         id=0x0000011F STD expect=DROP got=DROP
  [PASS] ext, STID bits match 0x123   id=0x048C0000 EXT expect=DROP got=DROP
--- Self-test PASSED ---
RX id=0x123 dlc=8 data=E6 01 00 00 DE AD BE EF  tx=501 rx=497 err=0 drop=0
```

## License

The STM32 HAL and CMSIS files in `Drivers/` carry their own licenses from STMicroelectronics. Application code in `Core/` is the author's own work on top of CubeMX-generated code.
