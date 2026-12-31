# MapReduce with MPI. The expected output comes from tr, sort and uniq, not from the program.
include ../mpi-common.mk
export LC_ALL := C
SAN = -O1 -fno-omit-frame-pointer -fsanitize=undefined -fno-sanitize-recover=all
all: $(B)/wordcount $(B)/wordcount-san $(B)/wordcount-cut $(B)/wordcount-noowner $(B)/wordcount-lossy $(B)/wordcount-small $(B)/expected.txt

$(B)/wordcount: wordcount.c
	@mkdir -p $(B)
	$(MPICC) $(CFLAGS) $< -o $@

$(B)/wordcount-san: wordcount.c
	@mkdir -p $(B)
	$(MPICC) $(CFLAGS) $(SAN) -DCHUNK=7 $< -o $@

$(B)/wordcount-cut: wordcount.c
	@mkdir -p $(B)
	$(MPICC) $(CFLAGS) -DWC_BREAK=1 $< -o $@

$(B)/wordcount-noowner: wordcount.c
	@mkdir -p $(B)
	$(MPICC) $(CFLAGS) -DWC_BREAK=2 $< -o $@

$(B)/wordcount-lossy: wordcount.c
	@mkdir -p $(B)
	$(MPICC) $(CFLAGS) -DWC_BREAK=3 $< -o $@

$(B)/wordcount-small: wordcount.c
	@mkdir -p $(B)
	$(MPICC) $(CFLAGS) -DMAX_MESSAGE=100 $< -o $@

# Very different sizes, an empty file, no newline at the end, bytes above 127, and a word that is
# longer than the share of a rank. in-big.txt has a few frequent words and thousands of rare ones.
FILES = $(addprefix $(B)/in-,big.txt empty.txt tail.txt bytes.txt long.txt)
$(B)/in-big.txt: Makefile
	@mkdir -p $(B)
	printf '' > $(B)/in-empty.txt
	printf 'Hello world hello\nworld of data\nhello data' > $(B)/in-tail.txt
	printf 'r\303\251sum\303\251 na\303\257ve\377don'"'"'t\0end 42nd' > $(B)/in-bytes.txt
	awk 'BEGIN { for (i = 0; i < 300000; i++) printf "Q"; print " q" }' > $(B)/in-long.txt
	awk 'function name(n, w) { do { w = w sprintf("%c", 97 + n % 26); n = int(n / 26) } while (n > 0); \
	    return w } \
	  BEGIN { x = 1; for (i = 0; i < 60000; i++) { x = (x * 16807) % 2147483647; \
	    printf "%s%s", i % 7 ? name(int(3000 / (1 + x % 3000))) : toupper(name(x % 20000)), \
	      i % 11 ? " " : ",\n" } }' > $@

# One file at a time: a word never continues in the next file.
$(B)/expected.txt: $(B)/in-big.txt
	for f in $(FILES); do tr -cs 'A-Za-z' '\n' < $$f | tr 'A-Z' 'a-z'; echo; done | sed '/^$$/d' \
	  | sort | uniq -c | awk '{ print $$1, $$2 }' | sort -k1,1nr -k2,2 > $@.tmp
	awk '{ n += $$1 } END { print "words", n, "unique", NR }' $@.tmp > $@
	cat $@.tmp >> $@

# $(1) = ranks, $(2) = program and options, $(3) = TOP. The rank count in the report proves that the
# ranks worked together. MPI libraries may log to stdout, in lines that start with "[".
run_all = $(call RUN,$(1)) $(2) $(3) $(FILES) > $(B)/$@.raw 2> $(B)/$@.err \
	  || { cat $(B)/$@.err; exit 1; }; \
	grep "^ranks $(1):" $(B)/$@.err || { cat $(B)/$@.err; exit 1; }; \
	sed '/^\[/d' $(B)/$@.raw > $(B)/$@.out
ALL_WORDS = 1000000
# With --root, one rank must hold all distinct words; without it, no rank of several may.
check_balance = awk -v p="$(1)" -v root="$(2)" \
	'FNR == 1 && NR == 1 { u = $$4 } /^ranks / { sub(/.*one rank max /, ""); m = $$0 + 0 } \
	END { exit !(m > 0 && (m == u) == (root != "" || p == 1)) }' $(B)/expected.txt $(B)/$@.err
# Total words v and distinct words u: 1 is the expected value, 2 the output of the program.
compare_totals = awk 'FNR == 1 { v[++n] = $$2; u[n] = $$4 } END { exit !(n == 2 && $(1)) }' \
	$(B)/expected.txt $(B)/$@.out

test-ok:
	grep -qx '2 world' $(B)/expected.txt
	for p in 1 2 3 7; do for root in "" --root; do \
	  $(call run_all,$$p,$(B)/wordcount-san $$root,$(ALL_WORDS)); \
	  cmp $(B)/expected.txt $(B)/$@.out || exit 1; \
	  $(call check_balance,$$p,$$root) || { echo "wrong balance: $$p ranks $$root" >&2; exit 1; }; \
	  done; done
	$(call run_all,5,$(B)/wordcount,3)
	head -n 4 $(B)/expected.txt | cmp - $(B)/$@.out
	printf 'ab cd ' > $(B)/border.txt # with 2 ranks "cd" starts exactly at the border
	$(call expect_line,'words 2 unique 2',$(call RUN,2) $(B)/wordcount 0 $(B)/border.txt)
	printf 'a b a' > $(B)/tiny.txt
	$(call expect_line,'words 3 unique 2',$(call RUN,9) $(B)/wordcount 0 $(B)/tiny.txt)

# The first two mistakes run without an error and give plausible output; only the comparison
# finds them.
test-broken:
	$(call run_all,3,$(B)/wordcount-cut,$(ALL_WORDS))
	$(call compare_totals,v[2] > v[1])
	$(call run_all,3,$(B)/wordcount-noowner,$(ALL_WORDS))
	$(call compare_totals,v[2] == v[1] && u[2] > u[1])
	$(call expect_fail,1,'words lost',$(call RUN,3) $(B)/wordcount-lossy 1 $(FILES))
	$(call expect_fail,3,'too much data to send',$(call RUN,2) $(B)/wordcount-small 1 $(FILES))
	printf 'aa bb cc dd ee ff gg hh ii jj' > $(B)/ten.txt
	$(call expect_fail,3,'too much data arrives',$(call RUN,3) $(B)/wordcount-small 10 $(B)/ten.txt)

# A regular file on Linux whose reported size is larger than its content.
SHORT = /sys/kernel/mm/transparent_hugepage/enabled
test-args:
	for a in "" 5 "x $(B)/in-tail.txt" "-1 $(B)/in-tail.txt" \
	  "99999999999999999999 $(B)/in-tail.txt" "--root 5"; do \
	  $(call expect_fail,2,'^usage: ',$(call RUN,2) $(B)/wordcount $$a); done
	for f in $(B)/missing.txt $(B); do \
	  $(call expect_fail,2,'not a regular file',$(call RUN,2) $(B)/wordcount 5 $$f); done
	printf 'a b' > $(B)/secret.txt; chmod 000 $(B)/secret.txt
	if test -r $(B)/secret.txt; then echo "SKIPPED: root can open every file"; else \
	  $(call expect_fail,3,'cannot open',$(call RUN,2) $(B)/wordcount 5 $(B)/secret.txt); fi
	if test -r $(SHORT); then \
	  $(call expect_fail,3,'cannot read',$(call RUN,2) $(B)/wordcount 5 $(SHORT)); \
	else echo "SKIPPED: no file that is shorter than its size"; fi
	if test -e /dev/full; then $(call expect_fail,3,'cannot write',$(call RUN,2) \
	  sh -c 'exec "$$0" 5 "$$1" > /dev/full' $(B)/wordcount $(B)/in-tail.txt); \
	else echo "SKIPPED: no /dev/full"; fi
