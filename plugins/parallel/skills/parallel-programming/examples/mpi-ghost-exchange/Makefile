# Ghost cells in 2D and 3D: every ghost cell is checked against its global index.
include ../mpi-common.mk
SAN = -O1 -fno-omit-frame-pointer -fsanitize=undefined -fno-sanitize-recover=all
all: $(addprefix $(B)/ghost,-san -broken -nophases)

# The shim reverses the ranks in the Cartesian communicator.
$(B)/ghost-san: ghost.c reorder_shim.c
	@mkdir -p $(B)
	$(MPICC) $(CFLAGS) $(SAN) $^ -o $@

$(B)/ghost-broken: ghost.c
	@mkdir -p $(B)
	$(MPICC) $(CFLAGS) -DGHOST_BREAK $< -o $@

$(B)/ghost-nophases: ghost.c
	@mkdir -p $(B)
	$(MPICC) $(CFLAGS) -DGHOST_NO_PHASES $< -o $@

# "ranks arguments": all sizes differ, so that swapped dimensions cannot cancel out.
CASES = "1 2 1 5 7" "2 2 1 6 9" "4 1 0 5 7" "6 2 0 11 13" "6 2 1 11 13" "8 1 0 5 6 7" "8 2 1 6 7 9" "3 3 0 9 4 5"
test-ok:
	for c in $(CASES); do set -- $$c; p=$$1; shift; \
	  out="$$($(call RUN,$$p) $(B)/ghost-san "$$@")" || { echo "failed: $$c" >&2; exit 1; }; \
	  echo "$$out"; grep -q "^ok: $$p ranks," <<<"$$out" || { echo "wrong rank count: $$c" >&2; exit 1; }; \
	  [[ $$p -eq 1 || $$out != *skipped* ]] || { echo "skipped: $$c" >&2; exit 1; }; done

test-broken:
	# The wrong send offset is invisible with a halo of 1, so tests need a halo of 2.
	$(call RUN,4) $(B)/ghost-broken 1 0 8 9
	$(call expect_fail,1,'FAIL: phased exchange',$(call RUN,4) $(B)/ghost-broken 2 0 8 9)
	$(call expect_fail,1,'FAIL: neighbor exchange',$(call RUN,4) $(B)/ghost-broken 2 0 8 9)
	# Without the wait between the phases the corners are stale.
	$(call expect_fail,1,'FAIL: phased exchange',$(call RUN,4) $(B)/ghost-nophases 1 0 8 9)

test-args:
	$(call expect_fail,2,'fewer cells than the halo',$(call RUN,4) $(B)/ghost-san 3 0 4 9)
	# Only some ranks are too small here: all of them must stop, not just those.
	$(call expect_fail,2,'fewer cells than the halo',$(call RUN,4) $(B)/ghost-san 3 0 5 9)
	for a in "" "1 0 5" "0 0 5 5" "1 2 5 5" "1 0 5 5x" "1 0 5 5 5 5"; do \
	  $(call expect_fail,2,'^usage: ',$(call RUN,1) $(B)/ghost-san $$a); done
