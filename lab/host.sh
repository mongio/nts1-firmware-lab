set -eu
export ASAN_OPTIONS=detect_leaks=0
for test in preset main_adapter menu sysex; do
 gcc -std=c11 -O2 -Wall -Werror -fsanitize=address,undefined -no-pie "test_${test}.c" preset.c menu.c main_adapter.c sysex.c -o host_test
 ./host_test
done
