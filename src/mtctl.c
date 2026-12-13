/* mtctl.c - technician CLI.
 *   mtctl selftest | move | status
 *   mtctl rig <ok|swap|mirror|invert,...> [normal|noref|nomarker|dead|flaky|silent]
 * "rig" changes the SIMULATED wiring (demo only). Exit: 0 ok, 2 refused, 1 error.
 */
#include "proto.h"

#include <stdio.h>
#include <string.h>
#include <sys/dispatch.h>
#include <sys/neutrino.h>

static int usage(void)
{
    fprintf(stderr, "usage: mtctl selftest | move | status | rig <ok|swap|mirror|invert,...> [scene]\n");
    return 1;
}

static void explain(const gate_rep_t *r)
{
    if (r->verdict == MT_FAULT) {
        for (unsigned b = 1u; b <= MT_FAULT_MOTOR_INVERTED; b <<= 1)
            if (r->faults & b)
                printf("  FIX: %s\n", mt_fault_instruction(b));
    } else if (r->verdict == MT_INCONCLUSIVE) {
        for (unsigned b = 1u; b <= MT_MISSING_SELFTEST; b <<= 1)
            if (r->missing & b)
                printf("  MISSING: %s\n", mt_missing_instruction(b));
    }
}

static int rig_set(const char *wiring, const char *scene_name)
{
    static const char *scenes[SCENE_COUNT] = { "normal", "noref", "nomarker", "dead", "flaky", "silent" };
    mt_req_t q = { RIG_SET, 0, SCENE_NORMAL };
    if (strstr(wiring, "swap"))   q.arg |= MT_FAULT_SENSORS_SWAPPED;
    if (strstr(wiring, "mirror")) q.arg |= MT_FAULT_CAMERA_MIRRORED;
    if (strstr(wiring, "invert")) q.arg |= MT_FAULT_MOTOR_INVERTED;
    if (q.arg == 0 && strcmp(wiring, "ok") != 0)
        return usage();
    if (scene_name != NULL) {
        unsigned i = 0;
        while (i < SCENE_COUNT && strcmp(scene_name, scenes[i]) != 0)
            i++;
        if (i == SCENE_COUNT)
            return usage();
        q.val = i;
    }
    int coid = name_open(RIG_NAME, 0);
    if (coid < 0) {
        perror("name_open " RIG_NAME);
        return 1;
    }
    rig_rep_t rep;
    int rc = MsgSend(coid, &q, sizeof q, &rep, sizeof rep) < 0 ? 1 : 0;
    (void)name_close(coid);
    if (rc == 0)
        printf("simulated wiring: %s, scene: %s\n", wiring, scenes[q.val]);
    return rc;
}

int main(int argc, char **argv)
{
    if (argc >= 3 && argc <= 4 && strcmp(argv[1], "rig") == 0)
        return rig_set(argv[2], argc == 4 ? argv[3] : NULL);
    if (argc != 2)
        return usage();

    mt_req_t q = { 0, 0, 0 };
    if (strcmp(argv[1], "selftest") == 0)    q.type = G_SELFTEST;
    else if (strcmp(argv[1], "move") == 0)   q.type = G_MOVE;
    else if (strcmp(argv[1], "status") == 0) q.type = G_STATUS;
    else return usage();

    int coid = name_open(GATE_NAME, 0);
    if (coid < 0) {
        perror("name_open " GATE_NAME);
        return 1;
    }
    gate_rep_t r;
    memset(&r, 0, sizeof r);
    if (MsgSend(coid, &q, sizeof q, &r, sizeof r) < 0) {
        perror("MsgSend");
        (void)name_close(coid);
        return 1;
    }
    (void)name_close(coid);

    if (q.type == G_MOVE) {
        if (r.moved) {
            puts("MOVED");
            return 0;
        }
        puts("REFUSED: motion is disabled");
        explain(&r);
        return 2;
    }
    if (r.verdict == MT_PASS)
        puts("PASS: the installation matches the expected signature. Motion ENABLED.");
    else if (r.verdict == MT_FAULT)
        puts("FAULT: the machine is wired wrong. Motion stays DISABLED.");
    else
        puts("INCONCLUSIVE: not enough evidence. Motion stays DISABLED.");
    explain(&r);
    return r.verdict == MT_PASS ? 0 : 2;
}
