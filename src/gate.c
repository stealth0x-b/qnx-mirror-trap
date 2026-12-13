/* gate.c -> mt_gate: the gatekeeper. It alone owns the motion-enable flag.
 *
 * The flag is false at every boot. It becomes true only when a self-test
 * (5 samples from the rig, each bounded by a kernel timeout) is a clean,
 * unanimous PASS. Every movement command goes through here: while the
 * flag is false the motor is never driven, and the reply names the fault
 * to fix or the check that is still missing.
 */
#include "proto.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/dispatch.h>
#include <sys/neutrino.h>
#include <time.h>
#include <unistd.h>

#define SAMPLES 5

typedef union {
    uint16_t type;
    struct _pulse pulse;
    mt_req_t req;
} gate_msg_t;

static int rig = -1;
static mt_result_t last = { MT_INCONCLUSIVE, 0u, MT_MISSING_SELFTEST, false };

/* Synchronous call to the rig, bounded by a 500 ms kernel timeout. */
static int rig_call(uint16_t type, rig_rep_t *rep)
{
    mt_req_t q = { type, 0, 0 };
    uint64_t ns = 500000000ull;
    if (TimerTimeout(CLOCK_MONOTONIC, _NTO_TIMEOUT_SEND | _NTO_TIMEOUT_REPLY, NULL, &ns, NULL) < 0)
        return -1;
    return MsgSend(rig, &q, sizeof q, rep, sizeof *rep) < 0 ? -1 : 0;
}

static void selftest(void)
{
    mt_sample_t s[SAMPLES];
    mt_result_t r = { MT_INCONCLUSIVE, 0u, MT_MISSING_REPLY, false };
    int got = 0;
    for (; got < SAMPLES; got++) {
        rig_rep_t rep;
        if (rig_call(RIG_SAMPLE, &rep) < 0)
            break;                          /* no answer: refuse, do not guess */
        s[got] = rep.sample;
    }
    if (got == SAMPLES)
        r = mt_evaluate_repeated(s, SAMPLES);
    last = r;                               /* any result but PASS clears the flag */
    printf("mt_gate: self-test %s faults=0x%x missing=0x%x -> motion %s\n",
           r.verdict == MT_PASS ? "PASS" : r.verdict == MT_FAULT ? "FAULT" : "INCONCLUSIVE",
           r.faults, r.missing, r.motion_enabled ? "ENABLED" : "DISABLED");
    fflush(stdout);
}

int main(void)
{
    for (int i = 0; i < 50 && (rig = name_open(RIG_NAME, 0)) < 0; i++)
        (void)usleep(100000);
    if (rig < 0) {
        perror("name_open " RIG_NAME);
        return 1;
    }
    name_attach_t *att = name_attach(NULL, GATE_NAME, 0);
    if (att == NULL) {
        perror("name_attach");
        return 1;
    }
    printf("mt_gate: boot, motion DISABLED until a clean self-test\n");
    fflush(stdout);

    for (;;) {
        gate_msg_t m;
        int rcvid = MsgReceive(att->chid, &m, sizeof m, NULL);
        if (rcvid == -1) {
            if (errno == EINTR)
                continue;
            perror("MsgReceive");
            break;
        }
        if (rcvid == 0) {
            if (m.pulse.code == _PULSE_CODE_DISCONNECT)
                (void)ConnectDetach(m.pulse.scoid);
            continue;
        }
        if (m.type == _IO_CONNECT) {
            (void)MsgReply(rcvid, EOK, NULL, 0);
            continue;
        }
        gate_rep_t rep;
        memset(&rep, 0, sizeof rep);
        switch (m.type) {
        case G_SELFTEST:
            selftest();
            break;
        case G_MOVE:
            if (last.motion_enabled) {
                rig_rep_t rr;
                if (rig_call(RIG_MOVE, &rr) == 0)
                    rep.moved = 1;
            }
            break;
        case G_STATUS:
            break;
        default:
            (void)MsgError(rcvid, ENOSYS);
            continue;
        }
        rep.verdict = (int32_t)last.verdict;
        rep.faults = last.faults;
        rep.missing = last.missing;
        rep.enabled = last.motion_enabled ? 1u : 0u;
        (void)MsgReply(rcvid, EOK, &rep, sizeof rep);
    }
    return 1;
}
