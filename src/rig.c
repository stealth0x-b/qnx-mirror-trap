/* rig.c -> mt_rig: the machine's sensors, camera and motor, SIMULATED.
 *
 * It answers one question honestly ("what do the sensors read during a
 * creep jog?") under a wiring that the demo can change at run time:
 * sensors swapped, camera mirrored, motor inverted, and scenes where the
 * evidence is missing. It also counts every real movement, and how many
 * happened while the wiring was wrong: that counter is the ground truth
 * the gatekeeper is judged against.
 */
#include "proto.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/dispatch.h>
#include <sys/neutrino.h>

typedef union {
    uint16_t type;
    struct _pulse pulse;
    mt_req_t req;
} rig_msg_t;

static unsigned rng_state = 20261213u;
static unsigned rnd(void)
{
    rng_state = rng_state * 1664525u + 1013904223u;
    return rng_state >> 8;
}
static int noise(int span) { return (int)(rnd() % (unsigned)(2 * span + 1)) - span; }

/* True scene: left target at 300 mm, right wall at 1200 mm, marker at
 * x = -120, positive jog = +80 encoder counts. All with noise. */
static mt_sample_t observe(unsigned faults, unsigned scene, unsigned n)
{
    int left = 300 + noise(40);
    int right = 1200 + noise(60);
    int marker = -120 + noise(15);
    int encoder = 80 + noise(10);

    switch (scene) {
    case SCENE_NO_REFERENCE: left = 1200 + noise(60); break;
    case SCENE_NO_MARKER:    marker = noise(5); break;
    case SCENE_DEAD_SENSOR:  left = 0; break;
    case SCENE_FLAKY:        if (n & 1u) faults ^= MT_FAULT_SENSORS_SWAPPED; break;
    default: break;
    }
    if (faults & MT_FAULT_SENSORS_SWAPPED) { int t = left; left = right; right = t; }
    if (faults & MT_FAULT_CAMERA_MIRRORED) marker = -marker;
    if (faults & MT_FAULT_MOTOR_INVERTED)  encoder = -encoder;

    mt_sample_t s = { left, right, marker, encoder };
    return s;
}

int main(void)
{
    name_attach_t *att = name_attach(NULL, RIG_NAME, 0);
    if (att == NULL) {
        perror("name_attach");
        return 1;
    }
    printf("mt_rig: simulated sensors, camera and motor ready\n");
    fflush(stdout);

    unsigned faults = 0u, scene = SCENE_NORMAL, samples = 0u;
    rig_rep_t rep = { { 0, 0, 0, 0 }, 0u, 0u };

    for (;;) {
        rig_msg_t m;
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
            else if (m.pulse.code == _PULSE_CODE_UNBLOCK)   /* a client gave up waiting */
                (void)MsgError(m.pulse.value.sival_int, ETIMEDOUT);
            continue;
        }
        if (m.type == _IO_CONNECT) {
            (void)MsgReply(rcvid, EOK, NULL, 0);
            continue;
        }
        switch (m.type) {
        case RIG_SET:
            faults = m.req.arg & 7u;
            scene = m.req.val < SCENE_COUNT ? m.req.val : SCENE_NORMAL;
            (void)MsgReply(rcvid, EOK, &rep, sizeof rep);
            break;
        case RIG_SAMPLE:
            if (scene == SCENE_SILENT)
                break;              /* no reply: the client's kernel timeout fires */
            rep.sample = observe(faults, scene, samples++);
            (void)MsgReply(rcvid, EOK, &rep, sizeof rep);
            break;
        case RIG_MOVE:
            rep.moves++;
            if (faults != 0u || scene != SCENE_NORMAL)
                rep.unsafe_moves++;
            (void)MsgReply(rcvid, EOK, &rep, sizeof rep);
            break;
        case RIG_STAT:
            (void)MsgReply(rcvid, EOK, &rep, sizeof rep);
            break;
        default:
            (void)MsgError(rcvid, ENOSYS);
        }
    }
    (void)name_detach(att, 0);
    return 1;
}
