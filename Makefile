QCC    = qcc -Vgcc_ntox86_64
CFLAGS = -Wall -Wextra -O2 -std=gnu11 -Isrc
LIB    = src/mirror_trap.c
HDR    = src/mirror_trap.h src/proto.h

all: mt_rig mt_gate mtctl mt_campaign

mt_rig: src/rig.c $(HDR)
	$(QCC) $(CFLAGS) -o $@ src/rig.c
mt_gate: src/gate.c $(LIB) $(HDR)
	$(QCC) $(CFLAGS) -o $@ src/gate.c $(LIB)
mtctl: src/mtctl.c $(LIB) $(HDR)
	$(QCC) $(CFLAGS) -o $@ src/mtctl.c $(LIB)
mt_campaign: src/campaign.c $(HDR)
	$(QCC) $(CFLAGS) -o $@ src/campaign.c

hosttest: tests/miswiring_proof.c $(LIB) src/mirror_trap.h
	gcc -Wall -Wextra -Werror -O2 -std=c11 -o tests/miswiring_proof tests/miswiring_proof.c $(LIB)
	./tests/miswiring_proof

clean:
	rm -f mt_rig mt_gate mtctl mt_campaign tests/miswiring_proof

.PHONY: all hosttest clean
