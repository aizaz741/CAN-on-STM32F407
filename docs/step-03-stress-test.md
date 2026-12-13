# Step 3: 10,000-frame stress test with TX-to-RX latency (loopback)

## Goal

To conduct three tests:
1. **Baseline:** 1000 frames, one at a time, 2 ms gap (idle bus, isolates single-frame latency).
2. **Stress:** 10,000 frames in bursts of 8 with a 1 ms gap, consumer draining concurrently.
3. **Overload:** consumer deliberately stalled, 24 frames sent. Expected: 15 queued, 9 dropped, queue holds seq 0..14 in order.

## Setup

- **Bus:** bxCAN in internal loopback (no transceiver, no second node), 500 kbit/s, so one bit lasts 2 µs.
- **Receive path:** RX interrupt → 16-slot ring buffer (15 usable). When full, the newest frame is dropped and counted in `rx_dropped`.
- **Timing:** latency is measured with the Cortex-M4 DWT cycle counter at a 168 MHz CPU clock (1 cycle ≈ 5.95 ns).

## Method

- **Test frame.** Every frame has standard ID `0x123` and 8 data bytes. Bytes 0–3 hold a sequence number, bytes 4–7 hold its bitwise inverse. The receiver checks each frame twice:
- - **Intact:** ID, IDE and DLC are as sent, and bytes 4–7 are the inverse of bytes 0–3.
- - **In order:** the sequence number is exactly one more than the previous frame's.

- **Latency** = RX timestamp − TX timestamp, so it includes the HAL driver and ISR overhead.
- - **TX timestamp:** `DWT->CYCCNT` read immediately before `can_app_send()`, stored in a table indexed by sequence number.
- - **RX timestamp:** `DWT->CYCCNT` read in the RX ISR when the frame is pushed into the ring buffer (`can_frame_t.rx_cycles`).

## Results

| Test | Frames | err | drop | bad | out of order | min | avg | max |
|---|---|---|---|---|---|---|---|---|
| Baseline | 1000 | 0 | 0 | 0 | 0 | 240.732 µs | 244.898 µs | 252.613 µs |
| Stress (bursts of 8) | 10,000 | 0 | 0 | 0 | 0 | 240.732 µs | 622.827 µs | 736.654 µs |

Stress run elapsed time: 2499.954 ms.

<img src="images/step03-swv-output3.png" alt="SWV console output3, step 3" width="600">

Overload test: queued = 15 (expected 15), dropped = 9 (expected 9), oldest frames kept in order. **PASS**

<img src="images/step03-swv-output4.png" alt="SWV console output4, step 3" width="600">

## Check against theory

A standard 8-byte data frame is 108 bits (SOF to end of EOF) before bit stuffing, plus 6 to 14 stuff bits for these payloads. Exact stuffed lengths were computed offline for the payloads actually sent (CRC-15 plus stuffing over SOF..CRC):

| Quantity | Theory | Measured | Difference |
|---|---|---|---|
| Frame time, seq 0..999 (min / avg / max) | 232.0 / 235.0 / 242.0 µs (116 / 117.5 / 121 bits) | 240.7 / 244.9 / 252.6 µs | +8.7 / +9.9 / +10.6 µs |
| Frame time spread (max − min) | 10 µs (5 bits of stuffing) | 11.88 µs | about 1 bit more jitter |
| Burst latency, max | 3 frames in flight, about 3 × 245 µs = 735 µs | 736.7 µs | about 0.2 % |
| Burst latency, avg | first 3 frames of a burst wait about 1×, 2×, 3× frame time, the other 5 about 3× → about 640 µs | 622.8 µs | about 3 % lower |
| Pure bus time, 10,000 frames (incl. 3-bit intermission) | 2.384 s | elapsed 2.500 s | bus about 95 % loaded |

### Counter reconciliation

After all tests the counters read `tx_ok = 11039`, `rx_ok = 11026`, `err = 0`, `drop = 9`.

- TX: 14 (self-test) + 1000 + 10,000 + 24 + 1 periodic frame = 11,039 ✓
- RX: 10 (self-test, 4 frames rejected by the hardware filter in Phase B) + 1000 + 10,000 + 15 + 1 = 11,026 ✓
- Difference 13 = 4 hardware-filter rejects + 9 queue drops ✓
