# Armagetron Advanced for the Nintendo DSi (BlocksDS)
#
# Prerequisites (outputs are not in git):
#   ds-port/tools/build_deps.sh   boost headers, libxml2, protobuf (ARM9), protoc, dswifi
#   ds-port/tools/genproto.sh     network message sources -> ds-port/gen/protobuf
#   build-host/                   a configured desktop build tree; supplies the
#                                 generated tUniversalVariables.h and vParser.cpp
#
#   cd ds-port/game && make -j8    ->  armagetronad-dsi.nds

ROOT		:= $(abspath ../..)
DSPORT		:= $(ROOT)/ds-port
DEPS		:= $(DSPORT)/deps

NAME		:= armagetronad-dsi
GAME_TITLE	:= Armagetron Advanced
GAME_SUBTITLE	:= DSi port
GAME_AUTHOR	:= armagetronad.org

include sources.mk
# replaced by DS versions in ds-port/src
GAME_SOURCES	:= $(filter-out src/thirdparty/scrap/scrap.cpp,$(GAME_SOURCES))

# the template appends sources found in SOURCEDIRS; the game's come from the list
SOURCEDIRS	:= $(DSPORT)/src
SOURCES_CPP	:= $(addprefix $(ROOT)/,$(filter %.cpp,$(GAME_SOURCES)))
SOURCES_C	:= $(addprefix $(ROOT)/,$(filter %.c,$(GAME_SOURCES)))

INCLUDEDIRS	:= $(DSPORT)/include $(DSPORT)/include/compat $(ROOT)/src/thirdparty/scrap \
		   $(DEPS)/libxml2-arm9/include/libxml2 \
		   $(DEPS)/protobuf-3.21.12/src \
		   $(DEPS)/boost-include \
		   $(DEPS)/dswifi-src/source \
		   $(ROOT)/build-host/src $(ROOT)/src

# game headers are included with "" from their own directories
GAME_DIRS	:= tools tools/values resource thirdparty/mathexpr thirdparty/utf8 \
		   protobuf network render ui thirdparty/shttpd thirdparty/scrap \
		   engine engine/sound engine/sound/sdl_mixer thirdparty/particles \
		   tron tron/cockpit tron/zone thirdparty/binreloc
QUOTEDIRS	:= $(DSPORT)/gen/protobuf $(addprefix $(ROOT)/src/,$(GAME_DIRS)) \
		   $(ROOT)/build-host/src/tools/values $(ROOT)/build-host/src

DEFINES		:= -DHAVE_CONFIG_H

# the commit, shown at startup and in online.txt (nds_Build), read by tocard.sh
BUILD_ID	:= $(shell git -C $(ROOT) describe --always --dirty --abbrev=7 --exclude='*')
BUILD_INC	:= $(DSPORT)/gen/nds_build.inc
$(shell echo '"armagetronad build $(BUILD_ID)"' > $(BUILD_INC).new; \
	cmp -s $(BUILD_INC).new $(BUILD_INC) && rm $(BUILD_INC).new || mv $(BUILD_INC).new $(BUILD_INC))

# the template builds C++ with -fno-exceptions -fno-rtti; the game uses both.
# -Os: the ARM9 binary has to fit next to the heap.
# -g: debug info stays in the .elf (gdb via melonDS, addr2line), not the ROM
CXXFLAGS	:= -std=gnu++17 -fexceptions -frtti -Os -g -w \
		   $(addprefix -iquote ,$(QUOTEDIRS)) \
		   -include $(DSPORT)/include/nds_mutex.h -include pthread.h
CFLAGS		:= -Os -g -w

# game data (ds-port/tools/stage_data.sh)
NITROFSDIR	:= nitrofs

ARM7ELF		= $(BLOCKSDS)/sys/arm7/main_core/arm7_dswifi_maxmod.elf
# DEBUG=1: libnds debug build (asserts, stack checks)
ifeq ($(DEBUG),1)
LIBS		:= -lxml2 -lprotobuf -ldswifi9 -lmm9 -lnds9d
else
LIBS		:= -lxml2 -lprotobuf -ldswifi9 -lmm9 -lnds9
endif
# (dswifi: BlocksDS' version with fixes for freezes, see ds-port/patches)
LIBDIRS		:= $(DEPS)/libxml2-arm9 $(DEPS)/dswifi $(BLOCKSDS)/libs/maxmod
LDFLAGS		:= -L$(DEPS)/protobuf-arm9 -Wl,--wrap=sqrtf

# Code that waits a lot for the cache, but doesn't fit into ITCM, runs in NWRAM
# (ds-port/src/nds_nwram.cpp). nwram.txt lists it; ds-port/tools/nwram.py chooses it
# from a profile. NWRAM=0: build without, for loaders that lock it.
ifneq ($(NWRAM),0)
LDFLAGS		+= -Wl,--wrap=cothread_start
endif

include $(BLOCKSDS)/sys/default_makefiles/rom_arm9/Makefile

# Hot spots of the simulation (grid walking, collisions, AI) and of drawing
# (every vertex goes through rNDSRender): they get -O2 and ARM code instead of
# -Os Thumb (later flags win). Thumb also has no 64 bit multiplication, which
# fixed point math needs.
HOT_SOURCES	:= engine/eGameObject.cpp engine/eGrid.cpp engine/eSensor.cpp \
		   engine/eWall.cpp tron/gCycleMovement.cpp tron/gCycle.cpp \
		   tron/gAIBase.cpp tron/gWall.cpp tron/gSensor.cpp \
		   render/rNDSRender.cpp render/rNDSFont.cpp tron/gSparks.cpp
HOT_OBJS	:= $(addprefix $(BUILDDIR)/,$(addsuffix .o,$(addprefix $(ROOT)/src/,$(HOT_SOURCES))))
# Only the main thread runs them, so their static variables don't need the
# protection against threads, which costs a function call for every use.
$(HOT_OBJS): CXXFLAGS += -O2 -marm -fno-threadsafe-statics
$(HOT_OBJS): Makefile

# The soft-float routines (libgcc) run in ITCM instead of from main RAM through
# the cache: about 40% of the CPU time is spent in them. Copies with the code
# section renamed; the linker prefers them to the ones in the library.
SOFTFLOAT	:= _arm_addsubsf3 _arm_muldivsf3 _arm_cmpsf2 _arm_unordsf2 _arm_fixsfsi \
		   _arm_fixunssfsi _arm_addsubdf3 _arm_muldivdf3 _arm_cmpdf2 _arm_truncdfsf2 \
		   _arm_fixdfsi _divsi3 _udivsi3
SOFTFLOAT_OBJS	:= $(addprefix $(BUILDDIR)/softfloat/,$(addsuffix .o,$(SOFTFLOAT)))
OBJS		+= $(SOFTFLOAT_OBJS)
$(ELF): $(SOFTFLOAT_OBJS)
$(SOFTFLOAT_OBJS): Makefile
	@echo "  ITCM    $(notdir $@)"
	@mkdir -p $(@D)
	$(V)cd $(@D) && $(PREFIX)ar x $$($(CC) $(ARCH) -print-libgcc-file-name) $(@F)
	$(V)$(PREFIX)objcopy --rename-section .text=.itcm.text $@ && touch $@

# Functions that wait the most for their code (cache misses) also run in ITCM.
# itcm.txt lists them; ds-port/tools/itcm.py chooses them from a profile. If the
# linker says that region itcm overflowed, take some out.
ITCM_STAMP	:= $(BUILDDIR)/itcm.stamp
$(ELF): $(ITCM_STAMP) $(DSPORT)/deps/dswifi/lib/libdswifi9.a
$(ITCM_STAMP): $(filter-out $(SOFTFLOAT_OBJS),$(OBJS)) itcm.txt $(DSPORT)/tools/itcm.py
	@echo "  ITCM    itcm.txt"
	$(V)python3 $(DSPORT)/tools/itcm.py apply itcm.txt $(filter %.o,$^) && touch $@

ifneq ($(NWRAM),0)
$(ELF): build/nwram.ld
$(ELF): LDFLAGS := $(subst -specs=$(SPECS),-specs=build/nwram.specs,$(LDFLAGS))
build/nwram.ld: nwram.txt $(DSPORT)/tools/nwram.py
	@echo "  NWRAM   nwram.txt"
	@mkdir -p $(@D)
	$(V)python3 $(DSPORT)/tools/nwram.py script nwram.txt build/nwram
endif

# stage the data if missing; rebuild the ROM when staged files change
$(NITROFSDIR):
	$(DSPORT)/tools/stage_data.sh
$(ROM): $(shell find $(NITROFSDIR) -type f 2>/dev/null)
