#include "mirror_trap.h"

#include <stdlib.h>

static bool in_range(int mm)
{
    return mm >= MT_SENSOR_MIN_MM && mm <= MT_SENSOR_MAX_MM;
}

mt_result_t mt_evaluate(const mt_sample_t *s)
{
    mt_result_t r = { MT_INCONCLUSIVE, 0u, 0u, false };

    if (s == NULL) {
        r.missing = MT_MISSING_REPLY;
        return r;
    }

    /* Weak evidence is not evidence: refuse rather than guess. */
    if (!in_range(s->left_mm) || !in_range(s->right_mm))
        r.missing |= MT_MISSING_SENSOR_RANGE;
    else if (abs(s->left_mm - s->right_mm) < MT_MIN_SENSOR_GAP_MM)
        r.missing |= MT_MISSING_REFERENCE;
    if (abs(s->marker_x) < MT_MIN_MARKER_OFFSET)
        r.missing |= MT_MISSING_MARKER;
    if (abs(s->encoder_delta) < MT_MIN_ENCODER_COUNTS)
        r.missing |= MT_MISSING_ENCODER;
    if (r.missing != 0u)
        return r;

    if (s->left_mm > s->right_mm)   /* target should be close on the left */
        r.faults |= MT_FAULT_SENSORS_SWAPPED;
    if (s->marker_x > 0)            /* marker should sit left of centre   */
        r.faults |= MT_FAULT_CAMERA_MIRRORED;
    if (s->encoder_delta < 0)       /* positive jog should count up       */
        r.faults |= MT_FAULT_MOTOR_INVERTED;

    if (r.faults == 0u) {
        r.verdict = MT_PASS;
        r.motion_enabled = true;
    } else {
        r.verdict = MT_FAULT;
    }
    return r;
}

mt_result_t mt_evaluate_repeated(const mt_sample_t *samples, int count)
{
    mt_result_t bad = { MT_INCONCLUSIVE, 0u, 0u, false };

    if (samples == NULL || count <= 0) {
        bad.missing = MT_MISSING_REPLY;
        return bad;
    }

    mt_result_t first = mt_evaluate(&samples[0]);
    bad.missing = first.missing;
    bool disagree = false;
    for (int i = 1; i < count; i++) {
        mt_result_t r = mt_evaluate(&samples[i]);
        bad.missing |= r.missing;
        if (r.verdict != first.verdict || r.faults != first.faults)
            disagree = true;        /* samples disagree: trust none of them */
    }
    if (disagree)
        bad.missing |= MT_MISSING_AGREEMENT;
    return bad.missing != 0u ? bad : first;
}

const char *mt_fault_instruction(unsigned fault_bit)
{
    switch (fault_bit) {
    case MT_FAULT_SENSORS_SWAPPED:
        return "Left and right distance sensors are swapped: cross the two sensor cables back.";
    case MT_FAULT_CAMERA_MIRRORED:
        return "Camera image is mirrored: remount or un-flip the camera.";
    case MT_FAULT_MOTOR_INVERTED:
        return "Motor polarity is inverted: swap the motor leads (or encoder A/B).";
    default:
        return "Unknown installation fault.";
    }
}

const char *mt_missing_instruction(unsigned missing_bit)
{
    switch (missing_bit) {
    case MT_MISSING_SENSOR_RANGE:
        return "A distance sensor reads out of range: check its cable and power.";
    case MT_MISSING_REFERENCE:
        return "No clear reference: place the target close on the LEFT, leave the RIGHT side free.";
    case MT_MISSING_MARKER:
        return "Camera marker not found off-centre: put the marker on the LEFT of the frame.";
    case MT_MISSING_ENCODER:
        return "Encoder barely moved during the jog: check the encoder cable and the motor coupling.";
    case MT_MISSING_AGREEMENT:
        return "Repeated samples disagree: look for a loose connector, then run the self-test again.";
    case MT_MISSING_REPLY:
        return "The sensor rig did not answer in time: check that it is powered and connected.";
    case MT_MISSING_SELFTEST:
        return "The self-test has not been run since boot: run it before the first movement.";
    default:
        return "Unknown missing check.";
    }
}
