# Engineering guide

## One cycle
The controller sends SYNC at 0 us. The sensor sends wheel speed at 500 us. The controller computes
a PI output and sends CMD at 1000 us. The actuator applies it. All of this repeats every 10 ms.

## Modules
| File | Purpose |
|---|---|
| `matrix.c` | One table of IDs, owners, periods, slots |
| `can.c` | Exact frame length (CRC-15 and bit stuffing) and worst case |
| `node.c` | Scheduling, PI control, state machine, sync |
| `e2e.c` | CRC-8 and alive counter |
| `guardian.c` | Transmit filter |
| `rta.c` | Worst-case response time |
| `sim/sim.c` | Clocks, arbitration, faults, motor, metrics |

## Why this design
- **HAL of function pointers:** `node.c` never touches hardware, so the same code runs on PC and ARM.
- **No heap:** all state is in `node_t`, so memory use is fixed at build time.
- **Polled scheduler:** `node_tick` is easy to test. Interrupts only need to keep time and move frames.
- **No RTOS:** each node has a few short periodic jobs. An RTOS would add concepts without solving a problem here.

## Timing
At 500 kbit/s one bit is 2 us. A worst-case 8-byte frame is 135 bits (270 us), so 500 us slots leave room.
CAN cannot preempt a frame on the wire: a high-priority frame can wait for one lower-priority frame
(blocking) plus all higher-priority ones (interference). `rta.c` adds these until the value stops changing.

## Clocks
Each node's clock drifts. In time mode, a receiver compares the SYNC arrival with where slot 0 should be
and corrects its offset. The 220 us constant is the assumed frame delay, so alignment is approximate.
On hardware, timestamp the start of frame instead.

## Faults
| Fault | Detected by | Reaction |
|---|---|---|
| Babbling node | Guardian ID and rate rules | Frame blocked |
| Dead sensor | Controller timeout | CMD says SAFE, actuator stops |
| Wire bit errors | CAN CRC (modelled) | Retransmission |
| Buffer corruption | E2E CRC | Frame dropped; timeout if it persists |
| Replayed frame | Alive counter | Dropped |

The bug worth remembering: at first a dead sensor gave zero duty while the actuator still reported RUN,
because CMD frames were valid. Valid communication does not mean healthy data. CMD now carries the
controller state.

## Interview study list
1. Why arbitration lets one node starve others, and why a schedule does not fix it.
2. The response-time equation, especially blocking.
3. Why CAN's CRC is not enough, and what E2E adds.
4. Latency versus data age, using the noise result.
5. The safety bug above.

## Exercises
Change a slot so two frames collide and predict the latency before running. Add a stuck-sensor detector
with a test. Add a data-driven event mode and compare command age.

## Extending for STM32
Implement `send` with bxCAN mailboxes, call `node_on_rx` from a queue filled by the RX interrupt, and
call `node_tick` from the main loop using a free-running microsecond timer (extend it to 64 bit).
Run the guardian outside the application MCU, or state that it is not independent.
