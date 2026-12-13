/*
 * Mirror Trap - refuse to move when the machine is wired up backwards.
 *
 * Before motion is enabled, the system runs an asymmetric self-test:
 * a target is placed close on the LEFT and far on the RIGHT, a camera
 * marker sits on the LEFT of the frame, and the motor is jogged in the
 * positive direction at creep speed.
 *
 * Correct wiring has one unique signature. Any deviation names the exact
 * installation fault. Fail-safe rule: motion is enabled ONLY on a clean,
 * unambiguous pass. A fault, a missing reference, an out-of-range sensor,
 * or samples that disagree all keep motion disabled, and the result says
 * which check is missing.
 */
#ifndef MIRROR_TRAP_H
#define MIRROR_TRAP_H

#include <stdbool.h>

typedef struct {
    int left_mm;       /* left distance sensor reading, mm            */
    int right_mm;      /* right distance sensor reading, mm           */
    int marker_x;      /* camera marker position: <0 left, >0 right   */
    int encoder_delta; /* encoder counts during the positive jog      */
} mt_sample_t;

/* Named installation faults. */
enum {
    MT_FAULT_SENSORS_SWAPPED = 1u << 0,
    MT_FAULT_CAMERA_MIRRORED = 1u << 1,
    MT_FAULT_MOTOR_INVERTED  = 1u << 2
};

/* Why a test is inconclusive: the check that is still missing. */
enum {
    MT_MISSING_SENSOR_RANGE = 1u << 0, /* a distance sensor reads out of range */
    MT_MISSING_REFERENCE    = 1u << 1, /* no clear near-left / far-right target */
    MT_MISSING_MARKER       = 1u << 2, /* camera marker not clearly off-centre  */
    MT_MISSING_ENCODER      = 1u << 3, /* encoder barely moved during the jog   */
    MT_MISSING_AGREEMENT    = 1u << 4, /* repeated samples disagree             */
    MT_MISSING_REPLY        = 1u << 5, /* the sensor rig did not answer in time */
    MT_MISSING_SELFTEST     = 1u << 6  /* self-test not run since boot          */
};

typedef enum {
    MT_PASS = 0,        /* signature clean: motion may be enabled   */
    MT_FAULT,           /* named installation fault(s): stay still  */
    MT_INCONCLUSIVE     /* evidence missing or ambiguous: stay still */
} mt_verdict_t;

typedef struct {
    mt_verdict_t verdict;
    unsigned faults;    /* MT_FAULT_* bitmask, valid when MT_FAULT           */
    unsigned missing;   /* MT_MISSING_* bitmask, valid when MT_INCONCLUSIVE  */
    bool motion_enabled;
} mt_result_t;

#define MT_SENSOR_MIN_MM       50   /* below this a sensor is dead or shorted */
#define MT_SENSOR_MAX_MM     4000   /* above this a sensor is open or blind   */
#define MT_MIN_SENSOR_GAP_MM  150
#define MT_MIN_MARKER_OFFSET   20
#define MT_MIN_ENCODER_COUNTS  10

mt_result_t mt_evaluate(const mt_sample_t *sample);
mt_result_t mt_evaluate_repeated(const mt_sample_t *samples, int count);
const char *mt_fault_instruction(unsigned fault_bit);
const char *mt_missing_instruction(unsigned missing_bit);

#endif
