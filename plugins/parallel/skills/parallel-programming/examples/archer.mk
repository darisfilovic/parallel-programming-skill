# Race checks for OpenMP code: clang, ThreadSanitizer and Archer, the libomp tool that tells
# ThreadSanitizer about barriers, tasks and locks. Without Archer (and always with gcc's libgomp)
# ThreadSanitizer reports races in correct code.
#
# Distributions often install libarcher.so where libomp does not find it, and then it is silently
# not used. So its path is set here, and race_free fails unless Archer says that it is active.
# It is next to the compiler's resource directory (<lib>/clang/<version>) or on the search path.
ARCHER := $(firstword $(wildcard $(addsuffix /../../libarcher.so,$(shell clang -print-resource-dir 2>/dev/null)) \
            $(shell clang -print-file-name=libarcher.so 2>/dev/null)))
TSAN = -O1 -g -fsanitize=thread -std=c17 -Wall -Wextra -Werror
TSAN_ENV = OMP_NUM_THREADS=4 OMP_TOOL_LIBRARIES=$(ARCHER) ARCHER_OPTIONS=verbose=1 \
           TSAN_OPTIONS=ignore_noninstrumented_modules=1:exitcode=66

# $(call race_free,COMMAND) and $(call has_race,COMMAND)
race_free = $(TSAN_ENV) $(1) >$(B)/tsan.txt 2>&1 || { cat $(B)/tsan.txt; exit 1; }; $(archer_active)
has_race = rc=0; $(TSAN_ENV) $(1) >$(B)/tsan.txt 2>&1 || rc=$$?; test $$rc -eq 66; $(archer_active); \
           grep -q 'WARNING: ThreadSanitizer: data race' $(B)/tsan.txt
archer_active = grep -q '^Archer detected OpenMP application with TSan' $(B)/tsan.txt || \
                { echo "Archer is not active, so the race check means nothing" >&2; exit 1; }
