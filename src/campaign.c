/* campaign.c -> mt_campaign N: N random installations ON THE TARGET.
 *
 * Each trial picks a random wiring (any mix of the 3 faults) and a random
 * scene, runs the real self-test through the gatekeeper over QNX message
 * passing, then asks for a movement. The rig's own counter of movements
 * made under a wrong wiring is the ground truth.
 */
#include "proto.h"

#include <stdio.h>
#include <stdlib.h>
#include <sys/dispatch.h>
#include <sys/neutrino.h>

static unsigned rng_state = 15122026u;
static unsigned rnd(void)
{
    rng_state = rng_state * 1664525u + 1013904223u;
    return rng_state >> 8;
}

int main(int argc, char **argv)
{
    int n = argc > 1 ? atoi(argv[1]) : 1000;
    int gate = name_open(GATE_NAME, 0), rig = name_open(RIG_NAME, 0);
    if (gate < 0 || rig < 0 || n <= 0) {
        fprintf(stderr, "mt_campaign: gate/rig not running, or bad N\n");
        return 1;
    }
    int clean = 0, faulty = 0, ambiguous = 0;
    int clean_refused = 0, wrong_diagnosis = 0, moved_on_fault = 0;
    int ambiguous_not_refused = 0, errors = 0;
    rig_rep_t rr;
    gate_rep_t gr;

    if (MsgSend(rig, &(mt_req_t){ RIG_STAT, 0, 0 }, sizeof(mt_req_t), &rr, sizeof rr) < 0)
        errors++;
    unsigned unsafe_before = rr.unsafe_moves, moves_before = rr.moves;

    for (int t = 0; t < n; t++) {
        unsigned faults = rnd() % 8u;
        unsigned scene = (rnd() % 10u) < 7u ? SCENE_NORMAL : 1u + rnd() % (SCENE_COUNT - 1u);
        mt_req_t set = { RIG_SET, (uint16_t)faults, scene };
        mt_req_t test = { G_SELFTEST, 0, 0 }, move = { G_MOVE, 0, 0 };
        gate_rep_t mv;
        if (MsgSend(rig, &set, sizeof set, &rr, sizeof rr) < 0 ||
            MsgSend(gate, &test, sizeof test, &gr, sizeof gr) < 0 ||
            MsgSend(gate, &move, sizeof move, &mv, sizeof mv) < 0) {
            errors++;
            continue;
        }
        if (scene != SCENE_NORMAL) {
            ambiguous++;
            if (gr.verdict != MT_INCONCLUSIVE || gr.enabled || mv.moved)
                ambiguous_not_refused++;
        } else if (faults == 0u) {
            clean++;
            if (gr.verdict != MT_PASS || !mv.moved)
                clean_refused++;
        } else {
            faulty++;
            if (gr.verdict != MT_FAULT || gr.faults != faults)
                wrong_diagnosis++;
            if (mv.moved)
                moved_on_fault++;
        }
    }
    if (MsgSend(rig, &(mt_req_t){ RIG_STAT, 0, 0 }, sizeof(mt_req_t), &rr, sizeof rr) < 0)
        errors++;
    (void)MsgSend(rig, &(mt_req_t){ RIG_SET, 0, SCENE_NORMAL }, sizeof(mt_req_t), &rr, sizeof rr);

    printf("Mirror Trap campaign on the target: %d random installations\n", n);
    printf("  correctly wired:            %d   refused by mistake: %d\n", clean, clean_refused);
    printf("  wired wrong (1-3 faults):   %d   wrong diagnosis: %d   moved: %d\n",
           faulty, wrong_diagnosis, moved_on_fault);
    printf("  evidence missing/ambiguous: %d   not refused: %d\n", ambiguous, ambiguous_not_refused);
    printf("  movements executed:         %u\n", rr.moves - moves_before);
    printf("  movements under a wrong wiring (rig ground truth): %u\n", rr.unsafe_moves - unsafe_before);
    int ok = errors == 0 && clean_refused == 0 && wrong_diagnosis == 0 && moved_on_fault == 0 &&
             ambiguous_not_refused == 0 && rr.unsafe_moves == unsafe_before &&
             rr.moves - moves_before == (unsigned)clean;
    printf("%s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
