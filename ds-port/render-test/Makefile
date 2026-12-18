# Test ROM for the DS rRenderer backend (src/render/rNDSRender.cpp).
BLOCKSDS	?= /opt/blocksds/core

NAME		:= aa-render-test
GAME_TITLE	:= Armagetron renderer test
GAME_SUBTITLE	:= rNDSRender

SOURCEDIRS	:= source
INCLUDEDIRS	:= ../include ../../src ../../src/render ../../src/tools
NITROFSDIR	:= ../nitrofs
# rNDSFont.cpp without the game's texture classes: main.cpp selects the atlas
DEFINES		:= -DNDS_FONT_STANDALONE

include $(BLOCKSDS)/sys/default_makefiles/rom_arm9/Makefile

# rebuild the ROM when converted assets change (the default rule only
# depends on the directory, whose mtime ignores overwritten files)
$(ROM): $(shell find $(NITROFSDIR) -type f 2>/dev/null)

# textures are converted from the game's PNGs by ds-port/tools/ntxconv.py
$(ROM): $(NITROFSDIR)/textures/font.ntx
$(NITROFSDIR): $(NITROFSDIR)/textures/font.ntx
$(NITROFSDIR)/textures/font.ntx: ../tools/ntxconv.py
	python3 ../tools/ntxconv.py ../../textures $(NITROFSDIR)/textures > /dev/null
