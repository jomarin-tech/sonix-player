# Native macOS build. Keep the Linux hardware backends out of this binary.
MAC_BUILD := build_macos
MAC_BIN := $(MAC_BUILD)/sonix_player_macos
.PHONY: macos run-macos demo-macos test-macos audit-macos clean-macos

clean-macos:
	rm -rf build_macos

ifneq ($(MAKECMDGOALS),clean-macos)
ifneq ($(shell uname -s),Darwin)
$(error The macOS targets require macOS. Use make host on Linux)
endif
ifneq ($(LVGL_VER_FOUND),$(LVGL_VER))
$(error Missing LVGL $(LVGL_VER). Check the clone in lvgl/)
endif

MAC_CC := $(shell xcrun --sdk macosx --find clang)
MAC_CXX := $(shell xcrun --sdk macosx --find clang++)
MAC_SDK := $(shell xcrun --sdk macosx --show-sdk-path)
ifeq ($(MAC_SDK),)
$(error Install the Xcode Command Line Tools with xcode-select --install)
endif
MAC_PACKAGES := sdl2 freetype2 opusfile wavpack sndfile
# Homebrew's pkg-config obtains its search paths from the active installation
# on both Intel and Apple Silicon. SDL headers are included as <SDL2/SDL.h>.
ifneq ($(shell pkg-config --exists $(MAC_PACKAGES) && echo yes),yes)
$(error Missing macOS dependencies. Run brew install pkgconf sdl2 freetype opusfile wavpack libsndfile)
endif
MAC_FLAGS := -isysroot "$(MAC_SDK)" -g -O1 -Wall -DHOST_BUILD=1 -DMACOS_BUILD=1 -DGB_CORE=1 \
             -DLV_CONF_INCLUDE_SIMPLE=1 -DLV_SDL_ACCELERATED=0 \
             -I$(MAC_BUILD) -I. -Ilvgl -I$(shell pkg-config --variable=includedir sdl2) \
             $(shell pkg-config --cflags $(MAC_PACKAGES))
MAC_LIBS := $(shell pkg-config --libs $(MAC_PACKAGES)) -lresolv -Wl,-rpath,$(shell pkg-config --variable=libdir sndfile)
MAC_LVGL := $(patsubst $(CURDIR)/%,%,$(LVGL_SRCS))
MAC_LINUX := $(addprefix src/system/,audio/audio.c audio/usbaudio.c \
              bluetooth/bluetooth.c bluetooth/btlog.c bluetooth/btreceiver.c bluetooth/btplayer.c \
              core/logging.c device/adb.c device/system.c device/usb.c device/bootlogo.c \
              net/wifi.c net/wifitransfer.c)
MAC_APP := $(filter-out $(MAC_LINUX),$(APP_SRCS)) $(filter-out platform/macos/display.c,$(wildcard platform/macos/*.c))
MAC_OBJS := $(patsubst %.c,$(MAC_BUILD)/%.o,$(MAC_APP) $(MAC_LVGL)) \
            $(patsubst %.cpp,$(MAC_BUILD)/%.opp,$(APP_CXX_SRCS))

macos: $(MAC_BIN) compile_commands.json

run-macos: macos
	python3 tools/run_macos.py $(MAC_BIN)

demo-macos: macos
	python3 tools/run_macos.py $(MAC_BIN) --demo

test-macos: macos $(MAC_BUILD)/sonix_display
	SDL_VIDEODRIVER=dummy ./$(MAC_BUILD)/sonix_display --smoke
	SDL_VIDEODRIVER=dummy python3 tools/run_macos.py $(MAC_BIN) --smoke

MAC_DISPLAY := platform/macos/display.c src/gui/fonts/fonts.c src/system/core/config.c src/system/core/lang.c
$(MAC_BUILD)/sonix_display: $(patsubst %.c,$(MAC_BUILD)/%.o,$(MAC_DISPLAY) $(MAC_LVGL))

$(MAC_BIN): $(MAC_OBJS)

$(MAC_BIN) $(MAC_BUILD)/sonix_display:
	@echo "Linking $@"
	@"$(MAC_CXX)" -isysroot "$(MAC_SDK)" -o $@ $^ $(MAC_LIBS)

# Rebuild when Xcode or Homebrew changes the flags, but keep incremental
# builds fast when the toolchain hasn't changed.
$(MAC_BUILD)/flags: FORCE
	@mkdir -p $(MAC_BUILD)
	@printf '%s\n' '$(MAC_CC)' '$(MAC_CXX)' '$(MAC_FLAGS)' '$(GB_CFLAGS)' '$(MAC_LIBS)' > $@.tmp
	@if cmp -s $@.tmp $@; then rm -f $@.tmp; else mv $@.tmp $@; fi

$(MAC_BUILD)/src/system/streaming/streamkeys.o: $(MAC_BUILD)/build_gen/streamkeys_key.h

$(MAC_BUILD)/%.opp: %.cpp $(MAC_BUILD)/flags
	@mkdir -p $(dir $@)
	@"$(MAC_CXX)" $(MAC_FLAGS) $(GB_CFLAGS) -MMD -MP -c $< -o $@

$(MAC_BUILD)/%.o: %.c $(MAC_BUILD)/flags
	@mkdir -p $(dir $@)
	@"$(MAC_CC)" $(MAC_FLAGS) -MMD -MP -c $< -o $@

# Give the editor and syntax audit the same options as the native compiler.
# The simulator has no release streaming keys.
compile_commands.json: $(MAC_BUILD)/build_gen/streamkeys_key.h
	@python3 tools/macos_commands.py "$(MAC_CC)" "$(MAC_CXX)" '$(MAC_FLAGS)' '$(GB_CFLAGS)' \
		$(sort $(MAC_DISPLAY) $(MAC_APP) $(APP_CXX_SRCS) $(MAC_LVGL))

$(MAC_BUILD)/build_gen/streamkeys_key.h:
	@mkdir -p $(dir $@)
	@echo '#define STREAMKEYS_KEY_LEN 0' > $@

audit-macos: compile_commands.json
	@python3 tools/macos_commands.py --audit

-include $(MAC_BUILD)/platform/macos/display.d $(patsubst %.opp,%.d,$(MAC_OBJS:.o=.d))
endif
