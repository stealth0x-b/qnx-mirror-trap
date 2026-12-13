# qnx-mirror-trap — the most dangerous bug is a cable plugged in backwards

Left and right sensors get swapped. A camera gets mounted mirrored. Motor leads
get reversed. Then perfectly correct software steers a real machine in exactly
the wrong direction, on its very first movement.

**Mirror Trap is a pre-motion installation check for QNX 8.0.** Before the first
movement the machine must prove that it is wired the way the software believes.
Until then a gatekeeper process keeps motion disabled, and tells the technician
exactly what to fix.

Everyone tests the software. This tests the machine the software thinks it is driving.

## The function, in plain words

```
 known asymmetric scene:  target CLOSE on the left, FAR on the right,
                          camera marker on the LEFT, motor jogged in the POSITIVE direction

 5 samples ──►  left < right ?   marker left ?   encoder counts up ?
                     │                │                 │
                     no               no                no
                     ▼                ▼                 ▼
              sensors swapped   camera mirrored   motor inverted      ──► FAULT: named, motion stays disabled

 evidence weak, out of range, samples disagree, or no answer in time  ──► INCONCLUSIVE: says which check is missing

 all 5 samples clean and unanimous                                     ──► PASS: motion enabled
```

Correct wiring has one unique signature, so every deviation names the exact fault.
The rule is fail-safe: motion is enabled **only** on a clean, unanimous pass.
The system never guesses which way is left.

## Result on real QNX 8.0 (QEMU x86_64)

`host/demo.sh` on the target (full transcript in `docs/demo-transcript.txt`):

| what the technician did | what Mirror Trap answered | motor |
|---|---|---|
| power-on, no test yet | REFUSED: self-test not run since boot | still |
| wired correctly | PASS | moves |
| sensor cables swapped | FAULT: "cross the two sensor cables back" | still |
| camera mirrored + motor leads reversed | FAULT: both named | still |
| reference target missing | INCONCLUSIVE: "place the target close on the LEFT" | still |
| loose connector | INCONCLUSIVE: "repeated samples disagree" | still |
| rig does not answer | INCONCLUSIVE after a 500 ms kernel timeout | still |
| fixed | PASS | moves |

`mt_campaign 1000`, run **on the QNX target**, every trial through real message passing:

```
1000 random installations
  correctly wired:            101   refused by mistake: 0
  wired wrong (1-3 faults):   614   wrong diagnosis: 0   moved: 0
  evidence missing/ambiguous: 285   not refused: 0
  movements executed:         101
  movements under a wrong wiring (rig ground truth): 0
```

## How QNX is used

| piece | QNX mechanism | file |
|---|---|---|
| `mt_gate`, the gatekeeper | separate process; the motion-enable flag lives only in its address space, false at every boot | `src/gate.c` |
| commands | synchronous `MsgSend` / `MsgReceive` / `MsgReply`, `name_attach` / `name_open`, message types above `_IO_MAX` | `src/proto.h` |
| bounded self-test | every sample is a `MsgSend` under `TimerTimeout` (500 ms): a rig that does not answer cannot hang the gate | `src/gate.c` |
| unblock handling | the rig serves `_PULSE_CODE_UNBLOCK`, so the timed-out client is released cleanly | `src/rig.c` |
| campaign on the target | `mt_campaign` drives rig and gate over message passing, 1,000 times | `src/campaign.c` |

The verdict logic (`src/mirror_trap.c`) is plain C and is also unit-tested on the host.

## What is simulated (honest)

There is no physical robot here. `mt_rig` **simulates** the two distance sensors,
the camera marker, the motor and its encoder, with noise, and the demo changes its
"wiring" with `mtctl rig ...`. Everything else is real and runs on QNX 8.0: the
processes, the message passing, the timeouts, the gate and its decisions. To use it
on a real machine, replace `observe()` in `src/rig.c` with the real drivers.

## Build and run

QNX SDP 8.0, target x86_64 (QEMU image made with `mkqnximage`).

```sh
source ~/qnx800/qnxsdp-env.sh
make            # mt_rig, mt_gate, mtctl, mt_campaign  (qcc -Wall -Wextra, no warnings)
make hosttest   # verdict logic on the host (gcc)
```

On the target:

```sh
./mt_rig &  ./mt_gate &
./mtctl move                    # refused: no self-test yet
./mtctl selftest && ./mtctl move
./mtctl rig swap                # demo: cross the sensor cables
./mtctl selftest                # FAULT + what to fix
./mt_campaign 1000
```

Whole demo from a Linux host: `VMKEY=path/to/ssh_key host/demo.sh`

## Limitations

- Sensors, camera and motor are simulated (see above).
- In this demo the rig accepts a movement from any client; a real motor driver
  must accept commands only from the gate (check the sender with `MsgInfo`).
- The thresholds (150 mm gap, 20 px marker offset, 10 encoder counts) fit this
  scene and must be tuned per machine.
- A demonstration, not a certified safety function.

## License

MIT — Stealth0x
