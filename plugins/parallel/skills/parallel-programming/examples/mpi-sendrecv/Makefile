# Safe exchanges, and a shim that exposes sends which work only because of buffering.
include ../mpi-common.mk
all: $(B)/ring $(B)/ring-ssend $(B)/ring-broken

$(B)/ring: ring.c
	@mkdir -p $(B)
	$(MPICC) $(CFLAGS) $< -o $@

$(B)/ring-ssend: ring.c ssend_shim.c
	@mkdir -p $(B)
	$(MPICC) $(CFLAGS) $^ -o $@

$(B)/ring-broken: ring.c
	@mkdir -p $(B)
	$(MPICC) $(CFLAGS) -DRING_BREAK $< -o $@

test-ok:
	for how in sendrecv nonblocking; do for p in 1 2 3; do \
	  $(call expect_line,"ok: $$how$(comma) $$p ranks$(comma) 1 doubles",$(call RUN,$$p) $(B)/ring-ssend $$how 1); done; \
	  $(call expect_line,"ok: $$how$(comma) 3 ranks$(comma) 1000000 doubles",$(call RUN,3) $(B)/ring $$how 1000000); done

test-broken:
	$(call expect_fail,1,'FAIL: wrong data after sendrecv',$(call RUN,2) $(B)/ring-broken sendrecv 3)
	# One double: the bug is invisible in a normal run and certain with the shim. A receive that is
	# never posted cannot arrive late, so a short timeout is enough; 124 is the code of timeout.
	$(call expect_line,'ok: unsafe$(comma) 2 ranks$(comma) 1 doubles',$(call RUN,2) $(B)/ring unsafe 1)
	rc=0; timeout -k 5 10 $(MPIEXEC) -n 2 $(MPIEXEC_PREFLAGS) $(B)/ring-ssend unsafe 1 || rc=$$?; \
	  test $$rc -eq 124 || { echo "expected a hang, got exit $$rc" >&2; exit 1; }

test-args:
	for a in "" "sendrecv" "sendrecv 0" "sendrecv 5x" "sendrecv 99999999999" "other 5"; do \
	  $(call expect_fail,2,'^usage: ',$(call RUN,1) $(B)/ring $$a); done
