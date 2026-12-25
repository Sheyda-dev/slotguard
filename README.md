# SlotGuard
Fault containment and message scheduling for a small CAN control network, in C99.

## Problem
On CAN, the lowest ID always wins arbitration. One faulty node that floods a high-priority ID
can silence every other node, including the ones closing a motor control loop.

## What it does
- Four nodes (controller, speed sensor, motor actuator, telemetry) close a PI speed loop over CAN.
- Periodic unsynchronised ("event") or slot-based, synchronised ("time") transmission.
- Bus guardian that blocks foreign or over-rate transmissions.
- End-to-end CRC-8 and alive counter, timeout supervision, safe stop and recovery.
- Response-time analysis, checked against the simulation.

## Verification status
| Part | Status |
|---|---|
| Firmware logic (`src/`), virtual bus, tests | Built and run with GCC 13 on Ubuntu 24.04, `-Werror`, ASan/UBSan |
| ARM `main.c` logic | Run on a PC with registers stubbed |
| Cortex-M3 cross-build and QEMU run | Cortex-M3 cross-build and QEMU run | Built and run on Ubuntu, QEMU 10.2.1, mps2-an385 | CI does both on first push |
 ARM demo size: 3172 B text, 4 B data, 748 B bss (four nodes; excludes guardian, analysis and stack usage).
 
## Architecture
```mermaid
flowchart LR
  APP[node.c: control and supervision] --> E2E[e2e.c] --> HAL[node_hal_t]
  HAL --> G[guardian.c] --> BUS((CAN bus))
  HAL -.-> PLANT[sensor / motor]
  MATRIX[matrix.c] --> APP & G & RTA[rta.c]
```
```mermaid
stateDiagram-v2
  [*] --> SAFE
  SAFE --> RUN: 3 valid frames
  RUN --> SAFE: 30 ms timeout or controller degraded
```

## Stack
C99, GNU Make, Python + matplotlib (chart only), GitHub Actions, QEMU mps2-an385 (ARM target).

## Setup on Windows 11
In PowerShell as administrator, then restart if asked:
```powershell
wsl --install -d Ubuntu-24.04
```
In the Ubuntu terminal, from the project folder:
```bash
sudo apt update
sudo apt install -y build-essential python3-matplotlib gdb
make all
make test
make sanitize
make results
python3 tools/plot.py
```
ARM target:
```bash
sudo apt install -y gcc-arm-none-eabi libnewlib-arm-none-eabi qemu-system-arm
make qemu      # exit QEMU with Ctrl-A then X
```
Debugging: `gdb ./build/tests`, then `break node_on_rx`, `run`, `bt`.

## Results (simulated, 500 kbit/s, 2 s runs, fault from 0.5 to 1.0 s)
Command frame (0x120), guardian on:

| | event | time |
|---|---|---|
| Nominal worst latency after queueing | 940 us | 246 us |
| Nominal worst command age | 16.4 ms | 10.7 ms |
| Nominal mean speed error | 1.91 rpm | 1.92 rpm |
| Worst latency with 20 % frame errors | 1062 us | 788 us |
| Worst command age with 20 % frame errors | 16.4 ms | 21.3 ms |

- A babbling node caused 473/474 deadline misses (event/time) without the guardian and 0 with it.
  **Time slots alone did not contain it.**
- Lower latency did not improve speed control for this slow (80 ms) motor.
- Under noise, time-triggered had a worse command age despite lower bus latency.
- Every observed latency stayed within the analytic bound (`docs/results.csv`).

![comparison](docs/comparison.png)

## Testing
189 checks: CRC known-answer, every single-bit flip, guardian rules, fault scenarios,
20 noise seeds, determinism, analysis bound. All source lines in `src/` were executed.

## Limitations
- The CAN model has simplified error frames and no error counters or bus-off.
- "Event" mode means periodic without offsets; it is not a data-driven sensor-to-command chain,
  which would likely have a lower command age.
- Clock drift (up to 5000 ppm) is deliberately far above real crystals.
- The guardian is assumed independent of the faulty software; here it shares one process.
- SYNC has a single master and SYNC loss is only reported, not acted upon.
- CRC gives no protection against deliberate attackers.
- One plant model; no execution-time or CPU-load measurement.

## Future work
bxCAN driver for STM32, data-driven baseline, TEC/REC and bus-off recovery, real-board measurements.

License: MIT
