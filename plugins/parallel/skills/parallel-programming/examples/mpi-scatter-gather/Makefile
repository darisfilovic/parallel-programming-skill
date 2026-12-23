# Uneven scatter, reduction and gather, also with more ranks than elements.
include ../mpi-common.mk
SAN = -O1 -fno-omit-frame-pointer -fsanitize=undefined -fno-sanitize-recover=all
all: $(B)/scatter $(B)/scatter-san $(B)/scatter-broken $(B)/scatter-badsum

$(B)/scatter: scatter.c
	@mkdir -p $(B)
	$(MPICC) $(CFLAGS) $< -o $@

$(B)/scatter-san: scatter.c
	@mkdir -p $(B)
	$(MPICC) $(CFLAGS) $(SAN) $< -o $@

$(B)/scatter-broken: scatter.c
	@mkdir -p $(B)
	$(MPICC) $(CFLAGS) -DSCATTER_BREAK=1 $< -o $@

$(B)/scatter-badsum: scatter.c
	@mkdir -p $(B)
	$(MPICC) $(CFLAGS) -DSCATTER_BREAK=2 $< -o $@

test-ok:
	$(call expect_line,'ok: n 10$(comma) 4 ranks$(comma) sum 285',$(call RUN,4) $(B)/scatter-san 10)
	$(call expect_line,'ok: n 2$(comma) 4 ranks$(comma) sum 1',$(call RUN,4) $(B)/scatter-san 2)
	$(call expect_line,'ok: n 1$(comma) 1 ranks$(comma) sum 0',$(call RUN,1) $(B)/scatter-san 1)
	out="$$($(call RUN,3) $(B)/scatter 1000003)"; echo "$$out"; \
	  grep -q "^ok: n 1000003, 3 ranks," <<<"$$out"

test-broken:
	$(call expect_fail,1,'FAIL: wrong array or sum',$(call RUN,4) $(B)/scatter-broken 10)
	$(call expect_fail,1,'FAIL: wrong array or sum',$(call RUN,2) $(B)/scatter-badsum 10)

test-args:
	for a in "" 0 -3 7x 99999999999 "4 4"; do \
	  $(call expect_fail,2,'^usage: ',$(call RUN,2) $(B)/scatter $$a); done
