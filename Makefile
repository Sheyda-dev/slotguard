CC      ?= gcc
CFLAGS  ?= -std=c99 -O2 -g -Wall -Wextra -Wpedantic -Werror
INC      = -Iinclude -Isim
CORE     = src/can.c src/e2e.c src/matrix.c src/guardian.c src/node.c src/rta.c sim/sim.c

all: build/slotguard build/tests

build:
	mkdir -p build

build/slotguard: $(CORE) sim/main.c include/*.h sim/sim.h | build
	$(CC) $(CFLAGS) $(INC) $(CORE) sim/main.c -lm -o $@

build/tests: $(CORE) tests/test_main.c include/*.h sim/sim.h | build
	$(CC) $(CFLAGS) $(INC) $(CORE) tests/test_main.c -lm -o $@

test: build/tests
	./build/tests

sanitize: | build
	$(CC) $(CFLAGS) $(INC) -fsanitize=address,undefined -fno-sanitize-recover=all \
	  $(CORE) tests/test_main.c -lm -o build/tests_san
	./build/tests_san

results: build/slotguard
	./build/slotguard > docs/results.csv
	cat docs/results.csv

clean:
	rm -rf build

# Cortex-M3 build. Needs gcc-arm-none-eabi and qemu-system-arm.
ARM_SRC = src/can.c src/e2e.c src/matrix.c src/node.c \
          target/qemu_m3/main.c target/qemu_m3/startup.c

build/slotguard.elf: $(ARM_SRC) include/*.h target/qemu_m3/link.ld | build
	arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -Os -g -Wall -Wextra \
	  -ffunction-sections -fdata-sections -Iinclude $(ARM_SRC) \
	  -nostartfiles --specs=nano.specs --specs=nosys.specs \
	  -T target/qemu_m3/link.ld -Wl,--gc-sections -o $@
	arm-none-eabi-size $@

qemu: build/slotguard.elf
	qemu-system-arm -M mps2-an385 -nographic -kernel $<
