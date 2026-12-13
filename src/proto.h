/* proto.h - QNX message-passing protocol of Mirror Trap. */
#ifndef MT_PROTO_H
#define MT_PROTO_H

#include <stdint.h>
#include <sys/iomsg.h>

#include "mirror_trap.h"

#define GATE_NAME "mirror_trap_gate"   /* mt_gate: owns the motion-enable flag  */
#define RIG_NAME  "mirror_trap_rig"    /* mt_rig: sensors, camera, motor (simulated) */

enum {                                  /* above _IO_MAX: never clashes with I/O messages */
    G_SELFTEST = _IO_MAX + 1,
    G_MOVE,
    G_STATUS,
    RIG_SAMPLE,                         /* jog the motor at creep speed, read everything */
    RIG_MOVE,                           /* a real movement                               */
    RIG_SET,                            /* demo only: change the simulated wiring        */
    RIG_STAT
};

/* Simulated scenes (what is physically in front of the machine). */
enum {
    SCENE_NORMAL = 0,       /* target close on the left, marker on the left   */
    SCENE_NO_REFERENCE,     /* target missing: both sensors see the far wall  */
    SCENE_NO_MARKER,        /* camera marker missing or centred               */
    SCENE_DEAD_SENSOR,      /* left sensor reads 0                            */
    SCENE_FLAKY,            /* a loose connector: readings flip between samples */
    SCENE_SILENT,           /* the rig does not answer                        */
    SCENE_COUNT
};

typedef struct {
    uint16_t type;          /* first field = message type, like every QNX message */
    uint16_t arg;           /* RIG_SET: MT_FAULT_* mask                           */
    uint32_t val;           /* RIG_SET: SCENE_*                                   */
} mt_req_t;

typedef struct {
    int32_t  verdict;       /* mt_verdict_t of the last self-test */
    uint32_t faults;
    uint32_t missing;
    uint32_t enabled;       /* the motion-enable flag             */
    uint32_t moved;         /* G_MOVE: 1 if the motor was driven  */
} gate_rep_t;

typedef struct {
    mt_sample_t sample;
    uint32_t moves;         /* real movements executed                         */
    uint32_t unsafe_moves;  /* movements executed while the wiring was wrong   */
} rig_rep_t;

#endif
