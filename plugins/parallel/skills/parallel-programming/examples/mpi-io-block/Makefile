# Collective MPI-IO: the file must be the same bytes for any number of ranks.
include ../mpi-common.mk
# Open MPI 4.1's own MPI-IO component (OMPIO) lost data in about 1 of 100 runs of this correct program;
# ROMIO, which it also ships, did not. See references/parallel-io.md.
ifneq ($(shell $(MPIEXEC) --version 2>/dev/null | grep -F '(OpenRTE) 4.'),)
export OMPI_MCA_io := romio321
endif
# 5.0.0 to 5.0.5 have the same file locking, changed in 5.0.6 (not tested here).
ifneq ($(filter 5.0.0 5.0.1 5.0.2 5.0.3 5.0.4 5.0.5,$(shell $(MPIEXEC) --version 2>/dev/null)),)
export OMPI_MCA_io := romio341
endif
SAN = -O1 -fno-omit-frame-pointer -fsanitize=undefined -fno-sanitize-recover=all
all: $(B)/block $(B)/block-san $(B)/block-broken

$(B)/block: block.c
	@mkdir -p $(B)
	$(MPICC) $(CFLAGS) $< -o $@

$(B)/block-san: block.c
	@mkdir -p $(B)
	$(MPICC) $(CFLAGS) $(SAN) $< -o $@

$(B)/block-broken: block.c
	@mkdir -p $(B)
	$(MPICC) $(CFLAGS) -DIO_BREAK $< -o $@

test-ok:
	$(call expect_line,'ok: 7 x 5$(comma) 1 x 1 ranks$(comma) 288 bytes',$(call RUN,1) $(B)/block 7 5 $(B)/one.bin)
	head -c 5000 /dev/zero > $(B)/four.bin # an older, longer file
	$(call expect_line,'ok: 7 x 5$(comma) 2 x 2 ranks$(comma) 288 bytes',$(call RUN,4) $(B)/block-san 7 5 $(B)/four.bin)
	$(call expect_line,'ok: 7 x 5$(comma) 3 x 1 ranks$(comma) 288 bytes',$(call RUN,3) $(B)/block 7 5 $(B)/three.bin)
	cmp $(B)/one.bin $(B)/four.bin
	cmp $(B)/one.bin $(B)/three.bin
	# Read the file without MPI: the header, then 0, 1, 2, ...
	test "$$(od -An -v -t d8 -N 8 $(B)/one.bin | tr -d ' ')" = 5
	od -An -v -t f8 -w8 -j 8 $(B)/one.bin | awk '$$1 != NR - 1 { exit 1 } END { exit NR != 35 }'

test-broken:
	$(call expect_fail,1,'FAIL: the file does not hold',$(call RUN,4) $(B)/block-broken 7 5 $(B)/broken.bin)

test-args:
	$(call expect_fail,1,'FAIL: open',$(call RUN,2) $(B)/block 7 5 $(B)/missing/x.bin)
	for a in "" "7 5" "0 5 f" "7 -1 f" "7 5x f" "1 1 f"; do \
	  $(call expect_fail,2,'^usage: ',$(call RUN,2) $(B)/block $$a); done
