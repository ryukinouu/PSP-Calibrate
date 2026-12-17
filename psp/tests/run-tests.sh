#!/bin/sh
# Runs inside the psp-calibrate-test container (docker/Dockerfile.test); /src is the
# repository, read-only. Builds the shared C code and the calibration's measuring for this
# computer and tests them, with every warning an error, and once more with the
# undefined-behaviour checks.
#   sh /src/psp/tests/run-tests.sh            run the tests
#   sh /src/psp/tests/run-tests.sh --write    write psp/tests/vectors.txt again (needs /src writable)
set -e
rm -rf /tmp/t
mkdir -p /tmp/t
FLAGS="-std=c99 -O2 -Wall -Wextra -Werror -Wconversion -Wno-sign-conversion -Wno-float-conversion"
CORE=/src/psp/common/cal_core.c
gcc $FLAGS -o /tmp/t/test_core /src/psp/tests/test_core.c $CORE
gcc $FLAGS -o /tmp/t/test_measure /src/psp/tests/test_measure.c /src/psp/app/measure.c $CORE -lm
echo "core:"
/tmp/t/test_core /src/psp/tests "$@"
echo "measuring:"
/tmp/t/test_measure
gcc -fsanitize=undefined -fno-sanitize-recover=undefined -o /tmp/t/test_core_ub /src/psp/tests/test_core.c $CORE
gcc -fsanitize=undefined -fno-sanitize-recover=undefined -o /tmp/t/test_measure_ub /src/psp/tests/test_measure.c /src/psp/app/measure.c $CORE -lm
/tmp/t/test_core_ub /src/psp/tests > /tmp/t/ub.txt && /tmp/t/test_measure_ub >> /tmp/t/ub.txt || { cat /tmp/t/ub.txt; exit 1; }
echo "again with the undefined-behaviour checks: all passed"
