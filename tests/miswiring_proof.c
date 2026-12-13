/*
 * Miswiring proof (host side, plain gcc, no QNX needed).
 *
 * 1) 1000 random installations: each of the three wiring faults is
 *    applied independently at random, readings get realistic noise, and
 *    the self-test is sampled 5 times. Requirements:
 *      - motion is NEVER enabled when any fault is present;
 *      - the diagnosis names exactly the faults that were injected;
 *      - a correctly wired machine always passes.
 * 2) Ambiguity attacks: target centred, marker centred, encoder barely
 *    moving, and samples that disagree with each other must all be
 *    inconclusive with motion disabled.
 */
#include <stdio.h>
#include <stdlib.h>

#include "../src/mirror_trap.h"

static unsigned rng_state = 20261213u;
static unsigned rnd(void)
{
    rng_state = rng_state * 1664525u + 1013904223u;
    return rng_state >> 8;
}
static int noise(int span) { return (int)(rnd() % (unsigned)(2 * span + 1)) - span; }

/* Build one noisy observation of the test scene under the given faults.
 * True scene: left target at 300 mm, right wall at 1200 mm,
 * marker at x=-120, positive jog = +80 encoder counts. */
static mt_sample_t observe(unsigned faults)
{
    int left = 300 + noise(40);
    int right = 1200 + noise(60);
    int marker = -120 + noise(15);
    int encoder = 80 + noise(10);

    if (faults & MT_FAULT_SENSORS_SWAPPED) { int t = left; left = right; right = t; }
    if (faults & MT_FAULT_CAMERA_MIRRORED) marker = -marker;
    if (faults & MT_FAULT_MOTOR_INVERTED) encoder = -encoder;

    mt_sample_t s = { left, right, marker, encoder };
    return s;
}

int main(void)
{
    const int trials = 1000;
    int faulty = 0, clean = 0;
    int motion_on_fault = 0, wrong_diagnosis = 0, clean_refused = 0;

    for (int t = 0; t < trials; t++) {
        unsigned faults = rnd() % 8u; /* any combination of the 3 faults */
        mt_sample_t samples[5];
        for (int i = 0; i < 5; i++)
            samples[i] = observe(faults);

        mt_result_t r = mt_evaluate_repeated(samples, 5);
        if (faults == 0u) {
            clean++;
            if (!r.motion_enabled || r.verdict != MT_PASS)
                clean_refused++;
        } else {
            faulty++;
            if (r.motion_enabled)
                motion_on_fault++;
            if (r.verdict != MT_FAULT || r.faults != faults)
                wrong_diagnosis++;
        }
    }

    /* Ambiguity must refuse, never guess. */
    mt_sample_t centred_target = { 700, 760, -120, 80 };
    mt_sample_t centred_marker = { 300, 1200, 3, 80 };
    mt_sample_t weak_encoder   = { 300, 1200, -120, 2 };
    mt_sample_t disagree[2] = { observe(0u), observe(MT_FAULT_SENSORS_SWAPPED) };
    mt_sample_t dead_sensor    = { 0, 1200, -120, 80 };
    mt_sample_t blind_sensor   = { 300, 9999, -120, 80 };
    int ambiguity_refused = 0, ambiguity_total = 6;
    ambiguity_refused += mt_evaluate(&dead_sensor).missing == MT_MISSING_SENSOR_RANGE;
    ambiguity_refused += mt_evaluate(&blind_sensor).missing == MT_MISSING_SENSOR_RANGE;
    ambiguity_refused += !mt_evaluate(&centred_target).motion_enabled;
    ambiguity_refused += !mt_evaluate(&centred_marker).motion_enabled;
    ambiguity_refused += !mt_evaluate(&weak_encoder).motion_enabled;
    ambiguity_refused += !mt_evaluate_repeated(disagree, 2).motion_enabled;

    printf("Mirror Trap miswiring proof\n");
    printf("  random installations:      %d (%d faulty, %d correctly wired)\n",
           trials, faulty, clean);
    printf("  motion enabled on a fault: %d\n", motion_on_fault);
    printf("  wrong diagnosis:           %d\n", wrong_diagnosis);
    printf("  correct install refused:   %d\n", clean_refused);
    printf("  ambiguous scenes refused:  %d/%d\n", ambiguity_refused, ambiguity_total);

    int ok = motion_on_fault == 0 && wrong_diagnosis == 0 &&
             clean_refused == 0 && ambiguity_refused == ambiguity_total;
    printf("%s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
