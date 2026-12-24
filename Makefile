# Solis: native 3DS-family homebrew, built with devkitARM.
# Desktop logic tests are independent of devkitPro.
.DEFAULT_GOAL := all
ifneq ($(filter test test-lite,$(MAKECMDGOALS)),)
.PHONY: test test-lite
test: test-lite
	$(CXX) -std=c++17 -Wall -Wextra -Wpedantic $(HOST_CPPFLAGS) -Iinclude tests/test_core.cpp source/core.cpp source/media_format.cpp source/mp4_reader.cpp source/solis.cpp source/jpeg_image.cpp -lz $(HOST_LDFLAGS) -ljpeg -o .host-tests/test_core
	./.host-tests/test_core
test-lite:
	@mkdir -p .host-tests
	$(CXX) -std=c++17 -O2 -Wall -Wextra -Iinclude tests/test_mp3.cpp source/mp3_decoder.cpp source/music_tags.cpp -o .host-tests/test_mp3
	./.host-tests/test_mp3 tests/fixtures/stereo.mp3 tests/fixtures/mono.mp3 tests/fixtures/bad.mp3 tests/fixtures/tagged.mp3
	$(CXX) -std=c++17 -O2 -Wall -Wextra -Iinclude tests/test_file_tools.cpp source/file_tools.cpp source/solis.cpp -lz -o .host-tests/test_file_tools
	./.host-tests/test_file_tools
	$(CXX) -std=c++17 -O2 -Wall -Wextra -Iinclude tests/test_catalog_scan.cpp source/catalog_scan.cpp source/core.cpp source/media_format.cpp source/file_tools.cpp source/solis.cpp -lz -o .host-tests/test_catalog_scan
	./.host-tests/test_catalog_scan
	$(CXX) -std=c++17 -O2 -Wall -Wextra -Iinclude tests/test_title_cache.cpp source/title_cache.cpp -lz -o .host-tests/test_title_cache
	./.host-tests/test_title_cache
	$(CXX) -std=c++17 -O2 -Wall -Wextra -Iinclude tests/test_installed_snapshot.cpp source/installed_snapshot.cpp -pthread -lz -o .host-tests/test_installed_snapshot
	./.host-tests/test_installed_snapshot
	$(CXX) -std=c++17 -O2 -Wall -Wextra -Iinclude tests/test_backdrop.cpp source/backdrop.cpp -o .host-tests/test_backdrop
	./.host-tests/test_backdrop
	$(CXX) -std=c++17 -O2 -Wall -Wextra -Iinclude tests/test_shell.cpp source/solis.cpp -o .host-tests/test_shell
	./.host-tests/test_shell
	$(CXX) -std=c++17 -O2 -Wall -Wextra -Iinclude tests/test_camera_pixels.cpp source/camera_pixels.cpp -o .host-tests/test_camera_pixels
	./.host-tests/test_camera_pixels
	$(CXX) -std=c++17 -O2 -Wall -Wextra -Wpedantic -Iinclude tests/test_resume.cpp source/resume.cpp -o .host-tests/test_resume
	./.host-tests/test_resume
	$(CXX) -std=c++17 -O2 -Wall -Wextra -Wpedantic -Iinclude tests/test_volume_control.cpp source/volume_control.cpp -o .host-tests/test_volume_control
	./.host-tests/test_volume_control
	$(CXX) -std=c++17 -O2 -Wall -Wextra -pthread -Itests/mock_device -Iinclude tests/test_device_monitor.cpp source/device_monitor.cpp -o .host-tests/test_device_monitor
	./.host-tests/test_device_monitor
	$(CXX) -std=c++17 -O2 -Wall -Wextra -pthread -Itests/mock_device -Iinclude tests/test_async_job.cpp -o .host-tests/test_async_job
	./.host-tests/test_async_job
	$(CXX) -std=c++17 -O2 -Wall -Wextra -pthread -Itests/mock_device -Iinclude tests/test_camera_session.cpp source/camera_session.cpp source/camera_pixels.cpp -o .host-tests/test_camera_session
	./.host-tests/test_camera_session
	$(CXX) -std=c++17 -O2 -Wall -Wextra -Itests/mock_device -Iinclude tests/test_network.cpp source/network.cpp -o .host-tests/test_network
	./.host-tests/test_network
	python3 tests/test_network_power.py
	python3 tests/test_volume_integration.py
	python3 tests/test_public_release.py
	python3 tests/test_camera.py
	python3 tests/test_installed_scan.py
	python3 tests/test_startup.py
	python3 tests/test_font_art.py
	python3 tests/test_luma_install.py
	python3 tests/test_cia_package.py
	python3 tests/test_ci_tools.py
else
ifeq ($(strip $(DEVKITPRO)),)
$(error DEVKITPRO is not set. Try export DEVKITPRO=/opt/devkitpro)
endif
DEVKITARM ?= $(DEVKITPRO)/devkitARM
export DEVKITARM
TOPDIR ?= $(CURDIR)
include $(DEVKITARM)/3ds_rules

TARGET := Solis
BUILD := build
PYTHON ?= python3
MAKEROM ?= makerom
BANNERTOOL ?= bannertool
VERSION := $(strip $(shell cat "$(TOPDIR)/VERSION"))
APP_TITLE := Solis $(VERSION)
APP_DESCRIPTION := Native dual-screen launcher
APP_AUTHOR := Solis Project
ifeq ($(RECOVERY),1)
TARGET := Solis-Recovery
BUILD := build-recovery
APP_TITLE := Solis Recovery
APP_DESCRIPTION := Software-console recovery and boot diagnostics
endif

ifeq ($(DEMO),1)
TARGET := Solis-Calc
BUILD := build-demo
APP_TITLE := Solis Calculator
APP_DESCRIPTION := Original offline calculator
endif

ARCH := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS := -g -O2 -Wall -Wextra -mword-relocations -ffunction-sections $(ARCH) $(INCLUDE) -D__3DS__ -DSOLIS_VERSION=\"$(VERSION)\"
CXXFLAGS := $(CFLAGS) -std=gnu++17 -fno-rtti -fno-exceptions
LDFLAGS = -specs=3dsx.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)
LIBS := -lcitro2d -lcitro3d -lctru -lz -ljpeg -lm
ifeq ($(RECOVERY),1)
LIBS := -lctru -lm
endif
ifeq ($(DEMO),1)
LIBS := -lctru -lm
endif
LIBDIRS := $(CTRULIB) $(DEVKITPRO)/portlibs/3ds

ifneq ($(BUILD),$(notdir $(CURDIR)))
export OUTPUT := $(CURDIR)/$(TARGET)
export TOPDIR := $(CURDIR)
export VPATH := $(CURDIR)/source
export DEPSDIR := $(CURDIR)/$(BUILD)
export LD := $(CXX)
ifeq ($(RECOVERY),1)
export VPATH := $(CURDIR)/recovery $(CURDIR)/source
export OFILES := main.o boot.o solis.o
else ifeq ($(DEMO),1)
export VPATH := $(CURDIR)/store-demo
export OFILES := main.o
else
export OFILES := $(patsubst %.cpp,%.o,$(notdir $(wildcard source/*.cpp)))
endif
export INCLUDE := -I$(CURDIR)/include $(foreach dir,$(LIBDIRS),-I$(dir)/include)
export LIBPATHS := $(foreach dir,$(LIBDIRS),-L$(dir)/lib)
export APP_ICON := $(TOPDIR)/icon.png
export _3DSXDEPS := $(OUTPUT).smdh
export _3DSXFLAGS := --smdh=$(OUTPUT).smdh
.PHONY: all cia homebrew package-inputs cia-tools clean install-sd recovery store-demo
ifeq ($(filter 1,$(RECOVERY) $(DEMO)),1)
all: homebrew
else
all: cia
endif
# The normal release builds an installed CIA straight from the ARM ELF and
# SMDH metadata; creating Solis.3dsx is not required.
cia-tools:
	$(PYTHON) tools/build_cia.py --check-tools --makerom "$(MAKEROM)" --bannertool "$(BANNERTOOL)"
cia: cia-tools
	@$(MAKE) --no-print-directory package-inputs
	$(PYTHON) tools/build_cia.py --makerom "$(MAKEROM)" --bannertool "$(BANNERTOOL)"
package-inputs:
	@mkdir -p $(BUILD)
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(TOPDIR)/Makefile package-inputs
homebrew:
	@mkdir -p $(BUILD)
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(TOPDIR)/Makefile all
recovery:
	@$(MAKE) RECOVERY=1 all
store-demo:
	@$(MAKE) DEMO=1 all
	@mkdir -p sd-card/solis/store
	cp Solis-Calc.3dsx sd-card/solis/store/Solis-Calc.3dsx
clean:
	rm -rf build build-recovery build-demo .host-tests Solis.cia Solis.3dsx Solis.elf Solis.smdh Solis-Recovery.3dsx Solis-Recovery.elf Solis-Recovery.smdh Solis-Calc.3dsx Solis-Calc.elf Solis-Calc.smdh
install-sd: homebrew
	@mkdir -p sd-card/3ds/Solis
	cp $(TARGET).3dsx sd-card/3ds/Solis/Solis.3dsx
	@echo 'Copy the CONTENTS of sd-card to your SD card root.'
else
.PHONY: all package-inputs
all: $(OUTPUT).3dsx
package-inputs: $(OUTPUT).elf $(OUTPUT).smdh
$(OUTPUT).3dsx: $(OUTPUT).elf $(_3DSXDEPS)
$(OUTPUT).elf: $(OFILES)
-include $(DEPSDIR)/*.d
endif
endif
