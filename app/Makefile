# LCR-ST1 firmware.  Nothing here talks to an instrument.
#   make          image, checks on the PC, checks in the emulator
#   make fw       build/LCR-ST1.bin and its safety check
#   make host     portable code on the PC with sanitizers, screens as PPM
#   make shots    the screens of the documentation as PNG in build/shots
#   make emu      the image in Unicorn with a model of the display, sampler and USB port
TC ?= arm-none-eabi-
PY ?= $(or $(abspath $(wildcard ../.venv/bin/python)),python3)
B := build
UNITS := 0 1 2 3 4 5 6 7
EMU := lcr boot rotate_off forced_off core store settings shot usb usb_replug usb_100 usb_1k usb_10k
TU := third_party/tinyusb/src
CPU := -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
OPT := $(CPU) -Os -g -ffunction-sections -fdata-sections
WARN := -std=c11 -Wall -Wextra -Werror -Wdouble-promotion -Wconversion -Wno-sign-conversion
FN := -DFN_LEVEL=1 -I../fnui/include -I../fnui/fonts
PORTABLE := $(wildcard core/*.c) $(wildcard ui/*.c)
STYLE := $(wildcard ../fnui/src/*.c ../fnui/fonts/*.c) ../design/src/lcr_ui.c
TUSB := $(addprefix $(TU)/,tusb.c portable/st/stm32_fsdev/dcd_stm32_fsdev.c device/usbd.c device/usbd_control.c common/tusb_fifo.c class/cdc/cdc_device.c)
OWN := $(PORTABLE) $(wildcard hw/*.c)
HDR := $(wildcard core/*.h hw/*.h ui/*.h ../fnui/include/*.h ../design/src/*.h) $(shell find $(TU) -name '*.h') Makefile
OBJ := $(OWN:%.c=$(B)/own/%.o) $(patsubst %.c,$(B)/ext/%.o,$(subst ../,,$(STYLE) $(TUSB)))

.PHONY: all fw host meas probe store work emu shots clean $(UNITS:%=meas-%) $(EMU:%=emu-%) work-0 work-1 work-2 work-3 work-4
.DELETE_ON_ERROR:
all: fw host emu
fw: $(B)/LCR-ST1.bin
$(B)/LCR-ST1.bin: $(B)/LCR-ST1.elf tests/check_image.py
	$(TC)objcopy -O binary $< $@
	$(TC)size $<
	$(PY) tests/check_image.py $@ $< $(TC)
$(B)/LCR-ST1.elf: $(OBJ) hw/link.ld
	$(TC)gcc $(OPT) -nostartfiles --specs=nano.specs -Wl,--gc-sections,-Map=$(B)/LCR-ST1.map,--fatal-warnings,--no-warn-rwx-segments -T hw/link.ld $(OBJ) -lm -o $@
$(B)/own/%.o: %.c $(HDR)
	@mkdir -p $(@D)
	@$(TC)gcc $(OPT) $(WARN) -Icore -Ihw -Iui -isystem $(TU) $(FN) -c $< -o $@
$(B)/ext/fnui/%.o: ../fnui/%.c
	@mkdir -p $(@D)
	@$(TC)gcc $(OPT) -std=c99 $(FN) -c $< -o $@
$(B)/ext/design/%.o: ../design/%.c $(HDR)
	@mkdir -p $(@D)
	@$(TC)gcc $(OPT) -std=c99 $(FN) -c $< -o $@
$(B)/ext/%.o: %.c $(HDR)
	@mkdir -p $(@D)
	@$(TC)gcc $(OPT) -std=gnu11 -Ihw -I$(TU) $(FN) -c $< -o $@

$(B)/host: tests/host.c $(PORTABLE) $(STYLE) $(HDR)
	@mkdir -p $(B)
	$(CC) -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all -Icore -Iui $(FN) tests/host.c $(PORTABLE) $(STYLE) -lm -o $@
CORE_M := core/sig.c core/calib.c core/meas.c core/calrun.c core/derive.c tests/frontend.c tests/meas_test.c
$(B)/meas_test: $(CORE_M) $(HDR) tests/frontend.h
	@mkdir -p $(B)
	$(CC) -std=gnu11 -O2 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all -Icore $(CORE_M) -lm -o $@
$(B)/probe_test: core/sig.c core/probe.c tests/probe_test.c $(HDR)
	@mkdir -p $(B)
	$(CC) -std=gnu11 -O2 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all -Icore core/sig.c core/probe.c tests/probe_test.c -lm -o $@
$(B)/store_test: core/store.c core/calib.c tests/store_test.c $(HDR)
	@mkdir -p $(B)
	$(CC) -std=gnu11 -O2 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all -Icore core/store.c core/calib.c tests/store_test.c -lm -o $@
store: $(B)/store_test
	@$(B)/store_test
$(B)/work_test: $(PORTABLE) $(STYLE) tests/frontend.c tests/work_test.c $(HDR)
	@mkdir -p $(B)
	$(CC) -std=gnu11 -O2 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all -DLCR_CHECK -Icore -Iui $(FN) $(PORTABLE) $(STYLE) tests/frontend.c tests/work_test.c -lm -o $@
work: work-0 work-1 work-2 work-3 work-4
work-0 work-1 work-2 work-3 work-4: work-%: $(B)/work_test
	@$(B)/work_test $(B) $*
probe: $(B)/probe_test
	@$(B)/probe_test
host: $(B)/host meas probe store work
	$(B)/host $(B)
meas: $(UNITS:%=meas-%)
$(UNITS:%=meas-%): meas-%: $(B)/meas_test
	@$(B)/meas_test $*
# the cases do not depend on each other: `make -j4 emu` runs them side by side
emu: $(EMU:%=emu-%)
$(EMU:%=emu-%): emu-%: $(B)/LCR-ST1.bin
	@NM=$(TC)nm $(PY) tests/emulate.py $< $(B)/LCR-ST1.elf $(B) $*
# every screen of the documentation as a PNG file
shots: work
	$(PY) tests/shots.py $(B) $(B)/shots
clean:
	rm -rf $(B)
-include local.mk
