# CAN on STM32F407

Step-by-step bring-up of the bxCAN peripheral on the STM32F407G-DISC1 (STM32F407VGT6), using STM32CubeIDE and the HAL. Each step adds one layer, from a minimal loopback test towards a real two-node bus with error handling. Every step is documented and tagged in Git.

## Hardware Setup

<img src="docs/images/STM32F407G-DISC1.jpg" alt="STM32F407G-DISC1 board" width="500">

## Steps

| Step | Content | Status | Doc |
|---|---|---|---|
| 1 | CAN1 loopback at 0.5 Mbit/s, interrupt-driven RX, SWV logging | Done | [step-01](docs/step-01-loopback-baseline.md) |
| 2 | Refactor into a `can_app` module, filter accept/reject tests | Planned | |
| 3 | 10,000-frame stress test, TX-to-RX latency measurement | Planned | |
| 4 | Bit timing calculator (Python) checked against the hardware config | Planned | |
| 5 | Real bus: CAN1 and CAN2 on one board with two transceivers | Planned | |
| 6 | Error handling and bus-off recovery | Planned | |

## Step 1 result

Frames are sent from CAN1 and received again through the acceptance filter and the RX FIFO0 interrupt. Each payload carries a running counter and is compared byte by byte on reception.

```
RX id=0x123 dlc=8 data=8D 00 00 00 DE AD BE EF  [OK]  tx=142 rx=142 err=0
```

## Scope and limits

Step 1 runs in **loopback mode**. It checks the clock and bit timing configuration, filter setup, TX mailboxes, the RX interrupt path and the application logic. It does **not** check the physical layer, arbitration between nodes, ACK behavior, error frames or transceiver behavior. Those need a real bus and are covered in later steps.

## Hardware and tools

- STM32F407G-DISC1 (no external CAN transceiver needed for Step 1)
- STM32CubeIDE 1.15.1, STM32 HAL
- Debug output through SWV/ITM (the on-board ST-LINK has no virtual COM port)

## Build and run

1. Open the project in STM32CubeIDE (File, Open Projects from File System, select this folder).
2. Build the Debug configuration.
3. Start a debug session with Serial Wire Viewer enabled and Core Clock set to 168 MHz.
4. Open the SWV ITM Data Console, enable port 0, start the trace, and resume.

## Configuration summary

| Item | Value |
|---|---|
| System clock | 168 MHz (HSE 8 MHz, PLL) |
| APB1 (CAN clock) | 42 MHz |
| Prescaler / BS1 / BS2 / SJW | 6 / 11 tq / 2 tq / 1 tq |
| Bit rate | 500 kbit/s (14 tq per bit, sample point 85.7 %) |
| Mode | Loopback |
| CAN1 pins | PD0 (RX), PD1 (TX) |

## License

The STM32 HAL and CMSIS files in `Drivers/` carry their own licenses from STMicroelectronics. Application code in `Core/` is the author's own work on top of CubeMX-generated code.
